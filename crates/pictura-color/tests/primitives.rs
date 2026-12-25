use pictura_color::{cylindrical::*, model::*, rec601};

#[test]
fn lab_reference_white_round_trips() {
    let red = [1.0, 0.0, 0.0];
    for (white, expected) in [
        (LabWhite::D50, [54.0, 81.0, 70.0]),
        (LabWhite::D65, [53.0, 80.0, 67.0]),
    ] {
        let lab = srgb_unit_to_lab_with_white(red, white);
        assert_eq!(lab.map(f64::round), expected);
        if white == LabWhite::D50 {
            assert_eq!(lab, srgb_unit_to_lab(red));
        }
        let back = lab_to_srgb_unit_with_white(lab, white);
        for (a, b) in back.into_iter().zip(red) {
            assert!((a - b).abs() <= 1.0 / 255.0);
        }
    }
}

#[test]
fn cylindrical_models_preserve_rgb() {
    for h in [-60.0, 300.0, 660.0] {
        assert_eq!(hsv_to_rgb8(h, 1.0, 1.0), (255, 0, 255));
    }
    for rgb in [[255, 0, 255], [128; 3], [255, 0, 1], [128, 128, 129]] {
        let [r, g, b] = rgb.map(|c| f64::from(c) / 255.0);
        let (h, s, l) = rgb_to_hsl(r, g, b);
        let (hf, sf, lf) = rgb8_to_hsl(rgb);
        assert!((h - f64::from(hf)).abs() < 0.0001);
        assert!((s - f64::from(sf)).abs() < 0.0001);
        assert!((l - f64::from(lf)).abs() < 0.0001);
        let (r, g, b) = hsl_to_rgb(h, s, l);
        assert_eq!([r, g, b].map(|c| (c * 255.0).round() as u8), rgb);
        let (hue, sat, v) = rgb8_to_hsv(rgb);
        let (r, g, b) = hsv_to_rgb8(hue, sat, v);
        assert_eq!([r, g, b], rgb);
        if rgb == [255, 0, 255] {
            assert_eq!((h, l, hue, v), (300.0, 0.5, 300.0, 1.0));
        } else if rgb == [128; 3] {
            assert_eq!((h, s, hue, sat), (0.0, 0.0, 0.0, 0.0));
        }
    }
}

#[test]
fn rec601_preserves_sample_scale() {
    assert_eq!(rec601::luma_milli(255, 0, 0), 76245);
    assert!((rec601::luma_rgb8(255, 0, 0) - 76.245).abs() < 1e-5);
    for (rgb, y) in [
        ([1.0, 0.0, 0.0], 0.299),
        ([0.0, 1.0, 0.0], 0.587),
        ([0.0, 0.0, 1.0], 0.114),
        ([0.5; 3], 0.5),
    ] {
        for scale in [1.0, 255.0] {
            let [r, g, b] = rgb.map(|c| c * scale);
            assert!((rec601::luma(r, g, b) - y * scale).abs() < 1e-10);
            assert!(
                (rec601::luma_f32(r as f32, g as f32, b as f32) - (y * scale) as f32).abs() < 2e-5
            );
        }
    }
}
