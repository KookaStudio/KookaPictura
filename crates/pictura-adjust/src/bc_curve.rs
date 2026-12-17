//! Brightness/Contrast transfer curves, legacy and normal (#1871).
//!
//! Both were measured from Photoshop output of a 256-level probe ramp. Legacy
//! is exact on every probe. The normal curve is a fit (Adobe's algorithm is
//! closed); the brightness-contrast-parity change's design records the fit.

use crate::types::{AdjustError, BrightnessContrastParams};

/// Amplitude of the normal contrast sine per contrast step.
const CONTRAST_SINE: f64 = 0.00098;

/// Legacy's pivot in an adjustment layer, measured from a Photoshop
/// adjustment layer over a photo whose mean is far from mid-grey.
pub(crate) const LAYER_PIVOT: u8 = 127;

pub(crate) fn validate(p: &BrightnessContrastParams) -> Result<(), AdjustError> {
    let (b, c) = BrightnessContrastParams::ranges(p.use_legacy);
    if !(b.0..=b.1).contains(&p.brightness) {
        return Err(AdjustError::InvalidParams("brightness out of range".into()));
    }
    if !(c.0..=c.1).contains(&p.contrast) {
        return Err(AdjustError::InvalidParams("contrast out of range".into()));
    }
    Ok(())
}

/// The raised (b > 0) normal brightness curve: a line of slope `2^(b/110)`
/// from black to a knee, then a cubic Hermite tail into white, or a power tail
/// where the Hermite would overshoot.
#[derive(Debug, Clone, Copy)]
pub(crate) struct Raised {
    slope: f64,
    knee_x: f64,
    knee_y: f64,
    end_slope: f64,
    /// Exponent of the power tail; `None` uses the Hermite tail.
    power: Option<f64>,
}

impl Raised {
    fn new(b: f64) -> Self {
        let slope = 2f64.powf(b / 110.0);
        let knee_y = 0.5 + 0.04 * (b / 150.0).powi(2);
        let knee_x = knee_y / slope;
        let mut curve = Self {
            slope,
            knee_x,
            knee_y,
            end_slope: 1.0 / (1.0 + 0.084 * b),
            power: None,
        };
        // The Hermite tail stays inside 0..1 and rising up to about +110;
        // beyond that the power tail keeps the knee's slope.
        let mut last = knee_y;
        let fits = (1..=64).all(|i| {
            let y = curve.tail(f64::from(i) / 64.0);
            let ok = y >= last - 1e-12 && y <= 1.0 + 1e-9;
            last = y;
            ok
        });
        if !fits {
            curve.power = Some(slope * (1.0 - knee_x) / (1.0 - knee_y));
        }
        curve
    }

    fn tail(&self, t: f64) -> f64 {
        let h = 1.0 - self.knee_x;
        match self.power {
            Some(alpha) => 1.0 - (1.0 - self.knee_y) * (1.0 - t).powf(alpha),
            None => {
                let (t2, t3) = (t * t, t * t * t);
                (2.0 * t3 - 3.0 * t2 + 1.0) * self.knee_y
                    + (t3 - 2.0 * t2 + t) * h * self.slope
                    + (-2.0 * t3 + 3.0 * t2)
                    + (t3 - t2) * h * self.end_slope
            }
        }
    }

    fn eval(&self, x: f64) -> f64 {
        if x <= self.knee_x {
            self.slope * x
        } else {
            self.tail(((x - self.knee_x) / (1.0 - self.knee_x)).min(1.0))
        }
    }

    /// The `x` this curve raises to `y`, by bisection (the curve is monotone).
    fn invert(&self, y: f64) -> f64 {
        if y <= self.knee_y {
            return y / self.slope;
        }
        // A steep power tail reaches 1.0 in floating point just short of x = 1.
        if y >= 1.0 {
            return 1.0;
        }
        let (mut lo, mut hi) = (self.knee_x, 1.0);
        for _ in 0..48 {
            let mid = 0.5 * (lo + hi);
            if self.eval(mid) < y {
                lo = mid;
            } else {
                hi = mid;
            }
        }
        0.5 * (lo + hi)
    }
}

/// One Brightness/Contrast setting as a channel transfer.
#[derive(Debug, Clone, Copy)]
pub(crate) enum BcCurve {
    Legacy {
        brightness: f64,
        contrast: i16,
        pivot: f64,
    },
    Normal {
        raised: Option<Raised>,
        lower: bool,
        contrast: f64,
    },
}

impl BcCurve {
    /// The curve for `p` in an adjustment layer, or `None` when the setting
    /// changes nothing.
    pub(crate) fn new(p: &BrightnessContrastParams) -> Result<Option<Self>, AdjustError> {
        Self::with_pivot(p, LAYER_PIVOT)
    }

    /// As [`Self::new`], with legacy stretching about `pivot`: Image >
    /// Adjustments passes the mean of the pixels it adjusts.
    pub(crate) fn with_pivot(
        p: &BrightnessContrastParams,
        pivot: u8,
    ) -> Result<Option<Self>, AdjustError> {
        validate(p)?;
        if p.brightness == 0 && p.contrast == 0 {
            return Ok(None);
        }
        Ok(Some(if p.use_legacy {
            Self::Legacy {
                brightness: f64::from(p.brightness),
                contrast: p.contrast,
                pivot: f64::from(pivot),
            }
        } else {
            let b = f64::from(p.brightness);
            Self::Normal {
                raised: (p.brightness != 0).then(|| Raised::new(b.abs())),
                lower: p.brightness < 0,
                contrast: f64::from(p.contrast),
            }
        }))
    }

    /// Legacy's stretch about `pivot`, in levels. Photoshop scales contrast
    /// to 0..255 with an integer `255·c/100`, adds brightness before a
    /// positive stretch and after a negative squeeze, and rounds the stretch
    /// half away from the pivot (`round`, for the 8-bit table).
    fn legacy_levels(
        v: f64,
        brightness: f64,
        contrast: i16,
        pivot: f64,
        round: fn(f64) -> f64,
    ) -> f64 {
        if contrast >= 100 {
            return if v + brightness >= pivot { 255.0 } else { 0.0 };
        }
        let scaled = f64::from(i32::from(contrast) * 255 / 100);
        if contrast < 0 {
            let k = (255.0 + scaled) / 255.0;
            pivot + round((v - pivot) * k) + brightness
        } else {
            let k = 255.0 / (255.0 - scaled);
            pivot + round((v + brightness - pivot) * k)
        }
    }

    /// The transfer on a unit value (0..1), clamped.
    pub(crate) fn eval(&self, u: f64) -> f64 {
        let y = match *self {
            Self::Legacy {
                brightness,
                contrast,
                pivot,
            } => Self::legacy_levels(u * 255.0, brightness, contrast, pivot, |x| x) / 255.0,
            Self::Normal {
                raised,
                lower,
                contrast,
            } => {
                let y = match raised {
                    Some(curve) if lower => curve.invert(u),
                    Some(curve) => curve.eval(u),
                    None => u,
                };
                y - CONTRAST_SINE * contrast * (2.0 * std::f64::consts::PI * y).sin()
            }
        };
        y.clamp(0.0, 1.0)
    }

    /// The 8-bit table, with legacy's rounding.
    pub(crate) fn lut8(&self) -> [u8; 256] {
        let mut lut = [0u8; 256];
        for (i, slot) in lut.iter_mut().enumerate() {
            let out = match *self {
                Self::Legacy {
                    brightness,
                    contrast,
                    pivot,
                } => Self::legacy_levels(i as f64, brightness, contrast, pivot, f64::round),
                Self::Normal { .. } => (self.eval(i as f64 / 255.0) * 255.0).round(),
            };
            *slot = out.clamp(0.0, 255.0) as u8;
        }
        lut
    }

    /// `n + 1` evenly spaced samples of [`Self::eval`] over 0..1, for
    /// interpolated native-depth lookups.
    pub(crate) fn table(&self, n: usize) -> Vec<f64> {
        (0..=n).map(|i| self.eval(i as f64 / n as f64)).collect()
    }
}

/// Legacy Brightness/Contrast's pivot for Image > Adjustments: the rounded
/// mean Rec. 601 luma of the pixels `counted` keeps. Measured from Photoshop
/// on a whole photo and on a selection of it; 128 when nothing is counted.
pub fn brightness_contrast_pivot(
    r: &[u8],
    g: &[u8],
    b: &[u8],
    counted: impl Fn(usize) -> bool,
) -> u8 {
    pivot_from_luma_sum(luma_sum(r, g, b, counted))
}

/// The thousandfold Rec. 601 luma sum and the count of the pixels `counted`
/// keeps, for summing a layer in parts before [`pivot_from_luma_sum`].
pub fn luma_sum(r: &[u8], g: &[u8], b: &[u8], counted: impl Fn(usize) -> bool) -> (u64, u64) {
    let (mut sum, mut count) = (0u64, 0u64);
    for (i, ((&r, &g), &b)) in r.iter().zip(g).zip(b).enumerate() {
        if counted(i) {
            sum += 299 * u64::from(r) + 587 * u64::from(g) + 114 * u64::from(b);
            count += 1;
        }
    }
    (sum, count)
}

/// The pivot for a [`luma_sum`] total.
pub fn pivot_from_luma_sum((sum, count): (u64, u64)) -> u8 {
    if count == 0 {
        return 128;
    }
    // Half rounds up: the probe ramp's mean of 127.75 pivots at 128.
    ((sum + 500 * count) / (1000 * count)) as u8
}

/// Brightness/Contrast as Image > Adjustments applies it: legacy stretches
/// about `pivot` (from [`brightness_contrast_pivot`]); the normal curve does
/// not depend on it.
pub fn apply_brightness_contrast_with_pivot(
    p: &BrightnessContrastParams,
    buf: &mut pictura_core::PixelBuffer,
    pivot: u8,
) -> Result<(), AdjustError> {
    let n = crate::common::validate(buf)?;
    if let Some(curve) = BcCurve::with_pivot(p, pivot)? {
        crate::common::map_lut(buf, n, &curve.lut8());
    }
    Ok(())
}

/// Linear interpolation of `table` (from [`BcCurve::table`]) at `u`.
pub(crate) fn sample_table(table: &[f64], u: f64) -> f64 {
    let n = table.len() - 1;
    let x = u.clamp(0.0, 1.0) * n as f64;
    let i = (x.floor() as usize).min(n - 1);
    let f = x - i as f64;
    table[i] + (table[i + 1] - table[i]) * f
}

#[cfg(test)]
#[path = "bc_curve_tests.rs"]
mod tests;
