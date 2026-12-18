//! Local pixel tools and geometry for Pictura Raw: spot removal, red eye,
//! brush/graduated/radial adjustments, and rotate/crop/straighten resampling.
//!
//! These are behavioural approximations of Camera Raw's local tools, using the
//! same working f32 planes as the global stages. Geometry runs on interleaved
//! RGB16/RGBA8 buffers for previews and the raw develop.

use pictura_core::{LightParams, RawCrop, RawLocalAdjustment, RawLocalKind, RawSpotMode, RawTools};

use crate::common::{hsl_to_rgb, rgb_to_hsl};
use crate::light::LightKernel;

use super::Planes;

pub(crate) fn apply(p: &mut Planes, tools: &RawTools) {
    if tools.spots.is_empty() && tools.red_eyes.is_empty() && tools.locals.is_empty() {
        return;
    }
    for spot in &tools.spots {
        apply_spot(p, spot.x, spot.y, spot.radius, spot.mode);
    }
    for eye in &tools.red_eyes {
        apply_red_eye(
            p, eye.x, eye.y, eye.width, eye.height, eye.pupil, eye.darken,
        );
    }
    for local in &tools.locals {
        apply_local(p, local);
    }
}

fn smoothstep(edge0: f32, edge1: f32, x: f32) -> f32 {
    if (edge1 - edge0).abs() < 1e-9 {
        return if x < edge0 { 0.0 } else { 1.0 };
    }
    let t = ((x - edge0) / (edge1 - edge0)).clamp(0.0, 1.0);
    t * t * (3.0 - 2.0 * t)
}

fn apply_spot(p: &mut Planes, nx: f64, ny: f64, radius: f64, mode: RawSpotMode) {
    let (w, h) = (p.w, p.h);
    if w == 0 || h == 0 {
        return;
    }
    let cx = nx.clamp(0.0, 1.0) * (w - 1) as f64;
    let cy = ny.clamp(0.0, 1.0) * (h - 1) as f64;
    let r = (radius.clamp(0.001, 0.5) * w.min(h) as f64).max(1.0);
    // Choose a nearby source patch, preferring horizontally inside the image.
    let off = 2.2 * r;
    let (dx, dy) = if cx + off + r <= (w - 1) as f64 {
        (off, 0.0)
    } else if cx - off - r >= 0.0 {
        (-off, 0.0)
    } else if cy + off + r <= (h - 1) as f64 {
        (0.0, off)
    } else {
        (0.0, -off)
    };
    let (sr, sg, sb) = (p.r.clone(), p.g.clone(), p.b.clone());
    let x0 = (cx - r).floor().max(0.0) as usize;
    let x1 = (cx + r).ceil().min((w - 1) as f64) as usize;
    let y0 = (cy - r).floor().max(0.0) as usize;
    let y1 = (cy + r).ceil().min((h - 1) as f64) as usize;
    for y in y0..=y1 {
        for x in x0..=x1 {
            let d = ((x as f64 - cx).powi(2) + (y as f64 - cy).powi(2)).sqrt() / r;
            if d >= 1.0 {
                continue;
            }
            let weight = smoothstep(0.0, 0.35, (1.0 - d) as f32);
            let sx = (x as f64 + dx).round().clamp(0.0, (w - 1) as f64) as usize;
            let sy = (y as f64 + dy).round().clamp(0.0, (h - 1) as f64) as usize;
            let si = sy * w + sx;
            let i = y * w + x;
            let heal = if mode == RawSpotMode::Heal {
                0.92f32
            } else {
                1.0f32
            };
            let k = weight * heal;
            p.r[i] = p.r[i] * (1.0 - k) + sr[si] * k;
            p.g[i] = p.g[i] * (1.0 - k) + sg[si] * k;
            p.b[i] = p.b[i] * (1.0 - k) + sb[si] * k;
        }
    }
}

fn apply_red_eye(p: &mut Planes, nx: f64, ny: f64, nw: f64, nh: f64, pupil: f64, darken: f64) {
    let (w, h) = (p.w, p.h);
    if w == 0 || h == 0 {
        return;
    }
    let x0 = ((nx.clamp(0.0, 1.0)) * w as f64).floor().max(0.0) as usize;
    let y0 = ((ny.clamp(0.0, 1.0)) * h as f64).floor().max(0.0) as usize;
    let x1 = (((nx + nw).clamp(0.0, 1.0)) * w as f64)
        .ceil()
        .min(w as f64) as usize;
    let y1 = (((ny + nh).clamp(0.0, 1.0)) * h as f64)
        .ceil()
        .min(h as f64) as usize;
    if x1 <= x0 || y1 <= y0 {
        return;
    }
    let ratio = (1.8 - pupil.clamp(0.0, 100.0) / 100.0 * 0.75) as f32;
    let keep = (1.0 - darken.clamp(0.0, 100.0) / 100.0 * 0.6) as f32;
    for y in y0..y1 {
        for x in x0..x1 {
            let i = y * w + x;
            let (r, g, b) = (p.r[i], p.g[i], p.b[i]);
            if r < g.max(b).max(1.0 / 255.0) * ratio {
                continue;
            }
            let mid = (g + b) * 0.5;
            p.r[i] = (mid * keep).clamp(0.0, 1.0);
            p.g[i] = (g * keep).clamp(0.0, 1.0);
            p.b[i] = (b * keep).clamp(0.0, 1.0);
        }
    }
}

fn apply_local(p: &mut Planes, local: &RawLocalAdjustment) {
    if local.points.is_empty() {
        return;
    }
    let (w, h) = (p.w, p.h);
    if w == 0 || h == 0 {
        return;
    }
    let e = &local.effects;
    let active = e.exposure.abs() > 1e-9
        || e.contrast.abs() > 1e-9
        || e.highlights.abs() > 1e-9
        || e.shadows.abs() > 1e-9
        || e.saturation.abs() > 1e-9
        || e.temperature.abs() > 1e-9
        || e.tint.abs() > 1e-9
        || e.clarity.abs() > 1e-9;
    if !active {
        return;
    }
    let kernel = LightKernel::new(&LightParams {
        exposure: e.exposure,
        contrast: e.contrast,
        highlights: e.highlights,
        shadows: e.shadows,
        whites: 0.0,
        blacks: 0.0,
    });
    let scale = w.min(h) as f64;
    let points: Vec<[f64; 2]> = local
        .points
        .iter()
        .map(|p| {
            [
                p[0].clamp(0.0, 1.0) * (w - 1) as f64,
                p[1].clamp(0.0, 1.0) * (h - 1) as f64,
            ]
        })
        .collect();
    let radius_px = (local.radius.clamp(0.001, 0.5) * scale).max(1.0);
    let feather = local.feather.clamp(0.0, 1.0);
    let source_r = p.r.clone();
    let source_g = p.g.clone();
    let source_b = p.b.clone();
    let (center, grad_vec, _radial) = match local.kind {
        RawLocalKind::Graduated if points.len() >= 2 => {
            let (a, b) = (points[0], points[1]);
            ([a[0], a[1]], [b[0] - a[0], b[1] - a[1]], false)
        }
        RawLocalKind::Radial => {
            let c = points[0];
            let edge = points.get(1).copied().unwrap_or(c);
            let rx = (edge[0] - c[0]).abs().max(radius_px);
            let ry = (edge[1] - c[1]).abs().max(radius_px);
            (c, [rx, ry], true)
        }
        _ => (points[0], [radius_px, radius_px], false),
    };
    for y in 0..h {
        for x in 0..w {
            let weight = match local.kind {
                RawLocalKind::Brush => {
                    let (px, py) = (x as f64, y as f64);
                    let mut best = f64::INFINITY;
                    if points.len() == 1 {
                        best = ((px - points[0][0]).powi(2) + (py - points[0][1]).powi(2)).sqrt();
                    } else {
                        for seg in points.windows(2) {
                            let (ax, ay) = (seg[0][0], seg[0][1]);
                            let (bx, by) = (seg[1][0], seg[1][1]);
                            let (vx, vy) = (bx - ax, by - ay);
                            let len2 = (vx * vx + vy * vy).max(1e-9);
                            let t = (((px - ax) * vx + (py - ay) * vy) / len2).clamp(0.0, 1.0);
                            let d = ((px - (ax + t * vx)).powi(2) + (py - (ay + t * vy)).powi(2))
                                .sqrt();
                            best = best.min(d);
                        }
                    }
                    let inner = radius_px * (1.0 - feather * 0.85).max(0.05);
                    if best >= radius_px {
                        0.0
                    } else if best <= inner {
                        1.0
                    } else {
                        smoothstep(
                            0.0,
                            1.0,
                            (1.0 - (best - inner) / (radius_px - inner)) as f32,
                        )
                    }
                }
                RawLocalKind::Graduated => {
                    let len2 = (grad_vec[0] * grad_vec[0] + grad_vec[1] * grad_vec[1]).max(1e-9);
                    let t = (((x as f64 - center[0]) * grad_vec[0]
                        + (y as f64 - center[1]) * grad_vec[1])
                        / len2)
                        .clamp(0.0, 1.0);
                    if feather <= 0.01 {
                        t as f32
                    } else {
                        smoothstep(0.0, 1.0, t as f32)
                    }
                }
                RawLocalKind::Radial => {
                    let rx = grad_vec[0].max(1.0);
                    let ry = grad_vec[1].max(1.0);
                    let d = (((x as f64 - center[0]) / rx).powi(2)
                        + ((y as f64 - center[1]) / ry).powi(2))
                    .sqrt();
                    let inner = (1.0 - feather * 0.9).max(0.05);
                    if d <= inner {
                        1.0
                    } else if d >= 1.0 {
                        0.0
                    } else {
                        smoothstep(0.0, 1.0, ((1.0 - d) / (1.0 - inner)) as f32)
                    }
                }
            };
            if weight <= 0.0 {
                continue;
            }
            let i = y * w + x;
            let mut rgb = [p.r[i], p.g[i], p.b[i]];
            if e.temperature != 0.0 || e.tint != 0.0 {
                let t = (e.temperature / 100.0) as f32;
                let ti = (e.tint / 100.0) as f32;
                rgb[0] = (rgb[0] * (1.0 + 0.20 * t)).clamp(0.0, 1.0);
                rgb[1] = (rgb[1] * (1.0 - 0.10 * ti)).clamp(0.0, 1.0);
                rgb[2] = (rgb[2] * (1.0 - 0.20 * t)).clamp(0.0, 1.0);
            }
            if !kernel.is_identity() {
                rgb = kernel.pixel(rgb);
            }
            if e.clarity != 0.0 {
                let mut sum = [0.0f32; 3];
                let mut count = 0.0f32;
                for dy in -1i32..=1 {
                    let yy = (y as i32 + dy).clamp(0, h as i32 - 1) as usize;
                    for dx in -1i32..=1 {
                        let xx = (x as i32 + dx).clamp(0, w as i32 - 1) as usize;
                        let si = yy * w + xx;
                        sum[0] += source_r[si];
                        sum[1] += source_g[si];
                        sum[2] += source_b[si];
                        count += 1.0;
                    }
                }
                let k = e.clarity as f32 / 100.0 * 0.7;
                for c in 0..3 {
                    let avg = sum[c] / count;
                    rgb[c] = (rgb[c] + (rgb[c] - avg) * k).clamp(0.0, 1.0);
                }
            }
            if e.saturation != 0.0 {
                let (hue, sat, lum) = rgb_to_hsl(rgb[0] as f64, rgb[1] as f64, rgb[2] as f64);
                let (nr, ng, nb) = hsl_to_rgb(
                    hue,
                    (sat * (1.0 + e.saturation / 100.0)).clamp(0.0, 1.0),
                    lum,
                );
                rgb = [nr as f32, ng as f32, nb as f32];
            }
            p.r[i] = p.r[i] * (1.0 - weight) + rgb[0] * weight;
            p.g[i] = p.g[i] * (1.0 - weight) + rgb[1] * weight;
            p.b[i] = p.b[i] * (1.0 - weight) + rgb[2] * weight;
        }
    }
}

trait GeoSample: Copy {
    fn to_f32(self) -> f32;
    fn from_f32(value: f32) -> Self;
}

impl GeoSample for u16 {
    fn to_f32(self) -> f32 {
        f32::from(self)
    }
    fn from_f32(value: f32) -> Self {
        value.round().clamp(0.0, 65535.0) as u16
    }
}

impl GeoSample for u8 {
    fn to_f32(self) -> f32 {
        f32::from(self)
    }
    fn from_f32(value: f32) -> Self {
        value.round().clamp(0.0, 255.0) as u8
    }
}

fn rotate90<T: GeoSample>(
    src: &[T],
    w: usize,
    h: usize,
    channels: usize,
    turns: i32,
) -> (usize, usize, Vec<T>) {
    let turns = turns.rem_euclid(4);
    if turns == 0 {
        return (w, h, src.to_vec());
    }
    let (ow, oh) = if turns % 2 == 0 { (w, h) } else { (h, w) };
    let mut out = vec![src[0]; ow * oh * channels];
    for y in 0..oh {
        for x in 0..ow {
            let (sx, sy) = match turns {
                1 => (y, h - 1 - x),
                2 => (w - 1 - x, h - 1 - y),
                _ => (w - 1 - y, x),
            };
            let di = (y * ow + x) * channels;
            let si = (sy * w + sx) * channels;
            out[di..di + channels].copy_from_slice(&src[si..si + channels]);
        }
    }
    (ow, oh, out)
}

fn straighten<T: GeoSample>(
    src: &[T],
    w: usize,
    h: usize,
    channels: usize,
    angle_deg: f64,
) -> (usize, usize, Vec<T>) {
    if !(angle_deg.abs() > 1e-6 && angle_deg.abs() < 89.0) || w == 0 || h == 0 {
        return (w, h, src.to_vec());
    }
    let rad = angle_deg.to_radians();
    let (sin, cos) = (rad.sin().abs(), rad.cos().abs());
    let wf = w as f64;
    let hf = h as f64;
    let scale = (wf / (wf * cos + hf * sin)).min(hf / (wf * sin + hf * cos));
    let ow = ((wf * scale).round() as usize).max(1);
    let oh = ((hf * scale).round() as usize).max(1);
    let rad = angle_deg.to_radians();
    let (sin, cos) = (rad.sin(), rad.cos());
    let (cx, cy) = ((w as f64 - 1.0) / 2.0, (h as f64 - 1.0) / 2.0);
    let (ocx, ocy) = ((ow as f64 - 1.0) / 2.0, (oh as f64 - 1.0) / 2.0);
    let mut out = vec![src[0]; ow * oh * channels];
    for y in 0..oh {
        for x in 0..ow {
            let dx = x as f64 - ocx;
            let dy = y as f64 - ocy;
            let sx = cx + cos * dx + sin * dy;
            let sy = cy - sin * dx + cos * dy;
            let x0 = sx.floor() as i64;
            let y0 = sy.floor() as i64;
            let fx = (sx - x0 as f64) as f32;
            let fy = (sy - y0 as f64) as f32;
            let sample = |ix: i64, iy: i64, c: usize| -> f32 {
                let ix = ix.clamp(0, w as i64 - 1) as usize;
                let iy = iy.clamp(0, h as i64 - 1) as usize;
                src[(iy * w + ix) * channels + c].to_f32()
            };
            let di = (y * ow + x) * channels;
            for c in 0..channels {
                let top = sample(x0, y0, c) * (1.0 - fx) + sample(x0 + 1, y0, c) * fx;
                let bottom = sample(x0, y0 + 1, c) * (1.0 - fx) + sample(x0 + 1, y0 + 1, c) * fx;
                out[di + c] = T::from_f32(top * (1.0 - fy) + bottom * fy);
            }
        }
    }
    (ow, oh, out)
}

fn crop_norm<T: GeoSample>(
    src: &[T],
    w: usize,
    h: usize,
    channels: usize,
    crop: &RawCrop,
) -> (usize, usize, Vec<T>) {
    let x0 = (crop.x.clamp(0.0, 1.0) * w as f64)
        .round()
        .clamp(0.0, (w - 1) as f64) as usize;
    let y0 = (crop.y.clamp(0.0, 1.0) * h as f64)
        .round()
        .clamp(0.0, (h - 1) as f64) as usize;
    let cw = (crop.width.clamp(0.01, 1.0) * w as f64)
        .round()
        .clamp(1.0, (w - x0) as f64) as usize;
    let ch = (crop.height.clamp(0.01, 1.0) * h as f64)
        .round()
        .clamp(1.0, (h - y0) as f64) as usize;
    if (x0, y0, cw, ch) == (0, 0, w, h) {
        return (w, h, src.to_vec());
    }
    let mut out = Vec::with_capacity(cw * ch * channels);
    for y in y0..y0 + ch {
        let start = (y * w + x0) * channels;
        out.extend_from_slice(&src[start..start + cw * channels]);
    }
    (cw, ch, out)
}

fn apply_geometry<T: GeoSample>(
    data: &[T],
    w: usize,
    h: usize,
    channels: usize,
    tools: &RawTools,
) -> Option<(usize, usize, Vec<T>)> {
    if !tools.has_geometry() || data.is_empty() || w == 0 || h == 0 {
        return None;
    }
    let (mut w2, mut h2, mut buf) = rotate90(data, w, h, channels, tools.rotation.unwrap_or(0));
    if let Some(crop) = &tools.crop {
        if crop.angle_deg.abs() > 1e-6 {
            let (nw, nh, straightened) = straighten(&buf, w2, h2, channels, crop.angle_deg);
            w2 = nw;
            h2 = nh;
            buf = straightened;
        }
        let (nw, nh, cropped) = crop_norm(&buf, w2, h2, channels, crop);
        w2 = nw;
        h2 = nh;
        buf = cropped;
    }
    Some((w2, h2, buf))
}

pub(crate) fn apply_geometry_u16(
    width: usize,
    height: usize,
    rgb: &[u16],
    tools: &RawTools,
) -> Option<(usize, usize, Vec<u16>)> {
    apply_geometry(rgb, width, height, 3, tools)
}

pub(crate) fn apply_geometry_u8(
    width: usize,
    height: usize,
    data: &[u8],
    channels: usize,
    tools: &RawTools,
) -> Option<(usize, usize, Vec<u8>)> {
    apply_geometry(data, width, height, channels, tools)
}

/// The developed dimensions after rotation/crop/straighten, without
/// allocating pixel data. Used by UI/layout checks and tests.
pub fn geometry_size(width: usize, height: usize, tools: &RawTools) -> (usize, usize) {
    if width == 0 || height == 0 {
        return (width, height);
    }
    let turns = tools.rotation.unwrap_or(0).rem_euclid(4);
    let (mut w, mut h) = if turns % 2 == 0 {
        (width, height)
    } else {
        (height, width)
    };
    if let Some(crop) = &tools.crop {
        if crop.angle_deg.abs() > 1e-6 && crop.angle_deg.abs() < 89.0 {
            let rad = crop.angle_deg.to_radians();
            let (sin, cos) = (rad.sin().abs(), rad.cos().abs());
            let scale = (w as f64 / (w as f64 * cos + h as f64 * sin))
                .min(h as f64 / (w as f64 * sin + h as f64 * cos));
            w = ((w as f64 * scale).round() as usize).max(1);
            h = ((h as f64 * scale).round() as usize).max(1);
        }
        let x0 = (crop.x.clamp(0.0, 1.0) * w as f64)
            .round()
            .clamp(0.0, (w - 1) as f64) as usize;
        let y0 = (crop.y.clamp(0.0, 1.0) * h as f64)
            .round()
            .clamp(0.0, (h - 1) as f64) as usize;
        w = (crop.width.clamp(0.01, 1.0) * w as f64)
            .round()
            .clamp(1.0, (w - x0) as f64) as usize;
        h = (crop.height.clamp(0.01, 1.0) * h as f64)
            .round()
            .clamp(1.0, (h - y0) as f64) as usize;
    }
    (w, h)
}
