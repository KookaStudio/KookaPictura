use super::*;
use crate::{apply, apply_native, Adjustment};
use pictura_core::{PixelBuffer, Samples};

fn params(brightness: i16, contrast: i16, use_legacy: bool) -> BrightnessContrastParams {
    BrightnessContrastParams {
        brightness,
        contrast,
        use_legacy,
    }
}

/// The table Image > Adjustments builds for the probe ramp, whose mean pivots
/// at 128.
fn lut(b: i16, c: i16, legacy: bool) -> [u8; 256] {
    BcCurve::with_pivot(&params(b, c, legacy), 128)
        .unwrap()
        .map_or_else(|| std::array::from_fn(|i| i as u8), |curve| curve.lut8())
}

/// (brightness, contrast, [(level, Photoshop's output)]).
type Points = &'static [(i16, i16, &'static [(usize, u8)])];

/// Levels read from Photoshop's output of the probe ramp (#1871).
const LEGACY_POINTS: Points = &[
    (
        -100,
        0,
        &[
            (0, 0),
            (100, 0),
            (128, 28),
            (160, 60),
            (254, 154),
            (255, 155),
        ],
    ),
    (-28, 75, &[(100, 0), (128, 16), (160, 144), (200, 255)]),
    (
        0,
        -50,
        &[
            (0, 64),
            (1, 64),
            (32, 80),
            (100, 114),
            (128, 128),
            (254, 191),
            (255, 192),
        ],
    ),
    (
        0,
        50,
        &[(64, 0), (100, 72), (128, 128), (160, 192), (200, 255)],
    ),
    (0, 100, &[(100, 0), (127, 0), (128, 255), (255, 255)]),
    (
        50,
        0,
        &[(0, 50), (1, 51), (100, 150), (200, 250), (230, 255)],
    ),
    (94, 75, &[(1, 0), (32, 120), (64, 248), (100, 255)]),
    // Negative contrast adds brightness after the squeeze.
    (-100, -100, &[(0, 28), (128, 28), (255, 28)]),
    (100, -100, &[(0, 228), (255, 228)]),
    (-50, -50, &[(0, 14), (64, 46), (255, 142)]),
    (100, -75, &[(0, 196), (64, 212), (255, 255)]),
    // Contrast 100 cuts at 128 - brightness.
    (100, 100, &[(27, 0), (28, 255)]),
    (-100, 100, &[(227, 0), (228, 255)]),
    (16, 100, &[(111, 0), (112, 255)]),
    // Contrast scales to 255·c/100 before the stretch: 99 is 85×, not 100×.
    (
        0,
        99,
        &[(126, 0), (127, 43), (128, 128), (129, 213), (130, 255)],
    ),
    (
        40,
        90,
        &[(75, 0), (76, 10), (88, 128), (100, 246), (101, 255)],
    ),
];

/// Photoshop's legacy 100/66 on `flower.jpg` (mean luma 93.3): the dialog
/// pivots at the mean, an adjustment layer at 127 (#1871).
#[test]
fn legacy_pivot_follows_route() {
    let p = params(100, 66, true);
    let dialog = BcCurve::with_pivot(&p, 93).unwrap().unwrap().lut8();
    let layer = BcCurve::new(&p).unwrap().unwrap().lut8();
    for (x, in_dialog, in_layer) in [(0, 114, 48), (2, 119, 54), (20, 172, 106), (33, 210, 145)] {
        assert_eq!(dialog[x], in_dialog, "dialog at {x}");
        assert_eq!(layer[x], in_layer, "layer at {x}");
    }
    // At full contrast the dialog's threshold moves with the pivot too.
    let cut = BcCurve::with_pivot(&params(100, 100, true), 93)
        .unwrap()
        .unwrap()
        .lut8();
    assert!(cut.iter().all(|&v| v == 255));
}

#[test]
fn pivot_is_rounded_mean_luma_of_counted_pixels() {
    let ramp: Vec<u8> = (0..=255).collect();
    assert_eq!(
        brightness_contrast_pivot(&ramp, &ramp, &ramp, |_| true),
        128
    );
    // Rec. 601 weights, not an RGB average: pure green 200 is 117.4.
    let (zero, green) = ([0u8; 4], [200u8; 4]);
    assert_eq!(
        brightness_contrast_pivot(&zero, &green, &zero, |_| true),
        117
    );
    assert_eq!(
        brightness_contrast_pivot(&ramp, &ramp, &ramp, |i| i < 10),
        5
    );
    assert_eq!(
        brightness_contrast_pivot(&ramp, &ramp, &ramp, |_| false),
        128
    );
}

#[test]
fn apply_with_pivot_maps_planar_colour_only() {
    let mut buf = gray_buffer();
    apply_brightness_contrast_with_pivot(&params(0, 100, true), &mut buf, 64).unwrap();
    assert_eq!(buf.data[63], 0);
    assert_eq!(buf.data[256 + 64], 255);
    assert!(buf.data[3 * 256..].iter().all(|&a| a == 255));
}

#[test]
fn legacy_matches_photoshop_points() {
    for &(b, c, points) in LEGACY_POINTS {
        let table = lut(b, c, true);
        for &(x, want) in points {
            assert_eq!(table[x], want, "legacy {b}/{c} at {x}");
        }
    }
}

/// (brightness, contrast, [(level, Photoshop's output)]). Points on the
/// steep end of a lowered curve are left out: there one input level spans many
/// output levels.
const NORMAL_POINTS: Points = &[
    (
        -150,
        0,
        &[
            (32, 12),
            (64, 25),
            (100, 39),
            (128, 50),
            (160, 63),
            (200, 85),
            (230, 113),
        ],
    ),
    (
        -75,
        0,
        &[
            (32, 20),
            (64, 40),
            (100, 62),
            (128, 80),
            (160, 102),
            (200, 137),
            (230, 177),
        ],
    ),
    (
        -75,
        50,
        &[
            (32, 14),
            (64, 29),
            (100, 50),
            (128, 68),
            (160, 94),
            (200, 141),
            (230, 189),
        ],
    ),
    (
        -50,
        0,
        &[
            (32, 23),
            (64, 47),
            (100, 73),
            (128, 93),
            (160, 118),
            (200, 156),
            (230, 195),
        ],
    ),
    (
        -25,
        0,
        &[
            (32, 27),
            (64, 55),
            (100, 85),
            (128, 109),
            (160, 137),
            (200, 175),
            (230, 210),
        ],
    ),
    (
        0,
        -50,
        &[
            (32, 41),
            (64, 76),
            (100, 108),
            (128, 128),
            (160, 151),
            (200, 188),
            (230, 222),
        ],
    ),
    (
        0,
        -25,
        &[
            (32, 37),
            (64, 70),
            (100, 104),
            (128, 128),
            (160, 155),
            (200, 194),
            (230, 226),
        ],
    ),
    (
        0,
        10,
        &[
            (32, 30),
            (64, 62),
            (100, 98),
            (128, 128),
            (160, 162),
            (200, 202),
            (230, 232),
        ],
    ),
    (
        0,
        25,
        &[
            (32, 27),
            (64, 58),
            (100, 96),
            (128, 128),
            (160, 165),
            (200, 206),
            (230, 234),
        ],
    ),
    (
        0,
        50,
        &[
            (32, 23),
            (64, 52),
            (100, 92),
            (128, 128),
            (160, 169),
            (200, 212),
            (230, 238),
        ],
    ),
    (
        0,
        75,
        &[
            (32, 18),
            (64, 46),
            (100, 88),
            (128, 128),
            (160, 174),
            (200, 218),
            (230, 241),
        ],
    ),
    (
        0,
        100,
        &[
            (32, 14),
            (64, 40),
            (100, 84),
            (128, 128),
            (160, 178),
            (200, 224),
            (230, 245),
        ],
    ),
    (
        10,
        0,
        &[
            (32, 34),
            (64, 68),
            (100, 107),
            (128, 136),
            (160, 171),
            (200, 212),
            (230, 238),
        ],
    ),
    (
        25,
        0,
        &[
            (32, 37),
            (64, 75),
            (100, 117),
            (128, 150),
            (160, 185),
            (200, 222),
            (230, 244),
        ],
    ),
    (
        50,
        0,
        &[
            (32, 44),
            (64, 88),
            (100, 137),
            (128, 171),
            (160, 203),
            (200, 233),
            (230, 248),
        ],
    ),
    (
        75,
        0,
        &[
            (32, 51),
            (64, 103),
            (100, 158),
            (128, 191),
            (160, 219),
            (200, 241),
            (230, 251),
        ],
    ),
    (
        110,
        0,
        &[
            (32, 64),
            (64, 128),
            (100, 191),
            (128, 221),
            (160, 240),
            (200, 250),
            (230, 253),
        ],
    ),
    (
        150,
        0,
        &[
            (32, 82),
            (64, 162),
            (100, 219),
            (128, 239),
            (160, 249),
            (200, 253),
            (230, 254),
        ],
    ),
    (
        150,
        100,
        &[
            (32, 60),
            (64, 181),
            (100, 238),
            (128, 249),
            (160, 253),
            (200, 255),
        ],
    ),
];

#[test]
fn modern_matches_photoshop_points() {
    for &(b, c, points) in NORMAL_POINTS {
        let table = lut(b, c, false);
        // ponytail: the fitted tail is 3 levels off at +110 and 2 at +150.
        let tolerance = if b >= 110 { 3 } else { 1 };
        for &(x, want) in points {
            let got = table[x];
            assert!(
                got.abs_diff(want) <= tolerance,
                "normal {b}/{c} at {x}: got {got}, Photoshop {want}"
            );
        }
        assert_eq!((table[0], table[255]), (0, 255), "normal {b}/{c} endpoints");
    }
}

#[test]
fn modern_brightness_is_monotone_and_inverse() {
    for b in (-150..=150).step_by(5) {
        let Some(curve) = BcCurve::new(&params(b, 0, false)).unwrap() else {
            continue;
        };
        let mut last = 0.0;
        for i in 0..=1024 {
            let y = curve.eval(f64::from(i) / 1024.0);
            assert!(y >= last - 1e-9, "brightness {b} falls at {i}");
            last = y;
        }
        let ends = (curve.eval(0.0), curve.eval(1.0));
        assert!(
            ends.0.abs() < 1e-9 && (ends.1 - 1.0).abs() < 1e-9,
            "brightness {b} ends at {ends:?}"
        );
        if b > 0 {
            let lower = BcCurve::new(&params(-b, 0, false)).unwrap().unwrap();
            for i in 0..=255 {
                let u = f64::from(i) / 255.0;
                let back = lower.eval(curve.eval(u)) * 255.0;
                assert!((back - f64::from(i)).abs() <= 1.0, "±{b} at {i}: {back}");
            }
        }
    }
}

fn gray_buffer() -> PixelBuffer {
    let mut buf = PixelBuffer::new(256, 1, 4);
    for i in 0..256 {
        for c in 0..3 {
            buf.data[c * 256 + i] = i as u8;
        }
        buf.data[3 * 256 + i] = 255;
    }
    buf
}

fn apply_bc(b: i16, c: i16, legacy: bool) -> Result<PixelBuffer, crate::AdjustError> {
    let mut buf = gray_buffer();
    apply(
        &Adjustment::BrightnessContrast(params(b, c, legacy)),
        &mut buf,
    )?;
    Ok(buf)
}

#[test]
fn brightness_contrast_ranges_follow_mode() {
    let original = gray_buffer();
    for legacy in [false, true] {
        assert_eq!(apply_bc(0, 0, legacy).unwrap().data, original.data);
    }
    assert!(apply_bc(100, -100, true).is_ok());
    assert!(apply_bc(150, -50, false).is_ok());
    for (b, c, legacy) in [
        (101, 0, true),
        (0, -101, true),
        (151, 0, false),
        (0, -51, false),
        (0, 101, false),
    ] {
        assert!(apply_bc(b, c, legacy).is_err(), "{b}/{c} legacy={legacy}");
    }
    // Legacy contrast −100 flattens to the layer pivot shifted by brightness.
    let flat = apply_bc(-100, -100, true).unwrap();
    assert!(flat.data[..3 * 256].iter().all(|&v| v == 27));
}

#[test]
fn brightness_contrast_native_follows_8bit() {
    for (b, c, legacy) in [(75, 50, false), (-120, -30, false), (-28, 75, true)] {
        let eight = apply_bc(b, c, legacy).unwrap();
        let mut wide: Vec<u16> = (0..3 * 256u32).map(|i| ((i % 256) * 257) as u16).collect();
        wide.extend([65535; 256]);
        let mut samples = Samples::U16(wide.into());
        apply_native(
            &Adjustment::BrightnessContrast(params(b, c, legacy)),
            &mut samples,
            256,
            1,
            4,
        )
        .unwrap();
        let Samples::U16(out) = &samples else {
            unreachable!()
        };
        let out = out.as_slice();
        for (i, (&wide, &narrow)) in out.iter().zip(eight.data.iter()).take(256).enumerate() {
            let got = f64::from(wide) / 257.0;
            let want = f64::from(narrow);
            assert!(
                (got - want).abs() <= 1.0,
                "{b}/{c} legacy={legacy} at {i}: 16-bit {got}, 8-bit {want}"
            );
        }
    }
}

#[test]
fn table_sampling_matches_eval() {
    let curve = BcCurve::new(&params(-90, 40, false)).unwrap().unwrap();
    let table = curve.table(4096);
    for i in 0..=1000 {
        let u = f64::from(i) / 1000.0;
        assert!((sample_table(&table, u) - curve.eval(u)).abs() < 1e-3);
    }
}
