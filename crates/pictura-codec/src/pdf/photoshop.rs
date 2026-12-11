//! Photoshop's own editing data (`/PieceInfo /AdobePhotoshop`), split from the
//! PSD the `/Pictura` payload embeds so the two always describe one document
//! (OpenSpec change `photoshop-pdf-editing-interop`, design D2). The inverse of
//! [`super::read::photoshop_psd`]; the layout is read from Photoshop-saved PDFs.

use std::borrow::Cow;
use std::io::Write as _;

use pictura_core::LayerStack;

use super::object::{Body, Dict, Obj, Objects};
use super::photoshop_channels::{
    alph_block, extra_channels, without_channel_resources, ExtraChannel,
};
use super::xmp::PhotoshopXmp;
use super::{flate, icc_stream};
use crate::image_resources::{
    encode_image_resources, frame_image_resource, ICC_PROFILE, RESOLUTION_INFO,
};

/// Photoshop's `/Private` streams, borrowing the payload PSD: the layer data
/// and the composite are written to their Flate streams a piece or a row at
/// a time, so no copy of either is held (design D2).
pub(crate) struct EditingData<'a> {
    /// The PSD image-resources section, with a ResolutionInfo resource added
    /// when the payload carries none.
    pub(super) resources: Cow<'a, [u8]>,
    /// `8BIM` `Layr`, `LMsk`, then the additional layer information, each
    /// padded to 4 bytes, as consecutive pieces.
    blocks: Vec<Cow<'a, [u8]>>,
    pub(super) width: u32,
    pub(super) height: u32,
    pub(super) depth: u16,
    /// The PDF colour-channel count: 1, 3, or 4.
    pub(super) colors: usize,
    pub(super) mode: u16,
    /// The PSD colour-mode-data section: the Indexed palette or the Duotone
    /// options.
    pub(super) color_mode_data: &'a [u8],
    /// The alpha and spot channels carried in `Alph` and `/SpotChannels`.
    pub(super) extras: Vec<ExtraChannel>,
    /// The plane of the first of `extras`: after the colour planes and the
    /// merged transparency, when the PSD has one.
    first_extra: usize,
    merged: Merged<'a>,
}

/// The colour planes of a PSD's merged image, read a row at a time.
enum Merged<'a> {
    /// Plane-major raw samples.
    Raw(&'a [u8]),
    /// One PackBits run per colour-plane row, plane-major.
    Rle(Vec<&'a [u8]>),
}

pub(super) const MODE_BITMAP: u16 = 0;
const MODE_GRAY: u16 = 1;
pub(super) const MODE_INDEXED: u16 = 2;
const MODE_RGB: u16 = 3;
const MODE_CMYK: u16 = 4;
pub(super) const MODE_DUOTONE: u16 = 8;
const MODE_LAB: u16 = 9;

/// Bitmap and Indexed documents have no layers in Photoshop, and its editing
/// data for them holds no `Layr` or `LMsk` block (OpenSpec change
/// `photoshop-pdf-remaining-editing-data`, design D4).
fn flat_mode(mode: u16) -> bool {
    matches!(mode, MODE_BITMAP | MODE_INDEXED)
}

/// The filter mask Photoshop writes in every sample: RGB overlay, red, 50%
/// opacity.
const DEFAULT_FILTER_MASK: [u8; 12] = [
    0x00, 0x00, 0xff, 0xff, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x32,
];

/// The Duotone Options image resource: Photoshop's PDF editing data has no
/// colour-mode-data section, so it carries the options here, without the
/// section's leading 2-byte version (Photoshop's PSD and PDF of one document
/// differ by exactly that).
pub(super) const DUOTONE_OPTIONS: u16 = 1018;

fn be16(b: &[u8], at: usize) -> Option<usize> {
    Some(u16::from_be_bytes(b.get(at..at + 2)?.try_into().ok()?) as usize)
}

fn be32(b: &[u8], at: usize) -> Option<usize> {
    Some(u32::from_be_bytes(b.get(at..at + 4)?.try_into().ok()?) as usize)
}

/// The global layer mask Photoshop writes when the document sets none: RGB
/// overlay, red, 50% opacity, kind 128, one pad byte. A PSD may leave the
/// section empty, but editing data with an empty `LMsk` and no image resources
/// failed to open in Photoshop CC 2015 with an end-of-file error.
const DEFAULT_GLOBAL_MASK: [u8; 14] = [
    0x00, 0x00, 0xff, 0xff, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x32, 0x80, 0x00,
];

fn global_mask_block<'a>(out: &mut Vec<Cow<'a, [u8]>>, mask: &'a [u8]) {
    block(
        out,
        b"LMsk",
        if mask.is_empty() {
            &DEFAULT_GLOBAL_MASK
        } else {
            mask
        },
    );
}

fn block<'a>(out: &mut Vec<Cow<'a, [u8]>>, key: &[u8; 4], data: &'a [u8]) {
    let mut header = b"8BIM".to_vec();
    header.extend_from_slice(key);
    header.extend_from_slice(&(data.len() as u32).to_be_bytes());
    out.push(Cow::Owned(header));
    out.push(Cow::Borrowed(data));
    pad4(out, data.len());
}

/// Zeros padding a block whose data is `len` bytes to 4 bytes.
fn pad4(out: &mut Vec<Cow<'_, [u8]>>, len: usize) {
    const ZEROS: [u8; 3] = [0; 3];
    out.push(Cow::Borrowed(&ZEROS[..len.next_multiple_of(4) - len]));
}

/// A one-resource section holding `ppi` on both axes, in inches.
fn resolution_resource(ppi: f64) -> Vec<u8> {
    let fixed = ((ppi * 65536.0).round().clamp(1.0, u32::MAX as f64) as u32).to_be_bytes();
    let mut data = Vec::with_capacity(16);
    for _ in 0..2 {
        data.extend_from_slice(&fixed);
        data.extend_from_slice(&1u16.to_be_bytes());
        data.extend_from_slice(&1u16.to_be_bytes());
    }
    encode_image_resources(&[frame_image_resource(RESOLUTION_INFO, "", &data)])
}

fn has_resource(resources: &[u8], wanted: u16) -> bool {
    resource(resources, wanted).is_some()
}

/// Split a version-1 PSD into Photoshop's editing data, or `None` outside the
/// subset (design D3): a PSB, Multichannel, a depth Photoshop's layout does
/// not hold for the mode, a palette or Duotone options that do not parse, or
/// no merged image. `ppi` fills a missing
/// ResolutionInfo resource: Photoshop's own editing data always carries one,
/// and editing data without image resources failed to open there. Only this
/// copy gets it; the `/Pictura` payload stays as the document is.
///
/// ponytail: Raw and RLE merged images only; the PSD writer emits no other
/// composite compression.
///
/// `user_channels` is the payload document's own extra channels, the last
/// planes of the PSD; a plane between them and the colours is the merged
/// transparency, which Photoshop's layout does not carry as a channel.
pub(crate) fn split(psd: &[u8], ppi: f64, user_channels: usize) -> Option<EditingData<'_>> {
    if !psd.starts_with(b"8BPS") || be16(psd, 4)? != 1 {
        return None;
    }
    let (channels, height, width) = (be16(psd, 12)?, be32(psd, 14)?, be32(psd, 18)?);
    let (depth, mode) = (be16(psd, 22)? as u16, be16(psd, 24)? as u16);
    let (colors, depth_ok) = match mode {
        MODE_BITMAP => (1, depth == 1),
        MODE_INDEXED | MODE_DUOTONE => (1, depth == 8),
        MODE_GRAY => (1, depth == 8 || depth == 16),
        MODE_RGB | MODE_LAB => (3, depth == 8 || depth == 16),
        MODE_CMYK => (4, depth == 8 || depth == 16),
        _ => return None,
    };
    if !depth_ok || channels < colors || width == 0 || height == 0 {
        return None;
    }

    let color_mode_data = psd.get(30..30 + be32(psd, 26)?)?;
    match mode {
        MODE_INDEXED if color_mode_data.len() < 768 => return None,
        MODE_DUOTONE if crate::duotone::parse_duotone(color_mode_data).is_none() => return None,
        _ => {}
    }
    let mut at = 30 + color_mode_data.len();
    let section = psd.get(at + 4..at + 4 + be32(psd, at)?)?;
    at += 4 + section.len();
    let mut added = Vec::new();
    if !has_resource(section, RESOLUTION_INFO) {
        added.extend_from_slice(&resolution_resource(ppi));
    }
    if mode == MODE_DUOTONE && !has_resource(section, DUOTONE_OPTIONS) {
        added.extend_from_slice(&encode_image_resources(&[frame_image_resource(
            DUOTONE_OPTIONS,
            "",
            color_mode_data.get(2..)?,
        )]));
    }
    let mut resources = if added.is_empty() {
        Cow::Borrowed(section)
    } else {
        Cow::Owned([section, &added].concat())
    };
    let section_end = at + 4 + be32(psd, at)?;
    let image_data = section_end;
    at += 4;
    let flat = flat_mode(mode);
    let mut blocks = Vec::new();
    let mut filter_mask = false;
    if at < section_end {
        let layer_info = psd.get(at + 4..at + 4 + be32(psd, at)?)?;
        at += 4 + layer_info.len();
        let global_mask = psd.get(at + 4..at + 4 + be32(psd, at)?)?;
        at += 4 + global_mask.len();
        if !flat {
            block(&mut blocks, b"Layr", layer_info);
            global_mask_block(&mut blocks, global_mask);
        }
        while at + 12 <= section_end && psd.get(at..at + 2)? == b"8B" {
            let len = be32(psd, at + 8)?;
            let key = psd.get(at + 4..at + 8)?;
            if !flat || key == b"FMsk" {
                filter_mask |= key == b"FMsk";
                blocks.push(Cow::Borrowed(psd.get(at..at + 12 + len)?));
                pad4(&mut blocks, len);
            }
            at += 12 + len;
            // The PSD pads each block to 2 or 4 bytes with zeros.
            while at < section_end && psd[at] == 0 {
                at += 1;
            }
        }
    } else if !flat {
        block(&mut blocks, b"Layr", &[]);
        global_mask_block(&mut blocks, &[]);
    }
    if !filter_mask {
        block(&mut blocks, b"FMsk", &DEFAULT_FILTER_MASK);
    }

    // Photoshop's layout holds extra channels for 8-bit documents that can
    // have them; Bitmap and Indexed have none in Photoshop (design D7).
    let first_extra = channels.checked_sub(user_channels)?.max(colors);
    let extras = if depth == 8 && !flat && channels > first_extra {
        extra_channels(section, channels - first_extra, colors)
    } else {
        Vec::new()
    };
    // Channels not carried (16-bit, or a mode without them) take their
    // resources with them, so the data never names a channel it lacks.
    if channels > first_extra {
        resources = Cow::Owned([&without_channel_resources(section)[..], &added].concat());
    }
    let row = width.checked_mul(usize::from(depth))?.div_ceil(8);
    let planes = first_extra + extras.len();
    let merged = merged_planes(psd.get(image_data..)?, planes, channels, row, height)?;
    let mut data = EditingData {
        resources,
        blocks,
        width: width as u32,
        height: height as u32,
        depth,
        colors,
        mode,
        color_mode_data,
        extras,
        first_extra,
        merged,
    };
    if !data.extras.is_empty() {
        let mut scratch = vec![0u8; row];
        let alph = alph_block(&data.extras, colors, width, height, |i, y, out| {
            out.clear();
            out.extend_from_slice(data.plane_row(data.first_extra + i, y, &mut scratch)?);
            Some(())
        })?;
        let mut header = b"8BIMAlph".to_vec();
        header.extend_from_slice(&(alph.len() as u32).to_be_bytes());
        data.blocks.extend([Cow::Owned(header), Cow::Owned(alph)]);
    }
    Some(data)
}

/// The first `colors` planes of a PSD's image-data section: the colour planes
/// and the extra channels carried.
fn merged_planes(
    data: &[u8],
    colors: usize,
    channels: usize,
    row: usize,
    height: usize,
) -> Option<Merged<'_>> {
    let plane = row.checked_mul(height)?;
    match be16(data, 0)? {
        0 => Some(Merged::Raw(data.get(2..2 + plane.checked_mul(colors)?)?)),
        1 => {
            let counts = data.get(2..2 + 2 * channels.checked_mul(height)?)?;
            let mut at = 2 + counts.len();
            let mut runs = Vec::with_capacity(colors * height);
            for r in 0..colors * height {
                let len = be16(counts, r * 2)?;
                runs.push(data.get(at..at + len)?);
                at += len;
            }
            Some(Merged::Rle(runs))
        }
        _ => None,
    }
}

impl EditingData<'_> {
    fn bytes(&self) -> usize {
        usize::from(self.depth / 8)
    }

    /// The bytes of one plane row: packed bits at depth 1.
    fn row_bytes(&self) -> usize {
        (self.width as usize * usize::from(self.depth)).div_ceil(8)
    }

    /// Row `y` of plane `c`, decoded into `plane` when it is RLE.
    fn plane_row<'s>(&'s self, c: usize, y: usize, plane: &'s mut [u8]) -> Option<&'s [u8]> {
        let (height, row) = (self.height as usize, plane.len());
        match &self.merged {
            Merged::Raw(data) => data.get((c * height + y) * row..(c * height + y + 1) * row),
            Merged::Rle(runs) => {
                crate::read::decode_packbits(runs.get(c * height + y)?, plane).ok()?;
                Some(plane)
            }
        }
    }

    /// Composite row `y` into `out` (interleaved, CMYK as ink amount), using
    /// `plane` as one plane row of scratch.
    fn row(&self, y: usize, out: &mut [u8], plane: &mut [u8]) -> Option<()> {
        let (width, bytes) = (self.width as usize, self.bytes());
        let invert = self.mode == MODE_CMYK;
        for c in 0..self.colors {
            let src = self.plane_row(c, y, plane)?;
            for p in 0..width {
                for b in 0..bytes {
                    let v = src[p * bytes + b];
                    out[(p * self.colors + c) * bytes + b] = if invert { 255 - v } else { v };
                }
            }
        }
        Some(())
    }

    /// The composite, Flate-compressed with TIFF predictor 2 a row at a time.
    fn composite_stream(&self) -> Option<Vec<u8>> {
        let (width, bytes) = (self.width as usize, self.bytes());
        let mut out = vec![0u8; width * self.colors * bytes];
        let mut plane = vec![0u8; self.row_bytes()];
        let mut z = flate2::write::ZlibEncoder::new(Vec::new(), flate2::Compression::default());
        for y in 0..self.height as usize {
            self.row(y, &mut out, &mut plane)?;
            predict_row(&mut out, self.colors, bytes);
            z.write_all(&out).ok()?;
        }
        z.finish().ok()
    }

    /// Plane `c` alone, Flate-compressed with TIFF predictor 2 a row at a time.
    fn plane_stream(&self, c: usize) -> Option<Vec<u8>> {
        let mut plane = vec![0u8; self.row_bytes()];
        let mut row = Vec::with_capacity(plane.len());
        let mut z = flate2::write::ZlibEncoder::new(Vec::new(), flate2::Compression::default());
        for y in 0..self.height as usize {
            row.clear();
            row.extend_from_slice(self.plane_row(c, y, &mut plane)?);
            predict_row(&mut row, 1, 1);
            z.write_all(&row).ok()?;
        }
        z.finish().ok()
    }

    /// A Bitmap composite as a CCITT Group 4 stream, PSD's 1 = black,
    /// encoded a row at a time.
    fn bitmap_stream(&self) -> Option<Vec<u8>> {
        let width = self.width as usize;
        let mut plane = vec![0u8; self.row_bytes()];
        let mut pixels = vec![false; width];
        let mut encoder = super::ccitt::G4Encoder::new(width);
        for y in 0..self.height as usize {
            let row = self.plane_row(0, y, &mut plane)?;
            for (x, pixel) in pixels.iter_mut().enumerate() {
                *pixel = row[x / 8] & (0x80 >> (x % 8)) != 0;
            }
            encoder.row(&pixels);
        }
        Some(encoder.finish())
    }

    /// The layer data's inflated length and its Flate stream.
    fn blocks_stream(&self) -> Option<(usize, Vec<u8>)> {
        let mut z = flate2::write::ZlibEncoder::new(Vec::new(), flate2::Compression::default());
        let mut len = 0;
        for piece in &self.blocks {
            z.write_all(piece).ok()?;
            len += piece.len();
        }
        Some((len, z.finish().ok()?))
    }

    /// The interleaved composite in PDF terms, before the predictor.
    #[cfg(test)]
    pub(super) fn samples(&self) -> Vec<u8> {
        let (width, bytes) = (self.width as usize, self.bytes());
        let mut out = vec![0u8; width * self.colors * bytes];
        let mut plane = vec![0u8; self.row_bytes()];
        let mut all = Vec::new();
        for y in 0..self.height as usize {
            self.row(y, &mut out, &mut plane).expect("a row");
            all.extend_from_slice(&out);
        }
        all
    }
}

impl EditingData<'_> {
    /// The `photoshop:` XMP properties for this data (OpenSpec change
    /// `photoshop-pdf-remaining-editing-data`, design D1). `layers` is the
    /// payload document's layer tree, empty when Layers is off.
    pub(crate) fn xmp(&self, layers: &LayerStack) -> PhotoshopXmp {
        let mut text_layers = Vec::new();
        type_layers(layers, &mut text_layers);
        PhotoshopXmp {
            color_mode: self.mode,
            icc_profile: resource(&self.resources, ICC_PROFILE)
                .and_then(crate::icc::profile_description),
            text_layers,
        }
    }
}

/// `(name, text)` of every type layer, depth-first and bottom-first: the order
/// of the layer records, and of Photoshop's `TextLayers`.
fn type_layers(layers: &LayerStack, out: &mut Vec<(String, String)>) {
    for layer in layers.iter() {
        if let Some(tool) = layer.type_tool().or_else(|| layer.fallback_type_tool()) {
            out.push((
                layer.name.clone(),
                tool.text.trim_end_matches('\0').to_owned(),
            ));
        }
        type_layers(layer.children(), out);
    }
}

/// Resource `wanted`'s data in a PSD image-resources section.
pub(super) fn resource(resources: &[u8], wanted: u16) -> Option<&[u8]> {
    let mut at = 0;
    while at + 12 <= resources.len() && resources.get(at..at + 4)? == b"8BIM" {
        let id = be16(resources, at + 4)? as u16;
        let name = 1 + usize::from(*resources.get(at + 6)?);
        at += 6 + name + name % 2;
        let len = be32(resources, at)?;
        let data = resources.get(at + 4..at + 4 + len)?;
        if id == wanted {
            return Some(data);
        }
        at += 4 + len + len % 2;
    }
    None
}

/// TIFF predictor 2 on one interleaved row, in place: each sample minus the
/// same channel's left neighbour, right to left so every neighbour is still
/// the original sample.
fn predict_row(row: &mut [u8], colors: usize, bytes: usize) {
    if bytes == 1 {
        for i in (colors..row.len()).rev() {
            row[i] = row[i].wrapping_sub(row[i - colors]);
        }
        return;
    }
    for i in (colors..row.len() / 2).rev() {
        let (at, back) = (i * 2, (i - colors) * 2);
        let prev = u16::from_be_bytes([row[back], row[back + 1]]);
        let cur = u16::from_be_bytes([row[at], row[at + 1]]);
        row[at..at + 2].copy_from_slice(&cur.wrapping_sub(prev).to_be_bytes());
    }
}

/// `/SpotChannels << /N n /XObject << /Im0 … >> >>`: each spot plane as an
/// image of its stored values, `/Indexed` over its `Separation` with a lookup
/// from stored value to ink (PSD spot planes are ink-inverted). `None` inside
/// when the document has no spot channel.
fn spot_channels(
    data: &EditingData,
    objects: &mut Objects,
    owned: &mut Vec<u32>,
) -> Option<Option<Obj>> {
    let spots: Vec<(usize, &ExtraChannel)> = data
        .extras
        .iter()
        .enumerate()
        .filter(|(_, c)| c.is_spot())
        .collect();
    if spots.is_empty() {
        return Some(None);
    }
    let streams: Vec<Vec<u8>> = spots
        .iter()
        .map(|(i, _)| data.plane_stream(data.first_extra + i))
        .collect::<Option<_>>()?;
    let mut images = Dict::new();
    for (k, ((_, spot), stream)) in spots.iter().zip(streams).enumerate() {
        let preview = crate::multichannel::preview_rgb(&spot.info).map(|c| f64::from(c) / 255.0);
        let tint = Dict::new()
            .with("FunctionType", Obj::Int(2))
            .with("Domain", Obj::reals(&[0.0, 1.0]))
            .with("C0", Obj::reals(&[1.0, 1.0, 1.0]))
            .with("C1", Obj::reals(&preview))
            .with("N", Obj::Int(1));
        let separation = Obj::Array(vec![
            Obj::name("Separation"),
            Obj::name(&spot.name),
            Obj::name("DeviceRGB"),
            tint.into(),
        ]);
        let lookup = objects.add(Body::Stream(Dict::new(), (0..=255u8).rev().collect()));
        let width = Obj::Int(i64::from(data.width));
        let image = objects.add(Body::Stream(
            Dict::typed("XObject")
                .with("Subtype", Obj::name("Image"))
                .with("Name", Obj::name("X"))
                .with("Width", width.clone())
                .with("Height", Obj::Int(i64::from(data.height)))
                .with("BitsPerComponent", Obj::Int(8))
                .with(
                    "ColorSpace",
                    Obj::Array(vec![
                        Obj::name("Indexed"),
                        separation,
                        Obj::Int(255),
                        Obj::Ref(lookup),
                    ]),
                )
                .with("Filter", Obj::name("FlateDecode"))
                .with(
                    "DecodeParms",
                    Dict::new()
                        .with("Predictor", Obj::Int(2))
                        .with("Colors", Obj::Int(1))
                        .with("BitsPerComponent", Obj::Int(8))
                        .with("Columns", width)
                        .into(),
                ),
            stream,
        ));
        owned.extend([lookup, image]);
        images.set(&format!("Im{k}"), Obj::Ref(image));
    }
    Some(Some(
        Dict::new()
            .with("N", Obj::Int(spots.len() as i64))
            .with("XObject", images.into())
            .into(),
    ))
}

/// The composite's device space for `n` components: Lab, the document's ICC
/// profile, or a device space.
fn device_space(
    data: &EditingData,
    objects: &mut Objects,
    owned: &mut Vec<u32>,
    minor: u8,
    n: u8,
) -> Obj {
    match (data.mode, resource(&data.resources, ICC_PROFILE)) {
        (MODE_LAB, _) => Obj::Array(vec![
            Obj::name("Lab"),
            Dict::new()
                .with("WhitePoint", Obj::reals(&[0.9642, 1.0, 0.8249]))
                .with("Range", Obj::reals(&[-128.0, 127.0, -128.0, 127.0]))
                .into(),
        ]),
        (_, Some(icc)) => {
            let stream = icc_stream(objects, n, icc, minor);
            owned.push(stream);
            Obj::Array(vec![Obj::name("ICCBased"), Obj::Ref(stream)])
        }
        (MODE_GRAY, None) => Obj::name("DeviceGray"),
        (MODE_CMYK, None) => Obj::name("DeviceCMYK"),
        _ => Obj::name("DeviceRGB"),
    }
}

/// Add the editing data's objects to `owned` and return the
/// `/PieceInfo /AdobePhotoshop` dictionary. The flags mirror Photoshop's own
/// output for a type document (design D5).
///
/// `None`, adding nothing, when the merged image turns out damaged.
pub(crate) fn piece_info(
    data: &EditingData,
    objects: &mut Objects,
    owned: &mut Vec<u32>,
    date: &str,
    minor: u8,
) -> Option<Obj> {
    let bitmap = data.mode == MODE_BITMAP;
    let composite_data = if bitmap {
        data.bitmap_stream()?
    } else {
        data.composite_stream()?
    };
    let (blocks_len, blocks_data) = data.blocks_stream()?;
    let width = Obj::Int(i64::from(data.width));
    let bpc = Obj::Int(i64::from(data.depth));
    let (space, filter, parms) = if bitmap {
        let parms = Dict::new()
            .with("BlackIs1", Obj::Bool(false))
            .with("Columns", width.clone())
            .with("K", Obj::Int(-1));
        (Obj::name("DeviceGray"), "CCITTFaxDecode", parms)
    } else {
        let space = match data.mode {
            MODE_INDEXED => {
                let base = device_space(data, objects, owned, minor, 3);
                super::photoshop_modes::indexed_space(objects, owned, base, data.color_mode_data)
            }
            MODE_DUOTONE => super::photoshop_modes::duotone_space(
                objects,
                owned,
                &crate::duotone::parse_duotone(data.color_mode_data)?,
            ),
            _ => device_space(data, objects, owned, minor, data.colors as u8),
        };
        let parms = Dict::new()
            .with("Predictor", Obj::Int(2))
            .with("Colors", Obj::Int(data.colors as i64))
            .with("BitsPerComponent", bpc.clone())
            .with("Columns", width.clone());
        (space, "FlateDecode", parms)
    };
    let composite = objects.add(Body::Stream(
        Dict::typed("XObject")
            .with("Subtype", Obj::name("Image"))
            .with("Name", Obj::name("X"))
            .with("Width", width)
            .with("Height", Obj::Int(i64::from(data.height)))
            .with("BitsPerComponent", bpc)
            .with("ColorSpace", space)
            .with("Filter", Obj::name(filter))
            .with("DecodeParms", parms.into()),
        composite_data,
    ));
    let stream = |objects: &mut Objects, deflated: Vec<u8>| {
        objects.add(Body::Stream(
            Dict::new().with("Filter", Obj::name("FlateDecode")),
            deflated,
        ))
    };
    let resources = stream(objects, flate(&data.resources));
    let blocks = stream(objects, blocks_data);
    let mut private = Dict::new()
        .with("CompositeImage", Obj::Ref(composite))
        .with("EmbedFonts", Obj::Bool(true))
        .with("ExportCrispy", Obj::Bool(true))
        .with("ImageResources", Obj::Ref(resources))
        .with("RoundTrip", Obj::Bool(true))
        .with("SaveTransparency", Obj::Bool(true))
        .with("StandardImageFileData", Obj::Ref(blocks))
        .with("StandardImageFileLength", Obj::Int(blocks_len as i64))
        .with("UseTextOutlines", Obj::Bool(false));
    if let Some(spots) = spot_channels(data, objects, owned)? {
        private.set("SpotChannels", spots);
    }
    if data.mode == MODE_INDEXED {
        private.set(
            "TransparentIndex",
            Obj::Int(super::photoshop_modes::transparent_index(&data.resources)),
        );
    }
    let private = objects.add(Body::Obj(private.into()));
    owned.extend([composite, resources, blocks, private]);
    Some(
        Dict::new()
            .with("LastModified", Obj::text(date))
            .with("Private", Obj::Ref(private))
            .into(),
    )
}
