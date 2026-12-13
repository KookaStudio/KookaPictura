//! Standalone JPEG 2000 import and lossless export.
mod boxes;
pub(crate) mod native;
mod write;

use crate::probe::ImageBudget;
use jpeg2k::{ColorSpace, CoreImage, CoreImageComp, EncodeParameters, Image};
pub use native::document as decode_document;

pub(crate) fn embedded_profile(bytes: &[u8]) -> Option<Vec<u8>> {
    boxes::header(bytes)?.icc
}

pub fn is_jpeg2000(bytes: &[u8]) -> bool {
    bytes.starts_with(&[0xff, 0x4f]) || bytes.starts_with(b"\0\0\0\x0cjP  \r\n\x87\n")
}

#[cfg(test)]
fn codestream(bytes: &[u8]) -> Option<&[u8]> {
    if bytes.starts_with(&[0xff, 0x4f]) {
        return Some(bytes);
    }
    let mut at = 0usize;
    let mut stream = None;
    while at.checked_add(8)? <= bytes.len() {
        let len = u32::from_be_bytes(bytes.get(at..at + 4)?.try_into().ok()?) as usize;
        let kind = bytes.get(at + 4..at + 8)?;
        let (header, end) = if len == 1 {
            let extended = u64::from_be_bytes(bytes.get(at + 8..at + 16)?.try_into().ok()?);
            (16usize, at.checked_add(usize::try_from(extended).ok()?)?)
        } else if len == 0 {
            (8, bytes.len())
        } else {
            (8, at.checked_add(len)?)
        };
        if end > bytes.len() || end < at.checked_add(header)? {
            return None;
        }
        if kind == b"jp2h" && has_palette_boxes(bytes.get(at + header..end)?)? {
            return None;
        }
        if kind == b"jp2c" {
            if stream.is_some() {
                return None;
            }
            stream = Some(bytes.get(at + header..end)?);
        }
        at = end;
    }
    if at != bytes.len() {
        return None;
    }
    stream
}

#[cfg(test)]
fn has_palette_boxes(mut bytes: &[u8]) -> Option<bool> {
    while !bytes.is_empty() {
        if bytes.len() < 8 {
            return None;
        }
        let len = u32::from_be_bytes(bytes[..4].try_into().ok()?) as usize;
        let kind = &bytes[4..8];
        let (header, end) = if len == 1 {
            let extended = u64::from_be_bytes(bytes.get(8..16)?.try_into().ok()?);
            (16usize, usize::try_from(extended).ok()?)
        } else if len == 0 {
            (8, bytes.len())
        } else {
            (8, len)
        };
        if end < header || end > bytes.len() {
            return None;
        }
        if kind == b"pclr" || kind == b"cmap" {
            return Some(true);
        }
        bytes = &bytes[end..];
    }
    Some(false)
}

pub fn decode(bytes: &[u8], budget: ImageBudget) -> Option<(Vec<u8>, u32, u32)> {
    if !is_jpeg2000(bytes) {
        return None;
    }
    let decoded = native::decode(bytes, budget)?;
    Some((decoded.rgba8()?, decoded.width, decoded.height))
}

pub(crate) use write::document as encode_document;

pub fn encode(rgba: &[u8], w: u32, h: u32, jp2: bool) -> Option<Vec<u8>> {
    let pixels = (w as usize).checked_mul(h as usize)?;
    if pixels == 0 || rgba.len() != pixels.checked_mul(4)? {
        return None;
    }
    let has_alpha = jp2 && rgba.as_chunks::<4>().0.iter().any(|p| p[3] != 255);
    let count = if has_alpha { 4 } else { 3 };
    let mut comps = Vec::with_capacity(count);
    for c in 0..count {
        let data = rgba
            .as_chunks::<4>()
            .0
            .iter()
            .map(|p| {
                if !jp2 && c < 3 {
                    let a = u32::from(p[3]);
                    ((u32::from(p[c]) * a + 255 * (255 - a) + 127) / 255) as i32
                } else {
                    i32::from(p[c])
                }
            })
            .collect();
        comps.push(CoreImageComp {
            dx: 1,
            dy: 1,
            w,
            h,
            x0: 0,
            y0: 0,
            prec: 8,
            bpp: 8,
            sgnd: 0,
            resno_decoded: 0,
            factor: 0,
            alpha: u16::from(c == 3),
            data,
        });
    }
    let image = Image::from_core_image(CoreImage {
        x0: 0,
        y0: 0,
        x1: w,
        y1: h,
        numcomps: count as u32,
        color_space: ColorSpace::Srgb,
        comps,
        icc_profile_buf: Vec::new(),
        icc_profile_is_cielab: false,
    });
    let levels = (u32::BITS - w.min(h).leading_zeros()).min(6);
    let params = EncodeParameters::new()
        .num_resolutions(levels)
        .irreversible(false)
        .layer_rate(0.0);
    if jp2 {
        image.encode_jp2(params).ok()
    } else {
        image.encode(params).ok()
    }
}

#[cfg(test)]
mod tests;
