//! The Light adjustment (#1517): ranges, identity, the Pictura Raw kernel it
//! shares, tone direction, alpha, and native depth.

use pictura_adjust::{apply, apply_native, render_pictura_raw, Adjustment, LightParams};
use pictura_core::{CrsSettings, PicturaRawSettings, PixelBuffer, Samples};

fn light(p: LightParams) -> Adjustment {
    Adjustment::Light(p)
}

/// A planar buffer of varied colours, `w × h`, with an optional alpha plane.
fn varied(w: u32, h: u32, channels: u8) -> PixelBuffer {
    let mut buf = PixelBuffer::new(w, h, channels);
    let n = (w * h) as usize;
    for i in 0..n {
        buf.data[i] = (i * 37 % 256) as u8;
        buf.data[n + i] = (i * 91 % 256) as u8;
        buf.data[2 * n + i] = (255 - i * 13 % 256) as u8;
        if channels == 4 {
            buf.data[3 * n + i] = (i * 53 % 256) as u8;
        }
    }
    buf
}

fn grey_ramp() -> PixelBuffer {
    let mut buf = PixelBuffer::new(256, 1, 3);
    for i in 0..256 {
        for c in 0..3 {
            buf.data[c * 256 + i] = i as u8;
        }
    }
    buf
}

fn sample() -> LightParams {
    LightParams {
        exposure: 0.75,
        contrast: 30.0,
        highlights: -40.0,
        shadows: 35.0,
        whites: 12.0,
        blacks: -18.0,
    }
}

#[test]
fn light_rejects_out_of_range() {
    let bad = [
        LightParams {
            exposure: 5.5,
            ..Default::default()
        },
        LightParams {
            exposure: f64::NAN,
            ..Default::default()
        },
    ]
    .into_iter()
    .chain((1..6).flat_map(|i| {
        [101.0, -101.0].map(|v| {
            let mut values = [0.0; 6];
            values[i] = v;
            LightParams::from_values(values)
        })
    }));
    for p in bad {
        let mut buf = varied(4, 4, 3);
        let before = buf.data.to_vec();
        let err = apply(&light(p), &mut buf);
        assert!(
            matches!(err, Err(pictura_adjust::AdjustError::InvalidParams(_))),
            "{p:?}"
        );
        assert_eq!(
            buf.data.to_vec(),
            before,
            "{p:?} leaves the buffer unchanged"
        );
    }
}

#[test]
fn light_neutral_is_identity() {
    let neutral = light(LightParams::default());
    let mut buf = varied(8, 4, 4);
    let before = buf.data.to_vec();
    apply(&neutral, &mut buf).unwrap();
    assert_eq!(buf.data.to_vec(), before);

    let u16s: Vec<u16> = (0..96).map(|i| (i * 683 % 65536) as u16).collect();
    let mut store = Samples::U16(u16s.clone().into());
    apply_native(&neutral, &mut store, 8, 4, 3).unwrap();
    assert_eq!(store, Samples::U16(u16s.into()));

    // Out-of-unit 32-bit values survive too: identity never touches the store.
    let f32s: Vec<f32> = (0..96).map(|i| i as f32 / 40.0 - 0.5).collect();
    let mut store = Samples::F32(f32s.clone().into());
    apply_native(&neutral, &mut store, 8, 4, 3).unwrap();
    assert_eq!(store, Samples::F32(f32s.into()));
}

#[test]
fn light_matches_pictura_raw_basic() {
    for p in [
        sample(),
        LightParams {
            exposure: -1.3,
            ..Default::default()
        },
        LightParams {
            contrast: -60.0,
            blacks: 70.0,
            ..Default::default()
        },
    ] {
        let input = varied(16, 16, 3);
        let mut direct = input.clone();
        apply(&light(p), &mut direct).unwrap();
        let settings = PicturaRawSettings {
            basic: CrsSettings {
                exposure: Some(p.exposure),
                contrast: Some(p.contrast),
                highlights: Some(p.highlights),
                shadows: Some(p.shadows),
                whites: Some(p.whites),
                blacks: Some(p.blacks),
                ..Default::default()
            },
            ..Default::default()
        };
        let raw = render_pictura_raw(&input, &settings).unwrap();
        assert_eq!(direct.data.to_vec(), raw.data.to_vec(), "{p:?}");
    }
}

fn mean(buf: &PixelBuffer) -> f64 {
    buf.data[..256].iter().map(|&v| f64::from(v)).sum::<f64>() / 256.0
}

#[test]
fn light_controls_move_tone() {
    let base = grey_ramp();
    let run = |p: LightParams| {
        let mut buf = base.clone();
        apply(&light(p), &mut buf).unwrap();
        buf
    };
    let base_mean = mean(&base);
    for i in [0usize, 2, 3, 4, 5] {
        let step = if i == 0 { 1.0 } else { 50.0 };
        let mut up = [0.0; 6];
        up[i] = step;
        let mut down = [0.0; 6];
        down[i] = -step;
        let raised = mean(&run(LightParams::from_values(up)));
        let lowered = mean(&run(LightParams::from_values(down)));
        assert!(
            raised > base_mean,
            "control {i} raises: {raised} > {base_mean}"
        );
        assert!(
            lowered < base_mean,
            "control {i} lowers: {lowered} < {base_mean}"
        );
    }
    let spread = |buf: &PixelBuffer| f64::from(buf.data[191]) - f64::from(buf.data[64]);
    let base_spread = spread(&base);
    let wider = spread(&run(LightParams {
        contrast: 50.0,
        ..Default::default()
    }));
    let narrower = spread(&run(LightParams {
        contrast: -50.0,
        ..Default::default()
    }));
    assert!(wider > base_spread, "{wider} > {base_spread}");
    assert!(narrower < base_spread, "{narrower} < {base_spread}");
}

#[test]
fn light_keeps_alpha() {
    let mut buf = varied(8, 8, 4);
    let n = 64;
    let alpha = buf.data[3 * n..].to_vec();
    let colour = buf.data[..3 * n].to_vec();
    apply(&light(sample()), &mut buf).unwrap();
    assert_eq!(buf.data[3 * n..].to_vec(), alpha);
    assert_ne!(
        buf.data[..3 * n].to_vec(),
        colour,
        "the colour planes changed"
    );
}

#[test]
fn light_native_depths_agree() {
    let (w, h) = (16usize, 8usize);
    let input = varied(w as u32, h as u32, 3);
    let mut eight = input.clone();
    apply(&light(sample()), &mut eight).unwrap();

    let wide: Vec<u16> = input.data.iter().map(|&v| u16::from(v) * 257).collect();
    let mut sixteen = Samples::U16(wide.into());
    apply_native(&light(sample()), &mut sixteen, w, h, 3).unwrap();
    let Samples::U16(sixteen) = &sixteen else {
        panic!("16-bit store")
    };

    let float: Vec<f32> = input.data.iter().map(|&v| f32::from(v) / 255.0).collect();
    let mut thirty_two = Samples::F32(float.into());
    apply_native(&light(sample()), &mut thirty_two, w, h, 3).unwrap();
    let Samples::F32(thirty_two) = &thirty_two else {
        panic!("32-bit store")
    };

    for (i, &e) in eight.data.iter().enumerate() {
        let s = (f64::from(sixteen[i]) / 257.0).round();
        let f = (f64::from(thirty_two[i]) * 255.0).round();
        assert!(
            (s - f64::from(e)).abs() <= 1.0,
            "16-bit sample {i}: {s} vs {e}"
        );
        assert!(
            (f - f64::from(e)).abs() <= 1.0,
            "32-bit sample {i}: {f} vs {e}"
        );
    }
}
