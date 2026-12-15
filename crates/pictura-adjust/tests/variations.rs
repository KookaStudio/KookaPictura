//! Image > Adjustments > Variations (#1859) approximation kernel behaviour.

use pictura_adjust::{
    apply, apply_in_mode, apply_native, AdjustError, Adjustment, ColorBalanceMode, VariationsBand,
    VariationsParams,
};
use pictura_core::{PixelBuffer, Samples};

fn buf3(px: &[[u8; 3]]) -> PixelBuffer {
    let n = px.len();
    let mut data = vec![0u8; n * 3];
    for (i, p) in px.iter().enumerate() {
        data[i] = p[0];
        data[n + i] = p[1];
        data[2 * n + i] = p[2];
    }
    PixelBuffer {
        width: n as u32,
        height: 1,
        channels: 3,
        data: data.into(),
    }
}

fn buf4(px: &[[u8; 4]]) -> PixelBuffer {
    let n = px.len();
    let mut data = vec![0u8; n * 4];
    for (i, p) in px.iter().enumerate() {
        data[i] = p[0];
        data[n + i] = p[1];
        data[2 * n + i] = p[2];
        data[3 * n + i] = p[3];
    }
    PixelBuffer {
        width: n as u32,
        height: 1,
        channels: 4,
        data: data.into(),
    }
}

fn px3(b: &PixelBuffer, i: usize) -> [u8; 3] {
    let n = b.pixel_count();
    [b.data[i], b.data[n + i], b.data[2 * n + i]]
}

fn midtones(color: [f64; 3], lightness: f64) -> Adjustment {
    Adjustment::Variations(VariationsParams {
        midtones: VariationsBand { color, lightness },
        ..VariationsParams::default()
    })
}

#[test]
fn variations_identity_alpha_validation() {
    let mut rgba = buf4(&[[20, 40, 80, 77], [200, 150, 100, 128]]);
    let original = rgba.clone();
    apply(
        &Adjustment::Variations(VariationsParams::default()),
        &mut rgba,
    )
    .unwrap();
    assert_eq!(rgba, original, "all-zero Variations is bit-exact identity");

    apply(&midtones([40.0, 0.0, 0.0], 0.0), &mut rgba).unwrap();
    let n = rgba.pixel_count();
    assert_eq!(&rgba.data[3 * n..], &[77, 128], "alpha is untouched");
    assert_ne!(&rgba.data[..3 * n], &original.data[..3 * n]);
}

#[test]
fn variations_color_shifts_and_bands() {
    let gray = buf3(&[[128, 128, 128]]);
    let shifted = |color: [f64; 3]| {
        let mut b = gray.clone();
        apply(&midtones(color, 0.0), &mut b).unwrap();
        px3(&b, 0)
    };
    let red = shifted([30.0, 0.0, 0.0]);
    assert!(red[0] > red[1] && red[0] > red[2], "More Red: {red:?}");
    assert_eq!(red[1], red[2]);
    let cyan = shifted([-30.0, 0.0, 0.0]);
    assert!(cyan[0] < cyan[1], "More Cyan lowers red: {cyan:?}");
    let yellow = shifted([0.0, 0.0, -30.0]);
    assert!(yellow[2] < yellow[0], "More Yellow lowers blue: {yellow:?}");
    let blue = shifted([0.0, 0.0, 30.0]);
    assert!(blue[2] > blue[0], "More Blue raises blue: {blue:?}");

    let ramp = buf3(&[[20, 20, 20], [128, 128, 128], [200, 200, 200]]);
    let delta = |band: fn(VariationsParams) -> VariationsParams| {
        let mut b = ramp.clone();
        apply(
            &Adjustment::Variations(band(VariationsParams::default())),
            &mut b,
        )
        .unwrap();
        [0, 1, 2].map(|i| i32::from(px3(&b, i)[0]) - i32::from(px3(&ramp, i)[0]))
    };
    let shadows = delta(|mut p| {
        p.shadows.color = [40.0, 0.0, 0.0];
        p
    });
    assert!(
        shadows[0] > shadows[1] && shadows[1] > shadows[2],
        "shadows affect dark most: {shadows:?}"
    );
    let mids = delta(|mut p| {
        p.midtones.color = [40.0, 0.0, 0.0];
        p
    });
    assert!(
        mids[1] > mids[0] && mids[1] > mids[2],
        "midtones affect mid most: {mids:?}"
    );
    let highlights = delta(|mut p| {
        p.highlights.color = [40.0, 0.0, 0.0];
        p
    });
    assert!(
        highlights[2] > highlights[1] && highlights[1] > highlights[0],
        "highlights affect light most: {highlights:?}"
    );
}

#[test]
fn variations_lightness_saturation_and_grayscale() {
    let gray = buf3(&[[100, 100, 100]]);
    let mut lighter = gray.clone();
    apply(&midtones([0.0; 3], 20.0), &mut lighter).unwrap();
    let lifted = px3(&lighter, 0);
    assert!(lifted.iter().all(|&v| v > 100) && lifted[0] == lifted[1] && lifted[1] == lifted[2]);
    let mut darker = gray.clone();
    apply(&midtones([0.0; 3], -20.0), &mut darker).unwrap();
    let lowered = px3(&darker, 0);
    assert!(lowered.iter().all(|&v| v < 100));

    let color = buf3(&[[200, 100, 50]]);
    let mut neutral = color.clone();
    apply(
        &Adjustment::Variations(VariationsParams {
            saturation: -100.0,
            ..VariationsParams::default()
        }),
        &mut neutral,
    )
    .unwrap();
    let gray_pixel = px3(&neutral, 0);
    assert_eq!(gray_pixel[0], gray_pixel[1]);
    assert_eq!(gray_pixel[1], gray_pixel[2]);

    let mut vivid = color.clone();
    apply(
        &Adjustment::Variations(VariationsParams {
            saturation: 50.0,
            ..VariationsParams::default()
        }),
        &mut vivid,
    )
    .unwrap();
    let spread = |p: [u8; 3]| i32::from(p[0].max(p[1]).max(p[2]) - p[0].min(p[1]).min(p[2]));
    assert!(spread(px3(&vivid, 0)) > spread(px3(&color, 0)));

    let mut gray_color = gray.clone();
    apply_in_mode(
        &midtones([60.0, 0.0, 0.0], 0.0),
        &mut gray_color,
        ColorBalanceMode::Grayscale,
    )
    .unwrap();
    assert_eq!(
        gray_color, gray,
        "Grayscale ignores colour shifts, so no cast is introduced"
    );
    let mut gray_light = gray.clone();
    apply_in_mode(
        &midtones([0.0; 3], 20.0),
        &mut gray_light,
        ColorBalanceMode::Grayscale,
    )
    .unwrap();
    assert!(px3(&gray_light, 0)[0] > 100);
}

#[test]
fn variations_validation_and_native_refusal() {
    let mut b = buf3(&[[100, 120, 140]]);
    let original = b.clone();
    let invalid = [
        VariationsParams {
            shadows: VariationsBand {
                color: [101.0, 0.0, 0.0],
                lightness: 0.0,
            },
            ..VariationsParams::default()
        },
        VariationsParams {
            midtones: VariationsBand {
                color: [0.0; 3],
                lightness: -101.0,
            },
            ..VariationsParams::default()
        },
        VariationsParams {
            highlights: VariationsBand {
                color: [0.0, 0.0, f64::NAN],
                lightness: 0.0,
            },
            ..VariationsParams::default()
        },
        VariationsParams {
            saturation: f64::INFINITY,
            ..VariationsParams::default()
        },
    ];
    for p in invalid {
        assert!(matches!(
            apply(&Adjustment::Variations(p), &mut b),
            Err(AdjustError::InvalidParams(_))
        ));
        assert_eq!(b, original, "invalid parameters must not mutate");
    }

    let mut store = Samples::U16(vec![10, 20, 30, 40, 50, 60].into());
    let before = store.clone();
    let err = apply_native(&midtones([20.0, 0.0, 0.0], 0.0), &mut store, 2, 1, 3).unwrap_err();
    assert!(matches!(err, AdjustError::Unsupported(_)));
    assert_eq!(store, before);
}
