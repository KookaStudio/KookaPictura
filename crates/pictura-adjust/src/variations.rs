//! Image > Adjustments > Variations (#1859).
//!
//! Adobe's Variations kernel is closed. This module implements the documented
//! behavioural approximation: overlapping tonal-band weights (the same
//! shadows/midtones/highlights parabolas as Color Balance) carry a per-band
//! RGB colour shift and equal-channel lightness shift, followed by a global
//! chroma scale about luma. The dialog adds fixed-direction steps; the kernel
//! itself is pointwise and deterministic.

use pictura_core::{PixelBuffer, VariationsParams};

use crate::color::band_weights;
use crate::common::{luma, map_rgb};
use crate::types::{AdjustError, ColorBalanceMode};

fn check_value(name: &str, value: f64) -> Result<(), AdjustError> {
    if !value.is_finite() || !(-100.0..=100.0).contains(&value) {
        return Err(AdjustError::InvalidParams(format!(
            "variations {name} must be -100..=100"
        )));
    }
    Ok(())
}

fn validate(p: &VariationsParams) -> Result<(), AdjustError> {
    for (name, band) in [
        ("shadows", &p.shadows),
        ("midtones", &p.midtones),
        ("highlights", &p.highlights),
    ] {
        for (channel, value) in ["red", "green", "blue"].into_iter().zip(band.color) {
            check_value(&format!("{name} {channel}"), value)?;
        }
        check_value(&format!("{name} lightness"), band.lightness)?;
    }
    check_value("saturation", p.saturation)
}

fn is_identity(p: &VariationsParams) -> bool {
    p.saturation == 0.0
        && [p.shadows, p.midtones, p.highlights]
            .iter()
            .all(|band| band.lightness == 0.0 && band.color == [0.0; 3])
}

pub(crate) fn variations(
    p: &VariationsParams,
    buf: &mut PixelBuffer,
    n: usize,
    mode: ColorBalanceMode,
) -> Result<(), AdjustError> {
    validate(p)?;
    if is_identity(p) {
        return Ok(());
    }
    let grayscale = mode == ColorBalanceMode::Grayscale;
    map_rgb(buf, n, |rv, gv, bv| {
        let (r, g, b) = (f64::from(rv), f64::from(gv), f64::from(bv));
        let y = luma(r, g, b) / 255.0;
        let w = band_weights(y);
        let lightness = w[0] * p.shadows.lightness
            + w[1] * p.midtones.lightness
            + w[2] * p.highlights.lightness;
        let mut out = [r, g, b];
        for (channel, value) in out.iter_mut().enumerate() {
            let colour = if grayscale {
                0.0
            } else {
                w[0] * p.shadows.color[channel]
                    + w[1] * p.midtones.color[channel]
                    + w[2] * p.highlights.color[channel]
            };
            *value += (colour + lightness) * 2.55;
        }
        if p.saturation != 0.0 {
            let y_out = luma(out[0], out[1], out[2]);
            let factor = 1.0 + p.saturation / 100.0;
            for value in &mut out {
                *value = y_out + (*value - y_out) * factor;
            }
        }
        out.map(|v| v.round().clamp(0.0, 255.0) as u8)
    });
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn validates_ranges() {
        let mut p = VariationsParams::default();
        p.shadows.color[0] = 101.0;
        assert!(validate(&p).is_err());
        let p = VariationsParams {
            saturation: f64::NAN,
            ..VariationsParams::default()
        };
        assert!(validate(&p).is_err());
    }
}
