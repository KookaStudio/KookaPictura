//! Photoshop's own editing data (`/PieceInfo /AdobePhotoshop`), split from the
//! PSD the `/Pictura` payload embeds so the two always describe one document
//! (OpenSpec change `photoshop-pdf-editing-interop`, design D2). The inverse of
//! [`super::read::photoshop_psd`]; the layout is read from Photoshop-saved PDFs.

use std::borrow::Cow;
use std::io::Write as _;

use super::object::{Body, Dict, Obj, Objects};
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
    merged: Merged<'a>,
}

/// The colour planes of a PSD's merged image, read a row at a time.
enum Merged<'a> {
    /// Plane-major raw samples.
    Raw(&'a [u8]),
    /// One PackBits run per colour-plane row, plane-major.
    Rle(Vec<&'a [u8]>),
}

const MODE_GRAY: u16 = 1;
const MODE_RGB: u16 = 3;
const MODE_CMYK: u16 = 4;
const MODE_LAB: u16 = 9;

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
/// subset (design D3): a PSB, a mode other than Gray, RGB, CMYK, or Lab, a
/// depth other than 8 or 16, or no merged image. `ppi` fills a missing
/// ResolutionInfo resource: Photoshop's own editing data always carries one,
/// and editing data without image resources failed to open there. Only this
/// copy gets it; the `/Pictura` payload stays as the document is.
///
/// ponytail: Raw and RLE merged images only; the PSD writer emits no other
/// composite compression.
pub(crate) fn split(psd: &[u8], ppi: f64) -> Option<EditingData<'_>> {
    if !psd.starts_with(b"8BPS") || be16(psd, 4)? != 1 {
        return None;
    }
    let (channels, height, width) = (be16(psd, 12)?, be32(psd, 14)?, be32(psd, 18)?);
    let (depth, mode) = (be16(psd, 22)? as u16, be16(psd, 24)? as u16);
    let colors = match mode {
        MODE_GRAY => 1,
        MODE_RGB | MODE_LAB => 3,
        MODE_CMYK => 4,
        _ => return None,
    };
    if !(depth == 8 || depth == 16) || channels < colors || width == 0 || height == 0 {
        return None;
    }

    let mut at = 26;
    at += 4 + be32(psd, at)?;
    let section = psd.get(at + 4..at + 4 + be32(psd, at)?)?;
    at += 4 + section.len();
    let resources = if has_resource(section, RESOLUTION_INFO) {
        Cow::Borrowed(section)
    } else {
        let mut with = section.to_vec();
        with.extend_from_slice(&resolution_resource(ppi));
        Cow::Owned(with)
    };
    let section_end = at + 4 + be32(psd, at)?;
    let image_data = section_end;
    at += 4;
    let mut blocks = Vec::new();
    if at < section_end {
        let layer_info = psd.get(at + 4..at + 4 + be32(psd, at)?)?;
        block(&mut blocks, b"Layr", layer_info);
        at += 4 + layer_info.len();
        let global_mask = psd.get(at + 4..at + 4 + be32(psd, at)?)?;
        global_mask_block(&mut blocks, global_mask);
        at += 4 + global_mask.len();
        while at + 12 <= section_end && psd.get(at..at + 2)? == b"8B" {
            let len = be32(psd, at + 8)?;
            blocks.push(Cow::Borrowed(psd.get(at..at + 12 + len)?));
            pad4(&mut blocks, len);
            at += 12 + len;
            // The PSD pads each block to 2 or 4 bytes with zeros.
            while at < section_end && psd[at] == 0 {
                at += 1;
            }
        }
    } else {
        block(&mut blocks, b"Layr", &[]);
        global_mask_block(&mut blocks, &[]);
    }

    let row = width.checked_mul(usize::from(depth / 8))?;
    let merged = merged_planes(psd.get(image_data..)?, colors, channels, row, height)?;
    Some(EditingData {
        resources,
        blocks,
        width: width as u32,
        height: height as u32,
        depth,
        colors,
        mode,
        merged,
    })
}

/// The first `colors` planes of a PSD's image-data section.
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

    /// Composite row `y` into `out` (interleaved, CMYK as ink amount), using
    /// `plane` as one plane row of scratch.
    fn row(&self, y: usize, out: &mut [u8], plane: &mut [u8]) -> Option<()> {
        let (width, height, bytes) = (self.width as usize, self.height as usize, self.bytes());
        let row = width * bytes;
        let invert = self.mode == MODE_CMYK;
        for c in 0..self.colors {
            let src: &[u8] = match &self.merged {
                Merged::Raw(data) => {
                    data.get((c * height + y) * row..(c * height + y + 1) * row)?
                }
                Merged::Rle(runs) => {
                    crate::read::decode_packbits(runs.get(c * height + y)?, plane).ok()?;
                    plane
                }
            };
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
        let mut plane = vec![0u8; width * bytes];
        let mut z = flate2::write::ZlibEncoder::new(Vec::new(), flate2::Compression::default());
        for y in 0..self.height as usize {
            self.row(y, &mut out, &mut plane)?;
            predict_row(&mut out, self.colors, bytes);
            z.write_all(&out).ok()?;
        }
        z.finish().ok()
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
        let mut plane = vec![0u8; width * bytes];
        let mut all = Vec::new();
        for y in 0..self.height as usize {
            self.row(y, &mut out, &mut plane).expect("a row");
            all.extend_from_slice(&out);
        }
        all
    }
}

/// Resource `wanted`'s data in a PSD image-resources section.
fn resource(resources: &[u8], wanted: u16) -> Option<&[u8]> {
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
    let composite_data = data.composite_stream()?;
    let (blocks_len, blocks_data) = data.blocks_stream()?;
    let n = data.colors as u8;
    let space = match (data.mode, resource(&data.resources, ICC_PROFILE)) {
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
    };
    let bpc = Obj::Int(i64::from(data.depth));
    let composite = objects.add(Body::Stream(
        Dict::typed("XObject")
            .with("Subtype", Obj::name("Image"))
            .with("Name", Obj::name("X"))
            .with("Width", Obj::Int(i64::from(data.width)))
            .with("Height", Obj::Int(i64::from(data.height)))
            .with("BitsPerComponent", bpc.clone())
            .with("ColorSpace", space)
            .with("Filter", Obj::name("FlateDecode"))
            .with(
                "DecodeParms",
                Dict::new()
                    .with("Predictor", Obj::Int(2))
                    .with("Colors", Obj::Int(i64::from(n)))
                    .with("BitsPerComponent", bpc)
                    .with("Columns", Obj::Int(i64::from(data.width)))
                    .into(),
            ),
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
    let private = objects.add(Body::Obj(
        Dict::new()
            .with("CompositeImage", Obj::Ref(composite))
            .with("EmbedFonts", Obj::Bool(true))
            .with("ExportCrispy", Obj::Bool(true))
            .with("ImageResources", Obj::Ref(resources))
            .with("RoundTrip", Obj::Bool(true))
            .with("SaveTransparency", Obj::Bool(true))
            .with("StandardImageFileData", Obj::Ref(blocks))
            .with("StandardImageFileLength", Obj::Int(blocks_len as i64))
            .with("UseTextOutlines", Obj::Bool(false))
            .into(),
    ));
    owned.extend([composite, resources, blocks, private]);
    Some(
        Dict::new()
            .with("LastModified", Obj::text(date))
            .with("Private", Obj::Ref(private))
            .into(),
    )
}
