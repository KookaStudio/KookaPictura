//! The Detail tab: sharpening (a variation of Unsharp Mask) and luminance /
//! chroma noise reduction.

use pictura_core::Detail;

use super::{box_blur, Planes};

use pictura_color::rec601::luma_f32 as luma;

pub(super) fn sharpen_radius(d: &Detail) -> f32 {
    d.sharpen_radius.unwrap_or(1.0).clamp(0.0, 16.0) as f32
}

pub(super) fn color_radius(d: &Detail) -> f32 {
    1.0 + d.noise_color_smoothness.unwrap_or(50).clamp(0, 100) as f32 * 0.03
}

pub(crate) fn apply(p: &mut Planes, d: &Detail) {
    let amount = d.sharpen_amount.unwrap_or(0);
    let luminance = d.noise_luminance.unwrap_or(0);
    let color = d.noise_color.unwrap_or(0);
    if amount == 0 && luminance == 0 && color == 0 {
        return;
    }
    let n = p.len();
    let (w, h) = (p.w, p.h);

    if luminance > 0 {
        let detail = d.noise_luminance_detail.unwrap_or(50) as f32 * 0.01;
        let contrast = d.noise_luminance_contrast.unwrap_or(0) as f32 * 0.01;
        let yplane: Vec<f32> = (0..n).map(|i| luma(p.r[i], p.g[i], p.b[i])).collect();
        let blurred = box_blur(&yplane, w, h, 1);
        let k = luminance as f32 / 100.0;
        for i in 0..n {
            if i.is_multiple_of(16384) && super::cancelled() {
                return;
            }
            let residual = blurred[i] - yplane[i];
            let edge = (residual.abs() * 5.0).min(1.0);
            let delta = residual * k * (1.0 - detail * edge - contrast * edge * edge);
            p.r[i] = (p.r[i] + delta).clamp(0.0, 1.0);
            p.g[i] = (p.g[i] + delta).clamp(0.0, 1.0);
            p.b[i] = (p.b[i] + delta).clamp(0.0, 1.0);
        }
    }

    if amount > 0 {
        // ponytail: blur-difference USM with a gradient edge mask; the reference
        // weights detail by frequency and masks on edge strength (closed).
        let yplane: Vec<f32> = (0..n).map(|i| luma(p.r[i], p.g[i], p.b[i])).collect();
        let blurred = fractional_blur(&yplane, w, h, sharpen_radius(d));
        let gain = amount as f32 / 100.0 * (0.5 + d.sharpen_detail.unwrap_or(25) as f32 / 200.0);
        let masking = d.sharpen_masking.unwrap_or(0) as f32 / 100.0;
        for i in 0..n {
            if i.is_multiple_of(16384) && super::cancelled() {
                return;
            }
            let detail = yplane[i] - blurred[i];
            let edge = (detail.abs() * 6.0).min(1.0);
            let mask = 1.0 - masking * (1.0 - edge);
            let adj = detail * gain * mask;
            p.r[i] = (p.r[i] + adj).clamp(0.0, 1.0);
            p.g[i] = (p.g[i] + adj).clamp(0.0, 1.0);
            p.b[i] = (p.b[i] + adj).clamp(0.0, 1.0);
        }
    }

    if color > 0 {
        let k = color as f32 * 0.01;
        let detail = d.noise_color_detail.unwrap_or(50) as f32 * 0.01;
        let radius = color_radius(d);
        let y: Vec<_> = (0..n).map(|i| luma(p.r[i], p.g[i], p.b[i])).collect();
        for channel in [&mut p.r, &mut p.g, &mut p.b] {
            let chroma: Vec<_> = channel.iter().zip(&y).map(|(a, b)| a - b).collect();
            let blurred = fractional_blur(&chroma, w, h, radius);
            for i in 0..n {
                if i.is_multiple_of(16384) && super::cancelled() {
                    return;
                }
                let residual = blurred[i] - chroma[i];
                let weight = k * (1.0 - detail * (residual.abs() * 4.0).min(1.0));
                channel[i] = (channel[i] + residual * weight).clamp(0.0, 1.0);
            }
        }
    }
}

pub(super) fn fractional_blur(input: &[f32], w: usize, h: usize, radius: f32) -> Vec<f32> {
    let mut low = box_blur(input, w, h, radius as usize);
    let mix = radius.fract();
    if mix > 0.0 {
        let high = box_blur(input, w, h, radius as usize + 1);
        for (v, b) in low.iter_mut().zip(high) {
            *v += (b - *v) * mix;
        }
    }
    low
}
