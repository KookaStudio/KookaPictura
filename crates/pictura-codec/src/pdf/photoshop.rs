//! Photoshop's own editing data (`/PieceInfo /AdobePhotoshop`), split from the
//! PSD the `/Pictura` payload embeds so the two always describe one document
//! (OpenSpec change `photoshop-pdf-editing-interop`, design D2). The inverse of
//! [`super::read::photoshop_psd`]; the layout is read from Photoshop-saved PDFs.

use super::object::{Body, Dict, Obj, Objects};
use super::{flate, icc_stream};
use crate::image_resources::ICC_PROFILE;

/// The three streams of Photoshop's `/Private` dictionary, before deflating.
pub(crate) struct EditingData {
    /// The PSD image-resources section.
    pub(super) resources: Vec<u8>,
    /// `8BIM` `Layr`, `LMsk`, then the additional layer information, each
    /// padded to 4 bytes.
    pub(super) blocks: Vec<u8>,
    pub(super) width: u32,
    pub(super) height: u32,
    pub(super) depth: u16,
    /// The PDF colour-channel count: 1, 3, or 4.
    pub(super) colors: usize,
    pub(super) mode: u16,
    /// Interleaved, big-endian at 16 bits, CMYK as ink amount.
    pub(super) samples: Vec<u8>,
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

fn pad4(out: &mut Vec<u8>) {
    out.resize(out.len().next_multiple_of(4), 0);
}

/// The global layer mask Photoshop writes when the document sets none: RGB
/// overlay, red, 50% opacity, kind 128, one pad byte. A PSD may leave the
/// section empty, but editing data with an empty `LMsk` and no image resources
/// failed to open in Photoshop CC 2015 with an end-of-file error.
const DEFAULT_GLOBAL_MASK: [u8; 14] = [
    0x00, 0x00, 0xff, 0xff, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x32, 0x80, 0x00,
];

fn global_mask_block(out: &mut Vec<u8>, mask: &[u8]) {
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

fn block(out: &mut Vec<u8>, key: &[u8; 4], data: &[u8]) {
    out.extend_from_slice(b"8BIM");
    out.extend_from_slice(key);
    out.extend_from_slice(&(data.len() as u32).to_be_bytes());
    out.extend_from_slice(data);
    pad4(out);
}

/// Split a version-1 PSD into Photoshop's editing data, or `None` outside the
/// subset (design D3): a PSB, a mode other than Gray, RGB, CMYK, or Lab, a
/// depth other than 8 or 16, or no merged image.
///
/// ponytail: Raw and RLE merged images only; the PSD writer emits no other
/// composite compression.
pub(crate) fn split(psd: &[u8]) -> Option<EditingData> {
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
    let resources = psd.get(at + 4..at + 4 + be32(psd, at)?)?.to_vec();
    at += 4 + resources.len();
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
            blocks.extend_from_slice(psd.get(at..at + 12 + len)?);
            pad4(&mut blocks);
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

    let bytes = usize::from(depth / 8);
    let row = width.checked_mul(bytes)?;
    let plane = row.checked_mul(height)?;
    let planes = merged_planes(psd.get(image_data..)?, colors, channels, row, height)?;
    let mut samples = vec![0u8; plane.checked_mul(colors)?];
    let invert = mode == MODE_CMYK;
    for (c, data) in planes.chunks_exact(plane).enumerate() {
        for p in 0..width * height {
            for b in 0..bytes {
                let v = data[p * bytes + b];
                samples[(p * colors + c) * bytes + b] = if invert { 255 - v } else { v };
            }
        }
    }
    Some(EditingData {
        resources,
        blocks,
        width: width as u32,
        height: height as u32,
        depth,
        colors,
        mode,
        samples,
    })
}

/// The first `colors` planes of a PSD's image-data section, plane-major.
fn merged_planes(
    data: &[u8],
    colors: usize,
    channels: usize,
    row: usize,
    height: usize,
) -> Option<Vec<u8>> {
    let plane = row * height;
    match be16(data, 0)? {
        0 => Some(data.get(2..2 + plane * colors)?.to_vec()),
        1 => {
            let counts = data.get(2..2 + 2 * channels * height)?;
            let mut at = 2 + counts.len();
            let mut out = vec![0u8; plane * colors];
            for (r, line) in out.chunks_exact_mut(row).enumerate() {
                let len = be16(counts, r * 2)?;
                crate::read::decode_packbits(data.get(at..at + len)?, line).ok()?;
                at += len;
            }
            Some(out)
        }
        _ => None,
    }
}

/// The ICC profile in a PSD image-resources section.
fn icc_resource(resources: &[u8]) -> Option<&[u8]> {
    let mut at = 0;
    while at + 12 <= resources.len() && resources.get(at..at + 4)? == b"8BIM" {
        let id = be16(resources, at + 4)? as u16;
        let name = 1 + usize::from(*resources.get(at + 6)?);
        at += 6 + name + name % 2;
        let len = be32(resources, at)?;
        let data = resources.get(at + 4..at + 4 + len)?;
        if id == ICC_PROFILE {
            return Some(data);
        }
        at += 4 + len + len % 2;
    }
    None
}

/// TIFF predictor 2: each sample minus the same channel's left neighbour.
fn predict(samples: &[u8], width: usize, colors: usize, bytes: usize) -> Vec<u8> {
    let mut out = samples.to_vec();
    let row = width * colors * bytes;
    for (src, dst) in samples.chunks_exact(row).zip(out.chunks_exact_mut(row)) {
        for i in colors..width * colors {
            if bytes == 1 {
                dst[i] = src[i].wrapping_sub(src[i - colors]);
            } else {
                let at = i * 2;
                let back = at - colors * 2;
                let prev = u16::from_be_bytes([src[back], src[back + 1]]);
                let cur = u16::from_be_bytes([src[at], src[at + 1]]);
                dst[at..at + 2].copy_from_slice(&cur.wrapping_sub(prev).to_be_bytes());
            }
        }
    }
    out
}

/// Add the editing data's objects to `owned` and return the
/// `/PieceInfo /AdobePhotoshop` dictionary. The flags mirror Photoshop's own
/// output for a type document (design D5).
pub(crate) fn piece_info(
    data: &EditingData,
    objects: &mut Objects,
    owned: &mut Vec<u32>,
    date: &str,
    minor: u8,
) -> Obj {
    let n = data.colors as u8;
    let space = match (data.mode, icc_resource(&data.resources)) {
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
        flate(&predict(
            &data.samples,
            data.width as usize,
            data.colors,
            usize::from(data.depth / 8),
        )),
    ));
    let stream = |objects: &mut Objects, bytes: &[u8]| {
        objects.add(Body::Stream(
            Dict::new().with("Filter", Obj::name("FlateDecode")),
            flate(bytes),
        ))
    };
    let resources = stream(objects, &data.resources);
    let blocks = stream(objects, &data.blocks);
    let private = objects.add(Body::Obj(
        Dict::new()
            .with("CompositeImage", Obj::Ref(composite))
            .with("EmbedFonts", Obj::Bool(true))
            .with("ExportCrispy", Obj::Bool(true))
            .with("ImageResources", Obj::Ref(resources))
            .with("RoundTrip", Obj::Bool(true))
            .with("SaveTransparency", Obj::Bool(true))
            .with("StandardImageFileData", Obj::Ref(blocks))
            .with(
                "StandardImageFileLength",
                Obj::Int(data.blocks.len() as i64),
            )
            .with("UseTextOutlines", Obj::Bool(false))
            .into(),
    ));
    owned.extend([composite, resources, blocks, private]);
    Dict::new()
        .with("LastModified", Obj::text(date))
        .with("Private", Obj::Ref(private))
        .into()
}
