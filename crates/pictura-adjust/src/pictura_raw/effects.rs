//! The Effects tab: film grain, Dehaze, and post-crop vignette.

use pictura_core::Effects;

use super::{detail::fractional_blur, Planes};

pub(super) fn grain_radius(e: &Effects) -> f32 {
    e.grain_size.unwrap_or(25).clamp(0, 100) as f32 / 25.0
}

pub(crate) fn apply(p: &mut Planes, e: &Effects) {
    let grain = e.grain_amount.unwrap_or(0);
    let dehaze = e.dehaze.unwrap_or(0);
    let vig = e.vignette_amount.unwrap_or(0);
    if grain == 0 && dehaze == 0 && vig == 0 {
        return;
    }
    if dehaze != 0 {
        apply_dehaze(p, dehaze);
    }
    if grain != 0 {
        apply_grain(p, e, grain);
    }
    if vig != 0 {
        apply_vignette(p, e, vig);
    }
}

/// Dehaze as a contrast stretch with a black-point lift. ponytail: the
/// reference's atmospheric model is closed.
fn apply_dehaze(p: &mut Planes, amount: i32) {
    let a = amount as f32 / 100.0;
    let scale = 1.0 + a * 0.4;
    let black = a * 0.05;
    for i in 0..p.len() {
        p.r[i] = ((p.r[i] - black) * scale).clamp(0.0, 1.0);
        p.g[i] = ((p.g[i] - black) * scale).clamp(0.0, 1.0);
        p.b[i] = ((p.b[i] - black) * scale).clamp(0.0, 1.0);
    }
}

/// A deterministic integer hash in `0..1`.
fn hash2(x: u32, y: u32, seed: u32) -> f32 {
    let mut h = x
        .wrapping_mul(0x1f1f_1f1f)
        .wrapping_add(y.wrapping_mul(0x27d4_eb2d))
        ^ seed;
    h ^= h >> 15;
    h = h.wrapping_mul(0x85eb_ca6b);
    h ^= h >> 13;
    h = h.wrapping_mul(0xc2b2_ae35);
    h ^= h >> 16;
    (h as f32) / (u32::MAX as f32)
}

/// Film grain from a fixed seed so the render is deterministic. ponytail: one
/// additive noise field; the reference's grain spectrum is closed.
fn apply_grain(p: &mut Planes, e: &Effects, amount: i32) {
    let n = p.len();
    let (w, h) = (p.w, p.h);
    let ([ox, oy], _) = super::tile::frame(w, h);
    let amp = amount as f32 / 100.0 * 0.15;
    let field: Vec<f32> = (0..n)
        .map(|i| {
            let x = (ox + i % w) as u32;
            let y = (oy + i / w) as u32;
            (hash2(x, y, 0x9e37_79b9) - 0.5) * 2.0
        })
        .collect();
    let radius = grain_radius(e);
    let field = fractional_blur(&field, w, h, radius);
    let rough = e.grain_frequency.unwrap_or(50) as f32 / 100.0;
    for (i, &f) in field.iter().enumerate() {
        let variation = hash2((ox + i % w) as u32, (oy + i / w) as u32, 0x321f_d4e3);
        let d = f * amp * (1.0 + radius) * (1.0 + rough * (variation - 0.5) * 2.0);
        p.r[i] = (p.r[i] + d).clamp(0.0, 1.0);
        p.g[i] = (p.g[i] + d).clamp(0.0, 1.0);
        p.b[i] = (p.b[i] + d).clamp(0.0, 1.0);
    }
}

/// Post-crop vignette. A positive amount lightens the corners, a negative
/// darkens. `vignette_style` selects Highlight Priority (0), Color Priority
/// (1), or Paint Overlay (2). The shape interpolates box, ellipse and circle.
fn apply_vignette(p: &mut Planes, e: &Effects, amount: i32) {
    let (w, h) = (p.w, p.h);
    let ([ox, oy], [width, height]) = super::tile::frame(w, h);
    let (cx, cy) = ((width as f32 - 1.0) / 2.0, (height as f32 - 1.0) / 2.0);
    let maxr = (cx * cx + cy * cy).sqrt().max(1.0);
    let mid = (e.vignette_midpoint.unwrap_or(50) as f32 / 100.0).clamp(0.0, 0.95);
    let feather = e.vignette_feather.unwrap_or(50) as f32 / 100.0;
    let k = amount as f32 / 100.0;
    let style = e.vignette_style.unwrap_or(0);
    let roundness = e.vignette_roundness.unwrap_or(0) as f32 / 100.0;
    let highlights = e.vignette_highlights.unwrap_or(0) as f32 / 100.0;
    for y in 0..h {
        for x in 0..w {
            let dx = (ox + x) as f32 - cx;
            let dy = (oy + y) as f32 - cy;
            let radial = dx.hypot(dy);
            let base = radial / maxr;
            let target = if roundness < 0.0 {
                (dx.abs() / cx.max(1.0)).max(dy.abs() / cy.max(1.0))
            } else {
                radial / cx.min(cy).max(1.0)
            };
            let rn = base + (target - base) * roundness.abs();
            let mut t = ((rn - mid) / (1.0 - mid)).clamp(0.0, 1.0);
            t = (t * (0.5 + feather)).min(1.0);
            let i = y * w + x;
            let luma = pictura_color::rec601::luma_f32(p.r[i], p.g[i], p.b[i]);
            let protection = if style != 2 && k < 0.0 {
                1.0 - highlights * luma
            } else {
                1.0
            };
            let amount = k * t * protection;
            for channel in [&mut p.r, &mut p.g, &mut p.b] {
                let c = channel[i];
                channel[i] = match style {
                    2 => c + amount * if amount < 0.0 { c } else { 1.0 - c },
                    1 => c + amount * luma,
                    _ => c * (1.0 + amount * (1.0 - 0.35 * luma * luma)),
                }
                .clamp(0.0, 1.0);
            }
        }
    }
}
