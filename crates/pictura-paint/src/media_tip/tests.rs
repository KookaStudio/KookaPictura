use super::*;
use crate::{Stroke, StrokeConfig, StrokeSample};
use pictura_core::Document;

fn blank(w: u32, h: u32) -> Document {
    Document::from_rgba("fixture", w, h, &vec![0; (4 * w * h) as usize])
}

#[test]
fn erodible_wear_advances_with_contact() {
    let run = |softness| {
        let mut doc = blank(240, 32);
        let cfg = StrokeConfig {
            diameter: 24,
            spacing: crate::spacing::SpacingMode::Fixed(100),
            media_tip: Some(MediaTip::Erodible(ErodibleTip {
                shape: ErodibleShape::Point,
                softness,
                wear: 0.0,
            })),
            ..Default::default()
        };
        let mut stroke = Stroke::begin_at(&doc, "0", cfg).unwrap();
        for x in (20..=212).step_by(24) {
            assert!(stroke.sample(
                &mut doc,
                StrokeSample {
                    x: x as f32,
                    y: 16.0,
                    pressure: 1.0
                }
            ));
        }
        let wear = stroke.erodible_wear().unwrap();
        let _ = stroke.finish();
        let alpha = doc.layers[0]
            .channels()
            .iter()
            .find(|c| c.id == -1)
            .unwrap();
        let mark = |x: usize| {
            alpha
                .data
                .as_slice()
                .chunks_exact(240)
                .map(|row| row[x - 10..x + 10].iter().filter(|&&a| a > 0).count())
                .sum::<usize>()
        };
        (wear, mark(20), mark(212))
    };
    let (soft, fresh, worn) = run(100);
    let (firm, _, _) = run(5);
    assert!(soft > firm && firm > 0.0);
    assert!(worn > fresh);
}

#[test]
fn spray_is_deterministic_and_pressure_sensitive() {
    let tip = AirbrushTip {
        distortion: 20,
        granularity: 60,
        spatter_size: 20,
        spatter_amount: 40,
    };
    let low = spray(tip, 0.2, 60, 42);
    let high = spray(tip, 0.8, 60, 42);
    let footprint = |mask: &[u8]| mask.iter().filter(|&&p| p > 0).count();
    assert!(footprint(&high[..]) > footprint(&low[..]));
    assert_eq!(high, spray(tip, 0.8, 60, 42));
    assert_ne!(high, spray(tip, 0.8, 60, 43));
    let spatter = AirbrushTip {
        spatter_size: 85,
        spatter_amount: 80,
        ..tip
    };
    assert_ne!(high, spray(spatter, 0.8, 60, 42));

    let mut doc = blank(50, 50);
    let cfg = StrokeConfig {
        diameter: 24,
        media_tip: Some(MediaTip::Airbrush(tip)),
        ..Default::default()
    };
    let mut stroke = Stroke::begin_at(&doc, "0", cfg).unwrap();
    assert!(stroke.sample(
        &mut doc,
        StrokeSample {
            x: 25.0,
            y: 25.0,
            pressure: 0.8
        }
    ));
    assert!(stroke.finish().is_some());
}
