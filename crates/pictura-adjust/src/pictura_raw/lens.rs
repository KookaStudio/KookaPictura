//! The Lens Corrections tab: manual distortion, defringe, and vignette.

use pictura_core::Lens;

use crate::common::{hsl_to_rgb, rgb_to_hsl};

use super::Planes;

pub(super) fn corrections(l: &Lens) -> (i32, i32, bool) {
    let profile = |value: Option<i32>, amount: Option<i32>| {
        if l.profile_enabled == Some(1) {
            value.unwrap_or(0).clamp(-100, 100) * amount.unwrap_or(100).clamp(0, 200) / 100
        } else {
            0
        }
    };
    let distortion = l
        .distortion
        .unwrap_or(0)
        .saturating_add(profile(l.profile_distortion, l.distortion_strength));
    let vig_amount = l
        .vignette_amount
        .unwrap_or(0)
        .saturating_add(profile(l.profile_vignette, l.vignette_strength));
    let has_transform = l.perspective_vertical.unwrap_or(0) != 0
        || l.perspective_horizontal.unwrap_or(0) != 0
        || l.perspective_scale.unwrap_or(100) != 100
        || l.perspective_aspect.unwrap_or(0) != 0
        || l.rotate.unwrap_or(0.0).abs() > 1e-9
        || l.offset_x.unwrap_or(0.0).abs() > 1e-9
        || l.offset_y.unwrap_or(0.0).abs() > 1e-9;
    (distortion, vig_amount, has_transform)
}

pub(crate) fn apply(p: &mut Planes, l: &Lens, depth: Option<&[u8]>) -> Option<Vec<u8>> {
    let (distortion, vig_amount, has_transform) = corrections(l);
    let purple = l.defringe_purple_amount.unwrap_or(0);
    let green = l.defringe_green_amount.unwrap_or(0);
    let mut mapped = if has_transform {
        apply_transform(p, l, depth)
    } else {
        None
    };
    if l.remove_ca == Some(1) {
        // Suppress narrow chromatic residuals around high-contrast green edges.
        let green = super::box_blur(&p.g, p.w, p.h, 1);
        for channel in [&mut p.r, &mut p.b] {
            let smooth = super::box_blur(channel, p.w, p.h, 1);
            for i in 0..channel.len() {
                let edge = ((p.g[i] - green[i]).abs() * 6.0).min(1.0);
                channel[i] = (channel[i]
                    + (smooth[i] - green[i] + p.g[i] - channel[i]) * edge * 0.65)
                    .clamp(0.0, 1.0);
            }
        }
    }
    if distortion == 0 && purple == 0 && green == 0 && vig_amount == 0 {
        return mapped;
    }
    if distortion != 0 {
        mapped = apply_distortion(p, distortion, mapped.as_deref().or(depth));
    }
    if purple != 0 || green != 0 {
        apply_defringe(p, l, purple, green);
    }
    if vig_amount != 0 {
        apply_vignette(p, l, vig_amount);
    }
    mapped
}

/// Radial barrel/pincushion remap by nearest sampling. ponytail: nearest
/// neighbour and a single quadratic term; no interpolation or profile model.
fn apply_distortion(p: &mut Planes, amount: i32, depth: Option<&[u8]>) -> Option<Vec<u8>> {
    let mut mapped = depth.map(<[u8]>::to_vec);
    let (w, h) = (p.w, p.h);
    let (cx, cy) = ((w as f32 - 1.0) / 2.0, (h as f32 - 1.0) / 2.0);
    let maxr2 = (cx * cx + cy * cy).max(1.0);
    let k = amount as f32 / 100.0 * 0.25;
    let (sr, sg, sb) = (p.r.clone(), p.g.clone(), p.b.clone());
    for y in 0..h {
        for x in 0..w {
            let dx = x as f32 - cx;
            let dy = y as f32 - cy;
            let f = 1.0 + k * (dx * dx + dy * dy) / maxr2;
            let sx = (cx + dx * f).round().clamp(0.0, w as f32 - 1.0) as usize;
            let sy = (cy + dy * f).round().clamp(0.0, h as f32 - 1.0) as usize;
            let (si, i) = (sy * w + sx, y * w + x);
            p.r[i] = sr[si];
            p.g[i] = sg[si];
            p.b[i] = sb[si];
            if let (Some(src), Some(dst)) = (depth, &mut mapped) {
                dst[i] = src[si];
            }
        }
    }
    mapped
}

/// Desaturate pixels whose hue falls in a fringe window. Each fringe targets a
/// band around its nominal hue: the stored `lo`/`hi` are the reference's 0..100
/// slider positions, mapped onto `center +/- 60` degrees. ponytail: the band
/// width and the reference's highlight-edge gating are closed.
fn apply_defringe(p: &mut Planes, l: &Lens, purple: i32, green: i32) {
    const PURPLE_CENTER: f64 = 300.0;
    const GREEN_CENTER: f64 = 120.0;
    const HALF_SPAN: f64 = 60.0;
    let window = |lo: i32, hi: i32, center: f64| {
        let a = center + (lo as f64 / 100.0 - 0.5) * 2.0 * HALF_SPAN;
        let b = center + (hi as f64 / 100.0 - 0.5) * 2.0 * HALF_SPAN;
        (a.min(b), a.max(b))
    };
    let windows = [
        (
            purple,
            window(
                l.defringe_purple_hue_lo.unwrap_or(30),
                l.defringe_purple_hue_hi.unwrap_or(70),
                PURPLE_CENTER,
            ),
        ),
        (
            green,
            window(
                l.defringe_green_hue_lo.unwrap_or(40),
                l.defringe_green_hue_hi.unwrap_or(60),
                GREEN_CENTER,
            ),
        ),
    ];
    for i in 0..p.len() {
        let (hue, s, li) = rgb_to_hsl(p.r[i] as f64, p.g[i] as f64, p.b[i] as f64);
        let mut k = 0.0f64;
        for (amount, (lo, hi)) in windows {
            if amount == 0 {
                continue;
            }
            let inside = if lo <= hi {
                hue >= lo && hue <= hi
            } else {
                hue >= lo || hue <= hi
            };
            if inside {
                k = k.max(amount as f64 / 100.0);
            }
        }
        if k > 0.0 {
            let (nr, ng, nb) = hsl_to_rgb(hue, (s * (1.0 - k)).clamp(0.0, 1.0), li);
            p.r[i] = nr as f32;
            p.g[i] = ng as f32;
            p.b[i] = nb as f32;
        }
    }
}

/// Radial gain: a positive amount lightens the corners, a negative darkens.
fn apply_vignette(p: &mut Planes, l: &Lens, amount: i32) {
    let (w, h) = (p.w, p.h);
    let ([ox, oy], [width, height]) = super::tile::frame(w, h);
    let (cx, cy) = ((width as f32 - 1.0) / 2.0, (height as f32 - 1.0) / 2.0);
    let maxr = (cx * cx + cy * cy).sqrt().max(1.0);
    let mid = (l.vignette_midpoint.unwrap_or(50) as f32 / 100.0).clamp(0.0, 0.95);
    let k = amount as f32 / 100.0;
    for y in 0..h {
        for x in 0..w {
            let dx = (ox + x) as f32 - cx;
            let dy = (oy + y) as f32 - cy;
            let rn = (dx * dx + dy * dy).sqrt() / maxr;
            let t = ((rn - mid) / (1.0 - mid)).clamp(0.0, 1.0);
            let gain = 1.0 + k * t;
            let i = y * w + x;
            p.r[i] = (p.r[i] * gain).clamp(0.0, 1.0);
            p.g[i] = (p.g[i] * gain).clamp(0.0, 1.0);
            p.b[i] = (p.b[i] * gain).clamp(0.0, 1.0);
        }
    }
}
/// The Transform tab: approximate inverse keystone/rotation/scale mapping with
/// bilinear sampling, before distortion and vignette. Upright estimates are
/// stored in the same geometry fields as manual corrections.
fn apply_transform(p: &mut Planes, l: &Lens, depth: Option<&[u8]>) -> Option<Vec<u8>> {
    let mut mapped = depth.map(<[u8]>::to_vec);
    let (w, h) = (p.w, p.h);
    if w == 0 || h == 0 {
        return None;
    }
    let pv = l.perspective_vertical.unwrap_or(0) as f64 / 100.0 * 0.35;
    let ph = l.perspective_horizontal.unwrap_or(0) as f64 / 100.0 * 0.35;
    let rotate = l.rotate.unwrap_or(0.0).to_radians();
    let (sin, cos) = (rotate.sin(), rotate.cos());
    let scale = (l.perspective_scale.unwrap_or(100) as f64 / 100.0).clamp(0.2, 4.0);
    let aspect = 1.0 + l.perspective_aspect.unwrap_or(0) as f64 / 100.0 * 0.5;
    let aspect = aspect.clamp(0.2, 4.0);
    let off_x = l.offset_x.unwrap_or(0.0) / 100.0 * 0.25;
    let off_y = l.offset_y.unwrap_or(0.0) / 100.0 * 0.25;
    let (cx, cy) = ((w as f64 - 1.0) / 2.0, (h as f64 - 1.0) / 2.0);
    let (sr, sg, sb) = (p.r.clone(), p.g.clone(), p.b.clone());
    for y in 0..h {
        for x in 0..w {
            let u = (x as f64 - cx) / cx.max(1.0);
            let v = (y as f64 - cy) / cy.max(1.0);
            let den = 1.0 + pv * v + ph * u;
            if den.abs() < 0.05 {
                let i = y * w + x;
                p.r[i] = sr[i];
                p.g[i] = sg[i];
                p.b[i] = sb[i];
                continue;
            }
            let u1 = u / den;
            let v1 = v / den;
            let ur = cos * u1 + sin * v1;
            let vr = -sin * u1 + cos * v1;
            let sx = cx + (ur / (scale * aspect) + off_x) * cx;
            let sy = cy + (vr / scale + off_y) * cy;
            let x0 = sx.floor() as i64;
            let y0 = sy.floor() as i64;
            let fx = (sx - x0 as f64) as f32;
            let fy = (sy - y0 as f64) as f32;
            let sample = |ix: i64, iy: i64, plane: &[f32]| -> f32 {
                let ix = ix.clamp(0, w as i64 - 1) as usize;
                let iy = iy.clamp(0, h as i64 - 1) as usize;
                plane[iy * w + ix]
            };
            let bil = |plane: &[f32]| -> f32 {
                let top = sample(x0, y0, plane) * (1.0 - fx) + sample(x0 + 1, y0, plane) * fx;
                let bottom =
                    sample(x0, y0 + 1, plane) * (1.0 - fx) + sample(x0 + 1, y0 + 1, plane) * fx;
                (top * (1.0 - fy) + bottom * fy).clamp(0.0, 1.0)
            };
            let (nr, ng, nb) = (bil(&sr), bil(&sg), bil(&sb));
            let i = y * w + x;
            p.r[i] = nr;
            p.g[i] = ng;
            p.b[i] = nb;
            if let (Some(src), Some(dst)) = (depth, &mut mapped) {
                // Keep depth boundaries sharp instead of inventing an intermediate distance.
                let ix = sx.round().clamp(0.0, (w - 1) as f64) as usize;
                let iy = sy.round().clamp(0.0, (h - 1) as f64) as usize;
                dst[i] = src[iy * w + ix];
            }
        }
    }
    mapped
}
