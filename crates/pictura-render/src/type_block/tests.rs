use super::*;
use pictura_core::path::{PathPoint, Subpath};
use pictura_core::{BitDepth, ColorMode, Document, DynamicBlock, TextPath, TextPathKind};

const SENTENCE: &str = "The quick brown fox jumps over the lazy dog";

fn boxed(text: &str, width: f64, height: f64) -> TypeSpec {
    let mut spec = TypeSpec::new(text, "Liberation Sans", 24.0);
    spec.origin = (50.0, 40.0);
    spec.box_bounds = Some([0.0, 0.0, width, height]);
    spec.character.fill_color = [0.0, 0.0, 0.0, 1.0];
    spec.block = Some(DynamicBlock::default());
    spec
}

fn sizes(layout: &BlockLayout) -> Vec<f64> {
    layout.lines.iter().map(|l| l.size).collect()
}

fn stack(layout: &BlockLayout) -> f64 {
    layout.lines.last().unwrap().bottom - layout.lines[0].top
}

#[test]
fn block_lines_fill_the_box() {
    let layout = layout(&boxed("Big bold words fill the box", 300.0, 300.0)).expect("lays out");
    let widest = layout.lines.iter().map(|l| l.width).fold(0.0, f64::max);
    assert!(widest <= 300.0 + 1e-6, "{widest}");
    for line in &layout.lines {
        assert!((line.width - widest).abs() <= widest * 0.01, "{line:?}");
    }
    let height = stack(&layout);
    assert!(height <= 300.0 + 1e-6, "{height}");
    assert!(
        widest >= 297.0 || height >= 297.0,
        "fills a dimension: {widest} x {height}"
    );
    let all = sizes(&layout);
    assert!(all.len() > 1);
    let (lo, hi) = (
        all.iter().copied().fold(f64::MAX, f64::min),
        all.iter().copied().fold(0.0, f64::max),
    );
    assert!(hi > lo * 1.01, "line sizes differ: {all:?}");
}

#[test]
fn block_keeps_hard_breaks() {
    let layout = layout(&boxed("One\rTwo", 1000.0, 100.0)).expect("lays out");
    assert_eq!(layout.lines.len(), 2);
    assert_eq!(layout.lines[0].words, (0, 0));
    assert_eq!(layout.lines[1].words, (1, 1));
}

#[test]
fn block_box_resize_refits() {
    let base = layout(&boxed(SENTENCE, 200.0, 200.0)).unwrap();
    let double = layout(&boxed(SENTENCE, 400.0, 400.0)).unwrap();
    let narrow = layout(&boxed(SENTENCE, 100.0, 400.0)).unwrap();
    assert_eq!(base.lines.len(), double.lines.len());
    for (a, b) in base.lines.iter().zip(&double.lines) {
        assert_eq!(a.words, b.words);
        assert!((b.size - 2.0 * a.size).abs() < 1e-6 * b.size, "{a:?} {b:?}");
    }
    assert!(
        narrow.lines.len() > base.lines.len(),
        "{} vs {}",
        narrow.lines.len(),
        base.lines.len()
    );
}

#[test]
fn block_text_edit_refits() {
    let short = layout(&boxed("Hello world", 300.0, 200.0)).unwrap();
    let long = layout(&boxed("Hello world and everyone in it", 300.0, 200.0)).unwrap();
    assert!(long.smallest().unwrap() < short.smallest().unwrap());
}

#[test]
fn block_gaps_space_words_and_lines() {
    let mut words = boxed("Ab Cd", 2000.0, 100.0);
    words.block = Some(DynamicBlock::new(50.0, 0.0));
    let layout = layout(&words).unwrap();
    assert_eq!(layout.lines.len(), 1);
    let size = layout.lines[0].size;
    let g = &layout.glyphs;
    let first = f64::from(g[0].glyph.advance + g[1].glyph.advance) / REF * size;
    let expected = g[0].u + first + 0.5 * size;
    assert!((g[2].u - expected).abs() < 1e-6, "{} vs {expected}", g[2].u);

    let mut lines = boxed("Ab\rCd", 200.0, 1000.0);
    lines.block = Some(DynamicBlock::new(25.0, 20.0));
    let layout = super::layout(&lines).unwrap();
    assert_eq!(layout.lines.len(), 2);
    let gap = layout.lines[1].top - layout.lines[0].bottom;
    assert!((gap - 0.2 * layout.lines[1].size).abs() < 1e-6, "{gap}");
}

#[test]
fn block_apply_takes_the_layer_rect() {
    let mut point = TypeSpec::new("Block me", "Liberation Sans", 32.0);
    point.origin = (100.0, 150.0);
    let rect = crate::type_placement(&point).unwrap().rect;
    let applied = apply_block(&point, DynamicBlock::default()).expect("applies");
    assert!(is_block(&applied));
    assert_eq!(applied.origin, (f64::from(rect.left), f64::from(rect.top)));
    assert_eq!(
        applied.box_bounds,
        Some([0.0, 0.0, f64::from(rect.width()), f64::from(rect.height())])
    );

    let mut on_path = point.clone();
    let corner = |anchor| PathPoint {
        anchor,
        in_handle: None,
        out_handle: None,
        smooth: false,
    };
    on_path.path = Some(TextPath {
        kind: TextPathKind::OnPath,
        subpath: Subpath {
            operation: Default::default(),
            points: vec![corner((0.0, 100.0)), corner((400.0, 100.0))],
            closed: false,
        },
        start: 0.0,
        end: None,
        flip: false,
        dynamic: None,
    });
    let applied = apply_block(&on_path, DynamicBlock::default()).expect("applies");
    assert!(applied.path.is_none());
    assert!(is_block(&applied));

    let paragraph = boxed("Kept box", 180.0, 90.0);
    let applied = apply_block(
        &TypeSpec {
            block: None,
            ..paragraph.clone()
        },
        DynamicBlock::default(),
    )
    .unwrap();
    assert_eq!(applied.box_bounds, paragraph.box_bounds);
    assert_eq!(applied.origin, paragraph.origin);

    let mut vertical = point;
    vertical.vertical = true;
    assert!(apply_block(&vertical, DynamicBlock::default()).is_none());
}

#[test]
fn block_none_and_presets() {
    let block = apply_block(
        &boxed("Leave the block", 240.0, 160.0),
        DynamicBlock::default(),
    )
    .unwrap();
    let off = crate::apply_dynamic(&block, None).unwrap();
    assert_eq!(off.block, None);
    assert_eq!(off.box_bounds, block.box_bounds);
    assert!((off.character.size - block.character.size).abs() < 1e-9);

    let circle = crate::apply_dynamic(
        &block,
        Some(pictura_core::DynamicText {
            shape: pictura_core::DynamicShape::Circle,
            position: pictura_core::DynamicPosition::Above,
            reverse: false,
        }),
    )
    .unwrap();
    assert_eq!(circle.block, None);
    let path = circle.path.as_ref().expect("on-path");
    let points = path.subpath.flatten(0.1);
    let left = points.iter().map(|p| p.0).fold(f64::MAX, f64::min);
    let right = points.iter().map(|p| p.0).fold(f64::MIN, f64::max);
    // The preset takes the layer rect, one pixel wider than the box.
    assert!((right - left - 240.0).abs() <= 1.5, "{}", right - left);
}

#[test]
fn block_caret_and_outline() {
    let spec = boxed("First\rSecond", 300.0, 300.0);
    let stops = caret_stops(&spec);
    assert_eq!(stops.len(), "First\rSecond".encode_utf16().count() + 1);
    assert!(crate::type_caret_stops(&spec) == stops);
    assert!(stops[7][1] > stops[2][1], "the second paragraph sits lower");

    let layout = layout(&spec).unwrap();
    let paths = crate::type_outline::outline_paths(&spec).expect("outlines");
    let ys: Vec<f64> = paths
        .iter()
        .flat_map(|p| p.flatten(0.5))
        .map(|p| p.1)
        .collect();
    let span =
        ys.iter().copied().fold(f64::MIN, f64::max) - ys.iter().copied().fold(f64::MAX, f64::min);
    let baselines = layout.lines[1].baseline - layout.lines[0].baseline;
    assert!(span > baselines, "{span} spans {baselines}");
}

#[test]
fn block_transform_resizes_box() {
    let mut doc = Document::new(600, 400, ColorMode::Rgb, BitDepth::Eight);
    let spec = apply_block(
        &boxed("Stretch me wide", 200.0, 120.0),
        DynamicBlock::default(),
    )
    .unwrap();
    let path = crate::add_type_layer(&mut doc, "", &spec);
    assert!(!path.is_empty());
    assert_eq!(
        crate::type_layer::transform_type_layer(&mut doc, &path, [2.0, 0.0, 0.0, 1.0, -50.0, 0.0]),
        Some(true)
    );
    let after = crate::type_layer_spec(crate::resolve_path(&doc, &path).unwrap()).unwrap();
    assert_eq!(after.block, Some(DynamicBlock::default()));
    assert_eq!(after.matrix, TypeSpec::IDENTITY);
    let [l, _, r, _] = after.box_bounds.unwrap();
    assert!((r - l - 400.0).abs() < 1e-6, "{}", r - l);
}

#[test]
fn block_survives_save_and_open() {
    let mut doc = Document::new(600, 400, ColorMode::Rgb, BitDepth::Eight);
    let gaps = DynamicBlock::new(40.0, 15.0);
    let spec = apply_block(&boxed("Saved as a block", 260.0, 180.0), gaps).unwrap();
    let path = crate::add_type_layer(&mut doc, "", &spec);
    assert!(!path.is_empty());
    let bytes = pictura_codec::write_psd(&doc).expect("writes");
    let back = pictura_codec::read_psd(&bytes).expect("reads");
    let reopened = crate::type_layer_spec(crate::resolve_path(&back, &path).unwrap()).unwrap();
    assert_eq!(reopened.block, Some(gaps));
    assert_eq!(reopened.box_bounds, spec.box_bounds);
    assert!((reopened.character.size - spec.character.size).abs() < 0.01);
}
