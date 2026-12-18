//! The Light adjustment (#1517): Exposure, Contrast and the Highlights /
//! Shadows / Whites / Blacks bands of the Camera Raw Basic panel.
//!
//! One kernel serves both Light and Pictura Raw's Basic stage, so the two
//! cannot drift. It keeps Pictura Raw's `f32` working values and per-stage
//! rounding: Pictura Raw renders must stay byte-identical. Adobe's curves are
//! closed, so every stage is an approximation.

use pictura_core::{LightParams, PixelBuffer, Samples};

use crate::common::{hermite_eval, linear_to_srgb, map_rgb, srgb_to_linear};
use crate::types::AdjustError;

/// The per-pixel Light transform, with its no-op stages skipped.
pub(crate) struct LightKernel {
    gain: Option<f64>,
    contrast: Option<f64>,
    bands: Option<[f32; 4]>,
}

impl LightKernel {
    pub(crate) fn new(p: &LightParams) -> Self {
        let (hi, sh, wh, bl) = (p.highlights, p.shadows, p.whites, p.blacks);
        Self {
            gain: (p.exposure != 0.0).then(|| 2f64.powf(p.exposure)),
            contrast: (p.contrast != 0.0).then_some(p.contrast / 100.0),
            bands: (hi != 0.0 || sh != 0.0 || wh != 0.0 || bl != 0.0)
                .then(|| [hi, sh, wh, bl].map(|v| (v / 100.0) as f32)),
        }
    }

    pub(crate) fn is_identity(&self) -> bool {
        self.gain.is_none() && self.contrast.is_none() && self.bands.is_none()
    }

    pub(crate) fn pixel(&self, mut rgb: [f32; 3]) -> [f32; 3] {
        if let Some(gain) = self.gain {
            // Linear-light gain in EV stops, like the shipped Exposure kernel.
            for x in &mut rgb {
                *x = linear_to_srgb(srgb_to_linear(*x as f64) * gain).clamp(0.0, 1.0) as f32;
            }
        }
        if let Some(c) = self.contrast {
            // ponytail: a monotone S-curve about mid-grey; the reference's
            // contrast curve is closed.
            let (xs, ys, ms) = ([0.0, 0.5, 1.0], [0.0, 0.5, 1.0], [1.0, 1.0 + c, 1.0]);
            for x in &mut rgb {
                *x = hermite_eval(&xs, &ys, &ms, *x as f64).clamp(0.0, 1.0) as f32;
            }
        }
        if let Some([hi, sh, wh, bl]) = self.bands {
            // ponytail: weighted tone-band gains, not PV2012's closed curves.
            // Shadow and highlight weights vanish at the endpoints so a
            // positive Shadows slider does not lift pure black into a wash.
            let y = ((rgb[0] + rgb[1] + rgb[2]) / 3.0).clamp(0.0, 1.0);
            let shadows_w = if y < 0.5 {
                8.0 * y * (1.0 - 2.0 * y)
            } else {
                0.0
            };
            let highlights_w = smoothstep(0.45, 0.9, y);
            let whites_w = smoothstep(0.5, 1.0, y);
            let blacks_w = 1.0 - smoothstep(0.0, 0.5, y);
            let whites_gain = 1.0 + wh * 0.35 * whites_w;
            let adj = sh * 0.25 * shadows_w + hi * 0.25 * highlights_w + bl * 0.12 * blacks_w;
            for x in &mut rgb {
                *x = (*x * whites_gain + adj).clamp(0.0, 1.0);
            }
        }
        rgb
    }
}

fn smoothstep(edge0: f32, edge1: f32, x: f32) -> f32 {
    let t = ((x - edge0) / (edge1 - edge0)).clamp(0.0, 1.0);
    t * t * (3.0 - 2.0 * t)
}

/// Refuse a non-finite or out-of-range control.
pub(crate) fn validate_light(p: &LightParams) -> Result<(), AdjustError> {
    let names = [
        "exposure",
        "contrast",
        "highlights",
        "shadows",
        "whites",
        "blacks",
    ];
    for (i, (v, name)) in p.values().into_iter().zip(names).enumerate() {
        let limit = if i == 0 { 5.0 } else { 100.0 };
        if !v.is_finite() || v.abs() > limit {
            return Err(AdjustError::InvalidParams(format!(
                "light {name} must be within -{limit}..={limit}"
            )));
        }
    }
    Ok(())
}

/// Light on a planar 8-bit buffer, with Pictura Raw's `u8` ↔ `f32` mapping.
pub(crate) fn light(p: &LightParams, buf: &mut PixelBuffer, n: usize) -> Result<(), AdjustError> {
    validate_light(p)?;
    let kernel = LightKernel::new(p);
    if kernel.is_identity() {
        return Ok(());
    }
    let to8 = |v: f32| (v * 255.0).round().clamp(0.0, 255.0) as u8;
    map_rgb(buf, n, |r, g, b| {
        kernel.pixel([r, g, b].map(|v| v as f32 / 255.0)).map(to8)
    });
    Ok(())
}

/// Light on a native-depth store through the shared colour-plane map.
pub(crate) fn light_native(
    p: &LightParams,
    samples: &mut Samples,
    width: usize,
    height: usize,
    channels: u8,
) -> Result<(), AdjustError> {
    validate_light(p)?;
    let kernel = LightKernel::new(p);
    if kernel.is_identity() {
        return Ok(());
    }
    samples.map_color_planes(width, height, channels, |rgb| {
        kernel.pixel(rgb.map(|v| v as f32)).map(f64::from)
    });
    Ok(())
}
