use super::*;
use crate::AdjustError;

fn identity() -> ExposureGamma {
    ExposureGamma {
        exposure_ev: 0.0,
        gamma: 1.0,
    }
}

fn non_uniform_rgb() -> Vec<f32> {
    // Planar: one R, G, and B plane of four pixels.
    vec![
        0.2, 1.6, 0.1, 2.0, // R
        0.4, 0.5, 0.3, 0.7, // G
        0.8, 0.25, 0.6, 0.3, // B
    ]
}

#[test]
fn identity_is_neutral() {
    let src = [0.0f32, 0.25, 0.5, 1.0, 2.0];
    let out = exposure_gamma(&src, identity()).unwrap();
    for (a, b) in src.iter().zip(&out) {
        assert!((a - b).abs() < 1e-6, "{a} -> {b}");
    }
}

#[test]
fn documented_formula_above_one_is_unclamped() {
    // (2.0 * 2^1)^(1/2) = 2.0
    let out = exposure_gamma(
        &[2.0],
        ExposureGamma {
            exposure_ev: 1.0,
            gamma: 2.0,
        },
    )
    .unwrap();
    assert!((out[0] - 2.0).abs() < 1e-5, "got {}", out[0]);
}

#[test]
fn zero_and_negative_are_defined() {
    let out = exposure_gamma(
        &[0.0, -0.5, -2.0],
        ExposureGamma {
            exposure_ev: 0.0,
            gamma: 2.0,
        },
    )
    .unwrap();
    assert_eq!(out[0], 0.0);
    assert!(out[1] < 0.0 && out[1].is_finite(), "{:?}", out);
    assert!(out[2] < 0.0 && out[2].is_finite(), "{:?}", out);
}

#[test]
fn bad_parameters_are_rejected() {
    for gamma in [0.0, -1.0, f64::NAN, f64::INFINITY] {
        assert!(matches!(
            exposure_gamma(
                &[1.0],
                ExposureGamma {
                    exposure_ev: 0.0,
                    gamma
                }
            ),
            Err(AdjustError::InvalidParams(_))
        ));
    }
    for exposure_ev in [f64::NAN, f64::INFINITY] {
        assert!(matches!(
            exposure_gamma(
                &[1.0],
                ExposureGamma {
                    exposure_ev,
                    gamma: 1.0
                }
            ),
            Err(AdjustError::InvalidParams(_))
        ));
    }
}

#[test]
fn each_method_changes_samples() {
    let src = non_uniform_rgb();
    let methods = [
        HdrToneMap::ExposureGamma(ExposureGamma {
            exposure_ev: 1.0,
            gamma: 1.0,
        }),
        HdrToneMap::EqualizeHistogram,
        HdrToneMap::HighlightCompression,
        HdrToneMap::LocalAdaptation(LocalAdaptationParams {
            radius: 2.0,
            ..Default::default()
        }),
    ];
    for method in methods {
        let out = tone_map(&src, 4, 1, 3, method.clone()).unwrap();
        assert_ne!(out, src, "{method:?} must change the samples");
        assert!(
            out.iter().all(|v| v.is_finite()),
            "{method:?} produced a non-finite sample"
        );
    }
}

#[test]
fn equalize_histogram_keeps_uniform_input_finite() {
    let src = vec![0.5f32; 12];
    let out = tone_map(&src, 4, 1, 3, HdrToneMap::EqualizeHistogram).unwrap();
    assert_eq!(out, src);
}

#[test]
fn highlight_compression_keeps_midtones_and_maps_white() {
    let out = tone_map(&[0.5, 4.0], 2, 1, 1, HdrToneMap::HighlightCompression).unwrap();
    assert!((out[0] - 0.5).abs() < 1e-6, "mid-tone changed: {}", out[0]);
    assert!(out[1] > 0.9 && out[1] < 1.0, "highlight: {}", out[1]);
}

#[test]
fn bad_local_adaptation_parameters_are_refused() {
    let src = non_uniform_rgb();
    let bad = [
        LocalAdaptationParams {
            radius: 0.0,
            ..Default::default()
        },
        LocalAdaptationParams {
            strength: f64::NAN,
            ..Default::default()
        },
        LocalAdaptationParams {
            curve: Some([1.5; 256].into()),
            ..Default::default()
        },
        LocalAdaptationParams {
            curve: Some([f32::NAN; 256].into()),
            ..Default::default()
        },
    ];
    for params in bad {
        assert!(matches!(
            tone_map(&src, 4, 1, 3, HdrToneMap::LocalAdaptation(params)),
            Err(AdjustError::InvalidParams(_))
        ));
    }
}

/// A grey log ramp from 0.002 to 0.5, planar RGB, 16 x 1.
fn grey_ramp() -> Vec<f32> {
    let plane: Vec<f32> = (0..16)
        .map(|i| 0.002 * (0.5f32 / 0.002).powf(i as f32 / 15.0))
        .collect();
    plane.repeat(3)
}

fn raised_curve() -> [f32; 256] {
    std::array::from_fn(|i| {
        let t = i as f32 / 255.0;
        t + 0.25 * (std::f32::consts::PI * t).sin()
    })
}

fn local(curve: Option<[f32; 256]>) -> HdrToneMap {
    HdrToneMap::LocalAdaptation(LocalAdaptationParams {
        radius: 1.0,
        curve: curve.map(Into::into),
        ..Default::default()
    })
}

#[test]
fn identity_toning_curve_matches_no_curve() {
    let src = grey_ramp();
    let identity: [f32; 256] = std::array::from_fn(|i| i as f32 / 255.0);
    let plain = tone_map(&src, 16, 1, 3, local(None)).unwrap();
    let curved = tone_map(&src, 16, 1, 3, local(Some(identity))).unwrap();
    for (a, b) in plain.iter().zip(&curved) {
        assert!((a - b).abs() < 1e-4, "{a} vs {b}");
    }
}

#[test]
fn local_adaptation_applies_toning_curve() {
    let src = grey_ramp();
    let plain = tone_map(&src, 16, 1, 3, local(None)).unwrap();
    let curved = tone_map(&src, 16, 1, 3, local(Some(raised_curve()))).unwrap();
    assert!(
        curved[8] > plain[8] + 0.01,
        "midtone {} vs {}",
        curved[8],
        plain[8]
    );
    assert!(curved.iter().all(|v| v.is_finite()));
}

#[test]
fn local_adaptation_highlights_roll_off_without_a_step() {
    let n = 256;
    let plane: Vec<f32> = (0..n)
        .map(|i| 0.05 * (8.0f32 / 0.05).powf(i as f32 / (n - 1) as f32))
        .collect();
    let src = plane.repeat(3);
    let method = HdrToneMap::LocalAdaptation(LocalAdaptationParams {
        radius: 1.0,
        exposure: 1.5,
        ..Default::default()
    });
    let out = tone_map(&src, n, 1, 3, method).unwrap();
    assert!(out[n - 1] > 0.99, "white end {}", out[n - 1]);
    for w in out[..n].windows(2) {
        assert!(w[1] >= w[0] - 1e-4, "steps down {} -> {}", w[0], w[1]);
        assert!(w[1] - w[0] < 0.05, "jumps {} -> {}", w[0], w[1]);
    }
}
