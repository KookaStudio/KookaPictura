//! Shared HDR Toning controls.
//!
//! The 8-bit HDR Toning filter and the f32 HDR Conversion path use the same
//! nine Local Adaptation controls. Keeping the type and its ranges here stops
//! the two surfaces from drifting.
//!
//! The Toning Curve remaps luminance on the image's log-luminance (EV) axis
//! before the tone map. CS6's operator is closed; the axis bounds and the
//! remap below are an approximation (`docs/04-image-ops/adjustments/hdr-toning.md`).

use std::borrow::Borrow;

/// Local Adaptation controls, in dialog order. `Default` is the `Default`
/// preset the HDR Toning dialog opens with.
#[derive(Debug, Clone, PartialEq)]
pub struct HdrToningParams {
    pub radius: f64,
    pub strength: f64,
    pub gamma: f64,
    pub exposure: f64,
    pub detail: f64,
    pub shadow: f64,
    pub highlight: f64,
    pub vibrance: f64,
    pub saturation: f64,
    /// The Toning Curve's 256 output samples over the normalised EV axis;
    /// `None` is the identity. Shared, so a `Filter` carrying it stays small.
    pub curve: Option<std::sync::Arc<ToningCurve>>,
}

/// Toning Curve samples: output `0..=1` at input `i / 255` of the EV axis.
pub type ToningCurve = [f32; 256];

impl Default for HdrToningParams {
    fn default() -> Self {
        Self {
            radius: 187.0,
            strength: 4.0,
            gamma: 0.99,
            exposure: 0.0,
            detail: 30.0,
            shadow: 0.0,
            highlight: 0.0,
            vibrance: 0.0,
            saturation: 20.0,
            curve: None,
        }
    }
}

fn in_range(v: f64, lo: f64, hi: f64) -> bool {
    v.is_finite() && (lo..=hi).contains(&v)
}

/// Validate the nine controls. The caller maps the reason to its own error
/// type (`FilterError` for the 8-bit filter, `AdjustError` for conversion).
pub fn validate_hdr_toning_params(p: &HdrToningParams) -> Result<(), String> {
    let checks = [
        ("radius", p.radius, 1.0, 500.0),
        ("strength", p.strength, 0.01, 4.0),
        ("gamma", p.gamma, 0.01, 9.99),
        ("exposure", p.exposure, -5.0, 5.0),
        ("detail", p.detail, -100.0, 300.0),
        ("shadow", p.shadow, -100.0, 100.0),
        ("highlight", p.highlight, -100.0, 100.0),
        ("vibrance", p.vibrance, -100.0, 100.0),
        ("saturation", p.saturation, -100.0, 100.0),
    ];
    for (name, value, lo, hi) in checks {
        if !in_range(value, lo, hi) {
            return Err(format!("hdr toning {name} {value} must be in {lo}..={hi}"));
        }
    }
    if let Some(curve) = &p.curve {
        if let Some(bad) = curve.iter().find(|v| !in_range(f64::from(**v), 0.0, 1.0)) {
            return Err(format!("hdr toning curve sample {bad} must be in 0..=1"));
        }
    }
    Ok(())
}

// `ponytail:` black pixels clamp here, so one near-black pixel still widens
// the axis down to -12 EV; CS6's axis bounds are unknown.
const FLOOR_EV: f64 = -12.0;

fn ev(lum: f64) -> f64 {
    lum.max(FLOOR_EV.exp2()).log2()
}

/// The Toning Curve's horizontal axis: whole EVs from the darkest to the
/// brightest luminance, at least one EV wide.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct ToningAxis {
    pub min_ev: f64,
    pub max_ev: f64,
}

impl ToningAxis {
    /// The axis over `lums`; non-finite values are skipped.
    pub fn of<I>(lums: I) -> Self
    where
        I: IntoIterator,
        I::Item: Borrow<f64>,
    {
        let (lo, hi) = lums
            .into_iter()
            .map(|l| *l.borrow())
            .filter(|l| l.is_finite())
            .fold((f64::INFINITY, f64::NEG_INFINITY), |(lo, hi), l| {
                (lo.min(ev(l)), hi.max(ev(l)))
            });
        if lo > hi {
            return Self {
                min_ev: FLOOR_EV,
                max_ev: 0.0,
            };
        }
        let min_ev = lo.floor();
        Self {
            min_ev,
            max_ev: hi.ceil().max(min_ev + 1.0),
        }
    }

    fn span(&self) -> f64 {
        self.max_ev - self.min_ev
    }

    /// Where `lum` sits on the axis, `0..=1`.
    pub fn position(&self, lum: f64) -> f64 {
        ((ev(lum) - self.min_ev) / self.span()).clamp(0.0, 1.0)
    }
}

/// The luminance histogram the curve editor draws: 256 bins over `axis`.
/// Two passes over `lums` (axis, then bins), so a caller can stream them.
pub fn toning_histogram<I>(lums: I) -> (ToningAxis, [u32; 256])
where
    I: IntoIterator + Clone,
    I::Item: Borrow<f64>,
{
    let axis = ToningAxis::of(lums.clone());
    let mut bins = [0u32; 256];
    for l in lums
        .into_iter()
        .map(|l| *l.borrow())
        .filter(|l| l.is_finite())
    {
        bins[(axis.position(l) * 255.0).round() as usize] += 1;
    }
    (axis, bins)
}

/// The factor that moves luminance `lum` to where `curve` maps it on `axis`;
/// `1` for a non-finite `lum`, which the axis skipped too.
pub fn toning_gain(curve: &ToningCurve, axis: ToningAxis, lum: f64) -> f64 {
    if !lum.is_finite() {
        return 1.0;
    }
    let at = axis.position(lum) * 255.0;
    let i = (at as usize).min(254);
    let t = f64::from(curve[i]) + (f64::from(curve[i + 1]) - f64::from(curve[i])) * (at - i as f64);
    (axis.min_ev + t * axis.span()).exp2() / lum.max(FLOOR_EV.exp2())
}

/// Local Adaptation's filmic roll-off on a tone target: a quadratic shoulder
/// from 0.85 and toe below 0.10. Both reach their bound with zero slope, so
/// targets past white or black saturate there and the curve stays continuous
/// and monotone (a target just past 1.0 used to fold back to 0.85).
pub fn local_adaptation_rolloff(target: f64) -> f64 {
    if target >= 1.0 {
        1.0
    } else if target > 0.85 {
        let t = (target - 0.85) / 0.15;
        0.85 + 0.15 * (1.0 - (1.0 - t).powi(2))
    } else if target <= 0.0 {
        0.0
    } else if target < 0.10 {
        let t = target / 0.10;
        0.10 * t * t
    } else {
        target
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn identity() -> ToningCurve {
        std::array::from_fn(|i| i as f32 / 255.0)
    }

    #[test]
    fn toning_axis_spans_whole_evs() {
        let axis = ToningAxis::of([0.3, 5.0]);
        assert_eq!((axis.min_ev, axis.max_ev), (-2.0, 3.0));
        let one = ToningAxis::of([1.0]);
        assert_eq!(one.max_ev - one.min_ev, 1.0);
        assert_eq!(ToningAxis::of([0.0, 0.5]).min_ev, -12.0);
    }

    #[test]
    fn identity_curve_keeps_luminance() {
        let axis = ToningAxis::of([0.01, 40.0]);
        for k in 0..58 {
            let lum = 0.01 * 1.15f64.powi(k);
            let gain = toning_gain(&identity(), axis, lum);
            assert!((gain - 1.0).abs() < 1e-5, "gain {gain} at {lum}");
        }
    }

    #[test]
    fn toning_curve_remaps_on_the_ev_axis() {
        let axis = ToningAxis::of([0.25, 4.0]);
        assert_eq!((axis.min_ev, axis.max_ev), (-2.0, 2.0));
        let raised: ToningCurve = std::array::from_fn(|i| {
            let t = i as f32 / 255.0;
            t + 0.25 * (std::f32::consts::PI * t).sin()
        });
        assert!((toning_gain(&raised, axis, 0.25) - 1.0).abs() < 1e-9);
        assert!((toning_gain(&raised, axis, 4.0) - 1.0).abs() < 1e-6);
        let middle = 1.0;
        let target_t = (raised[127] as f64 + raised[128] as f64) / 2.0;
        let gain = toning_gain(&raised, axis, middle);
        let expected = (-2.0 + target_t * 4.0).exp2();
        assert!((middle * gain - expected).abs() < 1e-2, "{}", middle * gain);
        assert!(gain > 1.5);
    }

    #[test]
    fn toning_histogram_bins_every_sample() {
        let lums: Vec<f64> = (0..100).map(|i| 0.01 * 1.08f64.powi(i)).collect();
        let (axis, bins) = toning_histogram(&lums);
        assert_eq!(bins.iter().sum::<u32>(), 100);
        assert_eq!(
            (axis.position(lums[0]) * 255.0).round() as usize,
            bins.iter().position(|&b| b > 0).unwrap()
        );
        let last = bins.iter().rposition(|&b| b > 0).unwrap();
        assert_eq!((axis.position(lums[99]) * 255.0).round() as usize, last);
        // Whole-EV bounds put the extremes inside the axis.
        assert!(axis.min_ev <= ev(lums[0]) && axis.max_ev >= ev(lums[99]));
        // A streamed iterator bins the same as the slice.
        let streamed = toning_histogram((0..100).map(|i| 0.01 * 1.08f64.powi(i)));
        assert_eq!(streamed, (axis, bins));
    }

    #[test]
    fn non_finite_luminance_keeps_unit_gain() {
        let raised: ToningCurve = std::array::from_fn(|i| (i as f32 / 255.0).sqrt());
        let axis = ToningAxis::of([0.01, 40.0]);
        for lum in [f64::INFINITY, f64::NEG_INFINITY, f64::NAN] {
            assert_eq!(toning_gain(&raised, axis, lum), 1.0, "{lum}");
        }
    }

    #[test]
    fn bad_toning_curve_is_refused() {
        for bad in [-0.1, 1.5, f32::NAN] {
            let mut curve = identity();
            curve[100] = bad;
            let params = HdrToningParams {
                curve: Some(curve.into()),
                ..Default::default()
            };
            assert!(validate_hdr_toning_params(&params).is_err(), "{bad}");
        }
        let ok = HdrToningParams {
            curve: Some(identity().into()),
            ..Default::default()
        };
        assert!(validate_hdr_toning_params(&ok).is_ok());
    }

    #[test]
    fn rolloff_is_continuous_and_monotone() {
        let mut prev = local_adaptation_rolloff(-2.0);
        assert_eq!(prev, 0.0);
        for k in -2000..=4000 {
            let v = local_adaptation_rolloff(k as f64 / 1000.0);
            assert!(v >= prev, "not monotone at {k}");
            assert!(v - prev < 0.002, "jump {} at {k}", v - prev);
            assert!((0.0..=1.0).contains(&v));
            prev = v;
        }
        assert_eq!(local_adaptation_rolloff(3.0), 1.0);
        assert_eq!(local_adaptation_rolloff(0.5), 0.5);
    }
}
