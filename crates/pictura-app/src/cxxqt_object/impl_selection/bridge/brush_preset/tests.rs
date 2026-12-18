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

fn parse_named(bytes: &[u8], name: &str) -> Brush {
    let mut library = decode(Kind::Brushes, Format::Native, bytes)
        .unwrap()
        .library;
    let preset = library.entries.pop().unwrap();
    assert_eq!(preset.name, name);
    let Payload::Brush(tip) = preset.payload else {
        panic!("sampled tip")
    };
    tip
}

fn parse(bytes: &[u8]) -> Brush {
    parse_named(bytes, "Sample")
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

#[test]
fn blank_selection_is_refused() {
    let rect = PsdRect {
        top: 0,
        left: 0,
        bottom: 4,
        right: 8,
    };
    let white = Document::from_rgba("white", 8, 4, &[255; 8 * 4 * 4]);
    let selection = Selection::rect(8, 4, 0, 0, 8, 4);
    assert!(capture(&white, &selection, Some("0"), rect, "Blank").is_empty());

    let clear = Document::from_rgba("clear", 8, 4, &[0; 8 * 4 * 4]);
    assert!(capture(&clear, &selection, Some("0"), rect, "Clear").is_empty());
}

#[test]
fn offset_tiled_selection_captures_its_own_region() {
    const W: u32 = 620;
    const H: u32 = 420;
    const LEFT: i32 = 250;
    const TOP: i32 = 210;
    const RIGHT: i32 = 310;
    const BOTTOM: i32 = 390;
    const MARK: (u32, u32, u32, u32) = (256, 250, 276, 270);

    let mut rgba = vec![255u8; (W * H * 4) as usize];
    for y in MARK.1..MARK.3 {
        for x in MARK.0..MARK.2 {
            let at = ((y * W + x) * 4) as usize;
            rgba[at..at + 4].copy_from_slice(&[0, 0, 0, 255]);
        }
    }
    let doc = Document::from_rgba("offset", W, H, &rgba);
    let selection = Selection::rect(W, H, LEFT, TOP, RIGHT - LEFT, BOTTOM - TOP);
    let rect = PsdRect {
        top: TOP,
        left: LEFT,
        bottom: BOTTOM,
        right: RIGHT,
    };
    let bytes = capture(&doc, &selection, Some("0"), rect, "Offset");
    let tip = parse_named(&bytes, "Offset");
    assert_eq!((tip.width, tip.height), (60, 180));
    let mut expected = vec![0u8; 60 * 180];
    for y in MARK.1..MARK.3 {
        for x in MARK.0..MARK.2 {
            expected[((y as i32 - TOP) as usize) * 60 + (x as i32 - LEFT) as usize] = 255;
        }
    }
    assert_eq!(tip.coverage, expected);
}
