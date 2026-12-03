use super::*;
use pictura_codec::preset_library::{decode, Format};
use pictura_core::LayerMask;
use pictura_paint::{stroke::SampledTip, Stroke, StrokeConfig, StrokeSample};

fn strip() -> (Document, Selection, PsdRect) {
    let doc = Document::from_rgba(
        "subject",
        4,
        1,
        &[
            0, 0, 0, 255, 128, 128, 128, 255, 0, 0, 0, 0, 255, 255, 255, 255,
        ],
    );
    let selection = Selection {
        width: 4,
        height: 1,
        data: vec![255, 128, 255, 255].into(),
    };
    let rect = PsdRect {
        top: 0,
        left: 0,
        bottom: 1,
        right: 4,
    };
    (doc, selection, rect)
}

fn parse(bytes: &[u8]) -> Brush {
    let mut library = decode(Kind::Brushes, Format::Native, bytes)
        .unwrap()
        .library;
    let preset = library.entries.pop().unwrap();
    assert_eq!(preset.name, "Sample");
    let Payload::Brush(tip) = preset.payload else {
        panic!("sampled tip")
    };
    tip
}

#[test]
fn define_brush_keeps_feather_and_ignores_layer_mask() {
    let (mut doc, selection, rect) = strip();
    let unmasked = capture(&doc, &selection, Some("0"), rect, "Sample");
    doc.layers[0].mask = Some(LayerMask {
        rect,
        data: Some(vec![0; 4].into()),
        default_color: 0,
        ..Default::default()
    });
    assert_eq!(
        capture(&doc, &selection, Some("0"), rect, "Sample"),
        unmasked
    );
    assert!(!doc.layers[0].mask.as_ref().unwrap().disabled);
    let tip = parse(&unmasked);
    assert_eq!((tip.width, tip.height), (4, 1));
    assert_eq!(tip.coverage, [255, 64, 0, 0]);
}

#[test]
fn authored_brush_roundtrips_and_stamps() {
    let (doc, selection, rect) = strip();
    let bytes = capture(&doc, &selection, Some("0"), rect, "Sample");
    let library = decode(Kind::Brushes, Format::Native, &bytes)
        .unwrap()
        .library;
    let tip = parse(&encode_native(&library).unwrap());
    let mut destination = Document::from_rgba("destination", 12, 12, &[0; 12 * 12 * 4]);
    let cfg = StrokeConfig {
        diameter: 4,
        hardness: 0,
        ..Default::default()
    };
    let mut stroke = Stroke::begin_at(&destination, "0", cfg).unwrap();
    stroke.set_sampled_tip(SampledTip::new(tip.width, tip.height, tip.coverage).unwrap());
    assert!(stroke.sample(
        &mut destination,
        StrokeSample {
            x: 6.0,
            y: 5.5,
            pressure: 1.0
        }
    ));
    assert!(stroke.finish().is_some());
    let alpha = destination.layers[0]
        .channels()
        .iter()
        .find(|c| c.id == -1)
        .unwrap()
        .data
        .as_slice();
    assert_eq!(&alpha[5 * 12 + 4..5 * 12 + 8], &[255, 64, 0, 0]);
}
