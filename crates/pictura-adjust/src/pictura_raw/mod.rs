//! Pictura Raw: our reimplementation of the Camera Raw image-adjustment tabs,
//! applied to an 8-bit RGB/RGBA buffer in `f32`.
//!
//! Pipeline order: Basic (white balance, exposure, contrast,
//! highlights/shadows/whites/blacks, clarity, vibrance, saturation) -> Tone Curve
//! -> Detail -> HSL/Grayscale -> Split Toning -> Lens Corrections -> Effects ->
//! Camera Calibration. Adobe's PV2012 curves are closed, so every stage is an
//! approximation and marked `ponytail:` inline. The pass is deterministic and a
//! default (all-`None`) [`PicturaRawSettings`] is a byte-identical no-op.

mod basic;
mod calibration;
mod detail;
mod effects;
mod hsl;
mod lens;
mod ranges;
mod split_toning;
mod tile;
#[cfg(test)]
mod tile_tests;
pub use tile::{raw_tile_halo, with_raw_tile};
mod tone_curve;
mod tools;

#[cfg(test)]
mod rgb16_tests;
#[cfg(test)]
mod tests;

use pictura_core::{PicturaRawSettings, PixelBuffer};

use crate::types::AdjustError;

/// The shared working set: three `f32` planes plus their dimensions. Stages
/// mutate these in place so no stage quantizes through 8-bit between them.
pub(crate) struct Planes {
    pub(crate) r: Vec<f32>,
    pub(crate) g: Vec<f32>,
    pub(crate) b: Vec<f32>,
    pub(crate) w: usize,
    pub(crate) h: usize,
}

impl Planes {
    pub(crate) fn len(&self) -> usize {
        self.r.len()
    }
}

fn cancelled() -> bool {
    pictura_core::job::current().is_some_and(|token| token.cancelled())
}

fn checkpoint() -> Result<(), AdjustError> {
    if cancelled() {
        Err(AdjustError::Unsupported("Raw development cancelled".into()))
    } else {
        Ok(())
    }
}

/// Apply the Pictura Raw controls to `input`, working in `f32` and preserving
/// the channel count and alpha.
pub fn render_pictura_raw(
    input: &PixelBuffer,
    settings: &PicturaRawSettings,
) -> Result<PixelBuffer, AdjustError> {
    let ch = input.channels as usize;
    if ch != 3 && ch != 4 {
        return Err(AdjustError::Unsupported(format!(
            "channel count {ch} is not supported (expected 3 or 4)"
        )));
    }
    let n = input.pixel_count();
    if n == 0 {
        return Err(AdjustError::InvalidParams("empty buffer".into()));
    }
    if input.data.len() != n * ch {
        return Err(AdjustError::InvalidParams(
            "buffer length does not match width*height*channels".into(),
        ));
    }
    // An entirely unset settings value is a byte-identical no-op.
    checkpoint()?;
    if settings == &PicturaRawSettings::default() {
        return Ok(input.clone());
    }

    let (src_w, src_h) = (input.width as usize, input.height as usize);
    let (w, h, planar) = if settings.tools.has_geometry() {
        // PixelBuffer is planar while the geometry sampler works interleaved.
        let in_planar = &input.data;
        let interleaved: Vec<u8> = (0..n)
            .flat_map(|i| (0..ch).map(move |c| in_planar[c * n + i]))
            .collect();
        let Some((nw, nh, data)) =
            tools::apply_geometry_u8(src_w, src_h, &interleaved, ch, &settings.tools)
        else {
            return Ok(input.clone());
        };
        let plane = nw * nh;
        let mut planar = vec![0u8; plane * ch];
        for i in 0..plane {
            for c in 0..ch {
                planar[c * plane + i] = data[i * ch + c];
            }
        }
        (nw, nh, planar)
    } else {
        (src_w, src_h, input.data.to_vec())
    };
    let n = w * h;
    let mut p = Planes {
        r: vec![0f32; n],
        g: vec![0f32; n],
        b: vec![0f32; n],
        w,
        h,
    };
    for i in 0..n {
        if i.is_multiple_of(16384) {
            checkpoint()?;
        }
        p.r[i] = planar[i] as f32 / 255.0;
        p.g[i] = planar[n + i] as f32 / 255.0;
        p.b[i] = planar[2 * n + i] as f32 / 255.0;
    }

    run_stages(&mut p, settings, None)?;

    let mut out = PixelBuffer::new(w as u32, h as u32, input.channels);
    for i in 0..n {
        if i.is_multiple_of(16384) {
            checkpoint()?;
        }
        out.data[i] = (p.r[i] * 255.0).round().clamp(0.0, 255.0) as u8;
        out.data[n + i] = (p.g[i] * 255.0).round().clamp(0.0, 255.0) as u8;
        out.data[2 * n + i] = (p.b[i] * 255.0).round().clamp(0.0, 255.0) as u8;
    }
    if ch == 4 {
        out.data[3 * n..4 * n].copy_from_slice(&planar[3 * n..4 * n]);
    }
    Ok(out)
}

/// Apply the Pictura Raw controls to interleaved 16-bit RGB, `width × height
/// × 3`, with the same stages as [`render_pictura_raw`], so no stage quantizes
/// through 8 bits.
pub fn render_pictura_raw_rgb16(
    width: usize,
    height: usize,
    rgb: &[u16],
    settings: &PicturaRawSettings,
) -> Result<Vec<u16>, AdjustError> {
    render_pictura_raw_rgb16_sized(width, height, rgb, settings).map(|(_, _, rgb)| rgb)
}

/// [`render_pictura_raw_rgb16`] carrying the transformed dimensions when the
/// tool state contains rotate/crop/straighten geometry.
pub fn render_pictura_raw_rgb16_sized(
    width: usize,
    height: usize,
    rgb: &[u16],
    settings: &PicturaRawSettings,
) -> Result<(usize, usize, Vec<u16>), AdjustError> {
    render_pictura_raw_rgb16_with_depth(width, height, rgb, settings, None)
}

/// Depth is source data in normalized near-to-far order, before tool geometry.
pub fn render_pictura_raw_rgb16_with_depth(
    width: usize,
    height: usize,
    rgb: &[u16],
    settings: &PicturaRawSettings,
    depth: Option<&[u8]>,
) -> Result<(usize, usize, Vec<u16>), AdjustError> {
    let n = width * height;
    if n == 0 {
        return Err(AdjustError::InvalidParams("empty buffer".into()));
    }
    if rgb.len() != n * 3 {
        return Err(AdjustError::InvalidParams(
            "buffer length does not match width*height*3".into(),
        ));
    }
    checkpoint()?;
    if settings == &PicturaRawSettings::default() {
        return Ok((width, height, rgb.to_vec()));
    }
    let depth = depth.filter(|map| {
        map.len() == n && settings.tools.locals.iter().any(|local| local.range == 3.0)
    });
    let transformed =
        depth.and_then(|map| tools::apply_geometry_u8(width, height, map, 1, &settings.tools));
    let depth = transformed
        .as_ref()
        .map(|(_, _, data)| data.as_slice())
        .or(depth);
    let (width, height, rgb): (usize, usize, Vec<u16>) = if settings.tools.has_geometry() {
        match tools::apply_geometry_u16(width, height, rgb, &settings.tools) {
            Some((nw, nh, data)) => (nw, nh, data),
            None => (width, height, rgb.to_vec()),
        }
    } else {
        (width, height, rgb.to_vec())
    };
    let n = width * height;
    let channel = |c: usize| -> Vec<f32> {
        rgb.iter()
            .skip(c)
            .step_by(3)
            .map(|&v| v as f32 / 65535.0)
            .collect()
    };
    let mut p = Planes {
        r: channel(0),
        g: channel(1),
        b: channel(2),
        w: width,
        h: height,
    };
    run_stages(&mut p, settings, depth)?;
    let to16 = |v: f32| (v * 65535.0).round().clamp(0.0, 65535.0) as u16;
    let mut out = Vec::with_capacity(n * 3);
    for i in 0..n {
        if i.is_multiple_of(16384) {
            checkpoint()?;
        }
        out.extend([to16(p.r[i]), to16(p.g[i]), to16(p.b[i])]);
    }
    Ok((width, height, out))
}

/// The transformed output size for `tools` without rendering pixels.
pub fn raw_geometry_size(
    width: usize,
    height: usize,
    tools: &pictura_core::RawTools,
) -> (usize, usize) {
    tools::geometry_size(width, height, tools)
}
const TEXTURE_RADIUS: usize = 3;

fn run_stages(
    p: &mut Planes,
    settings: &PicturaRawSettings,
    depth: Option<&[u8]>,
) -> Result<(), AdjustError> {
    checkpoint()?;
    let profile = &settings.calibration;
    let amount = profile.profile_amount.unwrap_or(100).clamp(0, 200) as f32 / 100.0;
    for (plane, gain) in [
        (&mut p.r, profile.profile_red),
        (&mut p.g, profile.profile_green),
        (&mut p.b, profile.profile_blue),
    ] {
        let gain = 1.0 + amount * (gain.unwrap_or(100).clamp(0, 200) - 100) as f32 / 100.0;
        if gain != 1.0 {
            for v in plane.iter_mut() {
                *v = (*v * gain).clamp(0.0, 1.0);
            }
        }
    }
    // Local process approximations vary the strength of the tone recovery.
    let mut basic = settings.basic.clone();
    let recovery = match settings.mode.process_version {
        Some(2003) => 0.65,
        Some(2010) => 0.85,
        Some(2017) => 1.08,
        Some(2018) => 1.18,
        _ => 1.0,
    };
    for v in [&mut basic.highlights, &mut basic.shadows]
        .into_iter()
        .flatten()
    {
        *v *= recovery;
    }
    checkpoint()?;
    basic::apply(p, &basic);
    checkpoint()?;
    let texture = settings.effects.texture.unwrap_or(0);
    if texture != 0 {
        let y: Vec<_> = (0..p.len())
            .map(|i| pictura_color::rec601::luma_f32(p.r[i], p.g[i], p.b[i]))
            .collect();
        let fine = box_blur(&y, p.w, p.h, 1);
        let coarse = box_blur(&y, p.w, p.h, TEXTURE_RADIUS);
        for i in 0..p.len() {
            let detail = (fine[i] - coarse[i]) * texture as f32 * 0.01;
            for plane in [&mut p.r, &mut p.g, &mut p.b] {
                plane[i] = (plane[i] + detail).clamp(0.0, 1.0);
            }
        }
    }
    checkpoint()?;
    tone_curve::apply(p, &settings.tone_curve);
    checkpoint()?;
    detail::apply(p, &settings.detail);
    checkpoint()?;
    hsl::apply(p, &settings.hsl, settings.mode.grayscale);
    checkpoint()?;
    split_toning::apply(p, &settings.split_toning);
    checkpoint()?;
    let mapped = lens::apply(p, &settings.lens, depth);
    checkpoint()?;
    effects::apply(p, &settings.effects);
    checkpoint()?;
    calibration::apply(p, &settings.calibration);
    checkpoint()?;
    tools::apply(p, &settings.tools, mapped.as_deref().or(depth));
    checkpoint()
}

/// Separable box blur with clamped edges, `O(pixels)`. `radius` is the half
/// window; the caller keeps it below `min(w, h)`.
pub(crate) fn box_blur(src: &[f32], w: usize, h: usize, radius: usize) -> Vec<f32> {
    let mut tmp = vec![0f32; src.len()];
    let mut out = vec![0f32; src.len()];
    let win = (2 * radius + 1) as f32;
    for y in 0..h {
        if cancelled() {
            return out;
        }
        let row = y * w;
        let mut sum = src[row] * radius as f32;
        for k in 0..=radius {
            sum += src[row + k.min(w - 1)];
        }
        tmp[row] = sum / win;
        for x in 1..w {
            sum += src[row + (x + radius).min(w - 1)] - src[row + (x - 1).saturating_sub(radius)];
            tmp[row + x] = sum / win;
        }
    }
    for x in 0..w {
        if cancelled() {
            return out;
        }
        let mut sum = tmp[x] * radius as f32;
        for k in 0..=radius {
            sum += tmp[k.min(h - 1) * w + x];
        }
        out[x] = sum / win;
        for y in 1..h {
            sum +=
                tmp[(y + radius).min(h - 1) * w + x] - tmp[(y - 1).saturating_sub(radius) * w + x];
            out[y * w + x] = sum / win;
        }
    }
    out
}
