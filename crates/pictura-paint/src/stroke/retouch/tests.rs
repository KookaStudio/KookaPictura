use super::*;
use crate::fill_native::tests::{depth16_doc, depth32_doc};
use crate::spacing::SpacingMode;

fn edge<T: Copy>(left: T, right: T) -> Vec<T> {
    (0..64)
        .map(|i| if i % 8 < 4 { left } else { right })
        .collect()
}

fn run(doc: &mut Document, tool: Option<Focus>) -> Stroke {
    let cfg = StrokeConfig {
        diameter: 1,
        spacing: SpacingMode::Fixed(100),
        ..Default::default()
    };
    let mut stroke = match tool {
        Some(focus) => Stroke::begin_focus(
            doc,
            "0",
            cfg,
            FocusOptions {
                focus,
                strength: 1.0,
                protect_detail: false,
                ..Default::default()
            },
            None,
        ),
        None => Stroke::begin_smudge(
            doc,
            "0",
            cfg,
            SmudgeOptions {
                strength: 1.0,
                ..Default::default()
            },
            None,
        ),
    }
    .unwrap();
    let at = |x| StrokeSample {
        x,
        y: 4.5,
        pressure: 1.0,
    };
    if tool.is_none() {
        assert!(!stroke.sample(doc, at(3.5)));
    }
    assert!(stroke.sample(doc, at(4.5)));
    assert!(stroke.dirty().is_some());
    stroke
}

fn red(doc: &Document) -> &Samples {
    doc.authoritative_plane(&doc.layers[0], 0).unwrap()
}

#[test]
fn retouch_sub_byte_edge() {
    let values = edge(1024, 1104);
    let mut doc = depth16_doc(8, 8, values.clone(), values.clone(), values);
    let original = red(&doc).clone();
    for (tool, expected) in [
        (Some(Focus::Blur), 1084),
        (Some(Focus::Sharpen), 1124),
        (None, 1024),
    ] {
        let stroke = run(&mut doc, tool);
        let Samples::U16(plane) = red(&doc) else {
            panic!("expected u16")
        };
        assert_eq!(plane[36], expected);
        assert_eq!(doc.layers[0].channels()[0].data[36], 4);
        stroke.cancel(&mut doc);
        assert_eq!(red(&doc), &original);
    }
}

#[test]
fn retouch_signed_hdr_edge() {
    let values = edge(-2.0, 3.0);
    let mut doc = depth32_doc(8, 8, values.clone(), values.clone(), values);
    let original = red(&doc).clone();
    for (tool, expected) in [
        (Some(Focus::Blur), 1.75),
        (Some(Focus::Sharpen), 4.25),
        (None, -2.0),
    ] {
        let stroke = run(&mut doc, tool);
        let Samples::F32(plane) = red(&doc) else {
            panic!("expected f32")
        };
        assert_eq!(plane[36], expected);
        assert_eq!(
            doc.layers[0].channels()[0].data[36],
            Samples::narrow_f32(expected)
        );
        stroke.cancel(&mut doc);
        assert_eq!(red(&doc), &original);
        assert_eq!(doc.layers[0].channels()[0].data[36], 255);
    }
}

#[test]
fn retouch_samples_scene_colour() {
    let mut doc = depth32_doc(8, 8, vec![0.0; 64], vec![0.0; 64], vec![0.0; 64]);
    let cfg = StrokeConfig {
        diameter: 1,
        spacing: SpacingMode::Fixed(100),
        ..Default::default()
    };
    for smudge in [false, true] {
        let mut stroke = if smudge {
            Stroke::begin_smudge(&doc, "0", cfg, SmudgeOptions::default(), None)
        } else {
            Stroke::begin_focus(&doc, "0", cfg, FocusOptions::default(), None)
        }
        .unwrap();
        stroke.set_retouch_sampler(&doc, |_, rect| {
            let count = (rect.width() * rect.height()) as usize;
            Some((rect, vec![[5.0, 0.0, 0.0, 1.0]; count]))
        });
        let at = |x| StrokeSample {
            x,
            y: 4.5,
            pressure: 1.0,
        };
        if smudge {
            assert!(!stroke.sample(&mut doc, at(3.5)));
        }
        assert!(stroke.sample(&mut doc, at(4.5)));
        let Samples::F32(plane) = red(&doc) else {
            panic!("expected f32")
        };
        assert_eq!(plane[36], 2.5);
        stroke.cancel(&mut doc);
    }
}

#[test]
fn smudge_resamples_live_stack() {
    fn plane(doc: &Document, id: i16) -> &Plane<f32> {
        let Samples::F32(data) = doc.authoritative_plane(&doc.layers[0], id).unwrap() else {
            panic!("expected f32")
        };
        data
    }

    // A half-opaque red layer (4.0) over the edited target.
    fn scene(doc: &Document, rect: PsdRect) -> Option<(PsdRect, Vec<Pixel>)> {
        let mut pixels = Vec::new();
        for y in rect.top..rect.bottom {
            for x in rect.left..rect.right {
                let i = (y * 8 + x) as usize;
                let below = 0.5 * plane(doc, -1)[i];
                let alpha = 0.5 + below;
                let red = (2.0 + below * plane(doc, 0)[i]) / alpha;
                pixels.push([red, 0.0, 0.0, alpha]);
            }
        }
        Some((rect, pixels))
    }

    let mut doc = depth32_doc(8, 8, vec![0.0; 64], vec![0.0; 64], vec![0.0; 64]);
    let (channels, source) = doc.layers[0].channels_and_source_mut();
    channels.push(pictura_core::Channel {
        id: -1,
        data: vec![Samples::narrow_f32(0.5); 64].into(),
    });
    source
        .as_mut()
        .unwrap()
        .planes
        .insert(0, (-1, Samples::F32(vec![0.5; 64].into())));
    let cfg = StrokeConfig {
        diameter: 1,
        spacing: SpacingMode::Fixed(100),
        ..Default::default()
    };
    let options = SmudgeOptions {
        strength: 1.0,
        ..Default::default()
    };
    let mut stroke = Stroke::begin_smudge(&doc, "0", cfg, options, None).unwrap();
    stroke.set_retouch_sampler(&doc, scene);
    let at = |x| StrokeSample {
        x,
        y: 4.5,
        pressure: 1.0,
    };
    assert!(!stroke.sample(&mut doc, at(3.5)));
    assert!(stroke.sample(&mut doc, at(5.5)));
    assert_eq!(plane(&doc, 0)[36], 2.0 / 0.75);
    assert_eq!(plane(&doc, -1)[36], 0.75);
    assert_eq!(plane(&doc, 0)[37], 3.0 / 0.875);
    assert_eq!(plane(&doc, -1)[37], 0.875);
    stroke.cancel(&mut doc);
    for i in [36, 37] {
        assert_eq!(plane(&doc, 0)[i], 0.0);
        assert_eq!(plane(&doc, -1)[i], 0.5);
        assert_eq!(doc.layers[0].channels()[0].data[i], 0);
        assert_eq!(
            doc.layers[0].channels()[3].data[i],
            Samples::narrow_f32(0.5)
        );
    }
}

#[test]
fn retouch_rejects_malformed_authoritative_plane_before_writing() {
    let mut doc = depth32_doc(8, 8, vec![0.0; 64], vec![0.0; 64], vec![0.0; 64]);
    // The compositor takes the first match. A valid duplicate cannot repair it.
    doc.layers[0]
        .source_channels
        .as_mut()
        .unwrap()
        .planes
        .insert(0, (0, Samples::F32(vec![0.0; 1].into())));
    let result = Stroke::begin_focus(
        &doc,
        "0",
        StrokeConfig::default(),
        FocusOptions::default(),
        None,
    );
    assert!(matches!(result, Err(PaintError::UnsupportedDepth)));
}
