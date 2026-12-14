//! AVIF still-image import and export (#1834), independent of Qt plugins and
//! of any C codec library: the container is parsed here, AV1 is decoded by
//! rav1d and encoded by rav1e.
//!
//! AVIF is a post-CS6 format, so nothing here claims Photoshop parity.

mod container;
mod decode;
mod encode;
mod writer;

use crate::jpeg2000::native::NativeImage;
use crate::probe::ImageBudget;
use container::{Coded, Nclx, Transform};
use decode::{Decoder, Picture};
use pictura_core::{BitDepth, Document};

pub(crate) use encode::encode_document;
pub use encode::AvifOptions;

/// Whether `bytes` are an AVIF file: an `ftyp` naming `avif` or `avis`.
/// Content decides, not the file name.
pub fn is_avif(bytes: &[u8]) -> bool {
    container::is_avif(bytes)
}

/// A decoded still image: planar samples at their native depth.
struct Decoded {
    width: u32,
    height: u32,
    bits: u8,
    colours: Vec<Vec<u16>>,
    alpha: Option<Vec<u16>>,
    nclx: Nclx,
}

fn fits(width: u32, height: u32, budget: ImageBudget) -> bool {
    width > 0
        && height > 0
        && width <= budget.max_dimension
        && height <= budget.max_dimension
        && u64::from(width) * u64::from(height) * 4 <= budget.max_alloc_bytes
}

/// Decode `coded` to planes (colour, or one alpha plane when `alpha`), at the
/// coded bit depth. Grid tiles must agree in depth and chroma kind.
fn decode_coded(
    decoder: &mut Decoder,
    coded: &Coded,
    nclx: Option<Nclx>,
    alpha: bool,
) -> Option<(Vec<Vec<u16>>, u8, Nclx)> {
    let planes_of = |picture: &Picture| -> (Vec<Vec<u16>>, Nclx) {
        let colour = nclx.unwrap_or(picture.colour);
        if alpha {
            (vec![decode::alpha_plane(picture)], colour)
        } else {
            (decode::to_planes(picture, colour), colour)
        }
    };
    match coded {
        Coded::Single {
            data,
            width,
            height,
        } => {
            let picture = decoder.decode(data)?;
            if picture.width < *width || picture.height < *height {
                return None;
            }
            let (planes, colour) = planes_of(&picture);
            let planes = planes
                .into_iter()
                .map(|plane| crop(&plane, picture.width, *width, *height))
                .collect();
            Some((planes, picture.bits, colour))
        }
        Coded::Grid {
            columns,
            width,
            height,
            tile_width,
            tile_height,
            tiles,
            ..
        } => {
            let (w, h) = (*width as usize, *height as usize);
            let mut out: Vec<Vec<u16>> = Vec::new();
            let mut format = None;
            for (index, data) in tiles.iter().enumerate() {
                let picture = decoder.decode(data)?;
                if picture.width != *tile_width || picture.height != *tile_height {
                    return None;
                }
                let (planes, colour) = planes_of(&picture);
                let kind = (picture.bits, planes.len(), colour);
                if *format.get_or_insert(kind) != kind {
                    return None;
                }
                if out.is_empty() {
                    out = vec![vec![0u16; w * h]; planes.len()];
                }
                let x0 = (index as u32 % columns * tile_width) as usize;
                let y0 = (index as u32 / columns * tile_height) as usize;
                let tw = *tile_width as usize;
                for (dst, src) in out.iter_mut().zip(&planes) {
                    for ty in 0..(*tile_height as usize).min(h.saturating_sub(y0)) {
                        let run = tw.min(w - x0);
                        let at = (y0 + ty) * w + x0;
                        dst[at..at + run].copy_from_slice(&src[ty * tw..ty * tw + run]);
                    }
                }
            }
            let (bits, _, colour) = format?;
            Some((out, bits, colour))
        }
    }
}

fn crop(plane: &[u16], stride: u32, width: u32, height: u32) -> Vec<u16> {
    if stride == width && plane.len() == (width * height) as usize {
        return plane.to_vec();
    }
    (0..height as usize)
        .flat_map(|y| {
            let at = y * stride as usize;
            plane[at..at + width as usize].iter().copied()
        })
        .collect()
}

/// Rescale `v` from `from` bits to `to` bits, rounding.
fn rescale(v: u16, from: u8, to: u8) -> u16 {
    if from == to {
        return v;
    }
    let (from, to) = ((1u32 << from) - 1, (1u32 << to) - 1);
    ((u32::from(v) * to + from / 2) / from) as u16
}

fn apply(
    planes: &mut [Vec<u16>],
    (width, height): &mut (u32, u32),
    transform: Transform,
) -> Option<()> {
    let (w, h) = (*width as usize, *height as usize);
    match transform {
        Transform::Clap([cw, ch, ho, vo]) => {
            // HEIF: the aperture is centred at the image centre plus the
            // offset; only whole-pixel apertures are applied.
            let ratio = |(n, d): (i64, i64)| n as f64 / d as f64;
            let (cw, ch) = (ratio(cw), ratio(ch));
            let left = ratio(ho) + (w as f64 - 1.0) / 2.0 - (cw - 1.0) / 2.0;
            let top = ratio(vo) + (h as f64 - 1.0) / 2.0 - (ch - 1.0) / 2.0;
            let whole = |v: f64| (v.fract() == 0.0 && v >= 0.0).then_some(v as usize);
            let (left, top, cw, ch) = (whole(left)?, whole(top)?, whole(cw)?, whole(ch)?);
            if cw == 0 || ch == 0 || left + cw > w || top + ch > h {
                return None;
            }
            for plane in planes.iter_mut() {
                *plane = (top..top + ch)
                    .flat_map(|y| plane[y * w + left..y * w + left + cw].iter().copied())
                    .collect();
            }
            *width = cw as u32;
            *height = ch as u32;
        }
        Transform::Rotate(angle) => {
            for _ in 0..angle {
                // 90° anti-clockwise: (x, y) moves to (y, w - 1 - x).
                let (w, h) = (*width as usize, *height as usize);
                for plane in planes.iter_mut() {
                    let mut out = vec![0u16; w * h];
                    for y in 0..h {
                        for x in 0..w {
                            out[(w - 1 - x) * h + y] = plane[y * w + x];
                        }
                    }
                    *plane = out;
                }
                std::mem::swap(width, height);
            }
        }
        Transform::Mirror(axis) => {
            for plane in planes.iter_mut() {
                if axis == 0 {
                    for row in plane.chunks_exact_mut(w) {
                        row.reverse();
                    }
                } else {
                    let rows: Vec<Vec<u16>> =
                        plane.chunks_exact(w).rev().map(<[u16]>::to_vec).collect();
                    *plane = rows.concat();
                }
            }
        }
    }
    Some(())
}

fn decode_image(bytes: &[u8], budget: ImageBudget) -> Option<(Decoded, container::Parsed)> {
    let parsed = container::parse(bytes, budget.max_alloc_bytes)?;
    let (width, height) = parsed.color.size();
    if !fits(width, height, budget) {
        return None;
    }
    let max_pixels = budget.max_alloc_bytes / 4;
    let mut decoder = Decoder::new(max_pixels)?;
    let (mut colours, bits, nclx) = decode_coded(&mut decoder, &parsed.color, parsed.nclx, false)?;
    let mut alpha = match &parsed.alpha {
        Some(coded) => {
            let (planes, alpha_bits, _) = decode_coded(&mut decoder, coded, None, true)?;
            let plane = planes.into_iter().next()?;
            Some(
                plane
                    .into_iter()
                    .map(|a| rescale(a, alpha_bits, bits))
                    .collect::<Vec<_>>(),
            )
        }
        None => None,
    };
    if parsed.premultiplied {
        let max = (1u32 << bits) - 1;
        let alpha = alpha.as_ref()?;
        for plane in &mut colours {
            for (c, &a) in plane.iter_mut().zip(alpha) {
                *c = if a == 0 {
                    0
                } else {
                    ((u32::from(*c) * max + u32::from(a) / 2) / u32::from(a)).min(max) as u16
                };
            }
        }
    }
    let mut size = (width, height);
    for &transform in &parsed.transforms {
        let before = size;
        apply(&mut colours, &mut size, transform)?;
        if let Some(alpha) = alpha.as_mut() {
            let mut alpha_size = before;
            apply(std::slice::from_mut(alpha), &mut alpha_size, transform)?;
        }
    }
    Some((
        Decoded {
            width: size.0,
            height: size.1,
            bits,
            colours,
            alpha,
            nclx,
        },
        parsed,
    ))
}

/// The profile an AVIF declares: its ICC when present and of the right
/// colour space, otherwise one built from its CICP values; `None` for sRGB or
/// an unspecified description.
fn profile(parsed: &container::Parsed, nclx: Nclx, gray: bool) -> Option<Vec<u8>> {
    if let Some(icc) = &parsed.icc {
        let space = icc.get(16..20)?;
        let ok = if gray {
            space == b"GRAY"
        } else {
            space == b"RGB "
        };
        return (ok && pictura_color::Profile::from_icc(icc).is_ok()).then(|| icc.clone());
    }
    if gray || (nclx.primaries, nclx.transfer) == (1, 13) {
        return None;
    }
    pictura_color::Profile::from_cicp(nclx.primaries, nclx.transfer).map(|p| p.to_icc())
}

fn resources(parsed: &container::Parsed) -> Vec<crate::ImageResource> {
    let mut out = Vec::new();
    if let Some(exif) = &parsed.exif {
        out.push(crate::frame_image_resource(crate::EXIF_DATA_1, "", exif));
    }
    if let Some(xmp) = &parsed.xmp {
        out.push(crate::frame_image_resource(crate::XMP_METADATA, "", xmp));
    }
    out
}

/// Decode an AVIF to a Gray or RGB document: 8-bit files at 8 bits, 10- and
/// 12-bit files at 16 bits with native source planes. `None` for input that
/// is not a supported still AVIF or is over `budget`.
pub fn decode_document(bytes: &[u8], name: &str, budget: ImageBudget) -> Option<Document> {
    let (decoded, parsed) = decode_image(bytes, budget)?;
    let high = decoded.bits > 8;
    let target = if high { 16 } else { 8 };
    let gray = decoded.colours.len() == 1;
    let channels = decoded.colours.len() + usize::from(decoded.alpha.is_some());
    let pixels = u64::from(decoded.width) * u64::from(decoded.height);
    if high && pixels * channels as u64 * 2 > budget.max_document_bytes {
        return None;
    }
    let widen = |plane: Vec<u16>| -> Vec<u16> {
        plane
            .into_iter()
            .map(|v| rescale(v, decoded.bits, target))
            .collect()
    };
    let native = NativeImage {
        width: decoded.width,
        height: decoded.height,
        depth: if high {
            BitDepth::Sixteen
        } else {
            BitDepth::Eight
        },
        icc: profile(&parsed, decoded.nclx, gray),
        colours: decoded.colours.into_iter().map(widen).collect(),
        alpha: decoded.alpha.map(widen),
        palette: None,
        indices: None,
        retain_indexed: false,
    };
    crate::jpeg2000::native::build(native, name, &resources(&parsed))
}

/// Decode an AVIF to tightly packed RGBA8888 (gray expanded, missing alpha
/// opaque) for Place and other 8-bit edges; colour is not converted.
pub fn decode(bytes: &[u8], budget: ImageBudget) -> Option<(Vec<u8>, u32, u32)> {
    let (decoded, _) = decode_image(bytes, budget)?;
    let n = (decoded.width as usize).checked_mul(decoded.height as usize)?;
    let narrow = |v: u16| rescale(v, decoded.bits, 8) as u8;
    let mut rgba = Vec::with_capacity(n.checked_mul(4)?);
    for i in 0..n {
        let r = narrow(*decoded.colours.first()?.get(i)?);
        let (g, b) = match decoded.colours.len() {
            1 => (r, r),
            _ => (narrow(decoded.colours[1][i]), narrow(decoded.colours[2][i])),
        };
        let a = decoded.alpha.as_ref().map_or(255, |a| narrow(a[i]));
        rgba.extend_from_slice(&[r, g, b, a]);
    }
    Some((rgba, decoded.width, decoded.height))
}

/// The profile an AVIF declares in its container (ICC, or RGB CICP other
/// than sRGB), for the import-time profile probe.
pub(crate) fn embedded_profile(bytes: &[u8]) -> Option<Vec<u8>> {
    let parsed = container::parse(bytes, u64::MAX)?;
    if let Some(icc) = parsed.icc {
        return Some(icc);
    }
    let nclx = parsed.nclx?;
    if (nclx.primaries, nclx.transfer) == (1, 13) {
        return None;
    }
    pictura_color::Profile::from_cicp(nclx.primaries, nclx.transfer).map(|p| p.to_icc())
}

#[cfg(test)]
mod tests;
