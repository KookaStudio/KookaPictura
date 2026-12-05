use super::*;
use crate::fonts::face_for;
use crate::type_path::layout_path;
use pictura_core::{BitDepth, ColorMode, Document, DynamicPosition};

fn bounds(subpath: &Subpath) -> (f64, f64, f64, f64) {
    let points = subpath.flatten(0.1);
    let mut b = (f64::MAX, f64::MAX, f64::MIN, f64::MIN);
    for (x, y) in points {
        b = (b.0.min(x), b.1.min(y), b.2.max(x), b.3.max(y));
    }
    b
}

fn dynamic(shape: DynamicShape, position: DynamicPosition, reverse: bool) -> DynamicText {
    DynamicText {
        shape,
        position,
        reverse,
    }
}

fn point(text: &str) -> TypeSpec {
    let mut spec = TypeSpec::new(text, "Liberation Sans", 32.0);
    spec.origin = (100.0, 150.0);
    spec.character.fill_color = [1.0, 0.0, 0.0, 0.0];
    spec
}

/// `text` dynamic On Path on a horizontal line from (0, 100) to (400, 100).
fn on_line(text: &str, position: DynamicPosition, reverse: bool) -> TypeSpec {
    let mut spec = point(text);
    let corner = |anchor| PathPoint {
        anchor,
        in_handle: None,
        out_handle: None,
        smooth: false,
    };
    spec.path = Some(TextPath {
        kind: TextPathKind::OnPath,
        subpath: Subpath {
            operation: Default::default(),
            points: vec![corner((0.0, 100.0)), corner((400.0, 100.0))],
            closed: false,
        },
        start: 0.0,
        end: None,
        flip: false,
        dynamic: Some(dynamic(DynamicShape::Path, position, reverse)),
    });
    spec
}

#[test]
fn dynamic_preset_paths() {
    let circle = preset_subpath(DynamicShape::Circle, (100.0, 100.0), 200.0).unwrap();
    assert!(circle.closed);
    let (l, t, r, b) = bounds(&circle);
    assert!((r - l - 200.0).abs() < 0.5 && (b - t - 200.0).abs() < 0.5);
    let first = circle.points[0].anchor;
    assert!((first.0 - 0.0).abs() < 1e-9 && (first.1 - 100.0).abs() < 1e-9);

    let arch = preset_subpath(DynamicShape::Arch, (100.0, 100.0), 200.0).unwrap();
    assert!(!arch.closed);
    let (l, t, r, b) = bounds(&arch);
    assert!((r - l - 200.0).abs() < 0.5 && (b - t - 100.0).abs() < 0.5);
    let (start, end) = (arch.points[0].anchor, arch.points.last().unwrap().anchor);
    assert!((start.1 - b).abs() < 1e-6 && (end.1 - b).abs() < 1e-6);
    assert!(start.0 < end.0);

    let bow = preset_subpath(DynamicShape::Bow, (100.0, 100.0), 200.0).unwrap();
    assert!(!bow.closed);
    let (l, t, r, b) = bounds(&bow);
    assert!((r - l - 200.0).abs() < 0.5);
    assert!((b - t - 200.0 / 6.0).abs() < 1.0, "bow height {}", b - t);

    assert!(preset_subpath(DynamicShape::Path, (0.0, 0.0), 200.0).is_none());
}

#[test]
fn dynamic_fit_fills_path() {
    let short = on_line("Hi", DynamicPosition::Above, false);
    let long = on_line(
        "A much longer sentence set along the same line",
        DynamicPosition::Above,
        false,
    );
    for spec in [&short, &long] {
        let layout = layout_path(spec).expect("lays out");
        assert!(!layout.overflow);
        assert!(
            (layout.advance - 400.0).abs() < 4.0,
            "advance {}",
            layout.advance
        );
    }
    let short_size = fit_dynamic(&short).character.size;
    let long_size = fit_dynamic(&long).character.size;
    assert!(long_size < short_size, "{long_size} !< {short_size}");
}

#[test]
fn dynamic_position_offsets() {
    let pen = |position| {
        let spec = on_line("Offset", position, false);
        layout_path(&spec).unwrap().glyphs[0].y
    };
    let fitted = fit_dynamic(&on_line("Offset", DynamicPosition::Above, false)).into_owned();
    let face = face_for("Liberation Sans", &fitted.character.font_style).unwrap();
    let size = fitted.character.size as f32;
    let (ascent, descent) = (f64::from(face.ascent(size)), f64::from(face.descent(size)));
    let above = pen(DynamicPosition::Above);
    let center = pen(DynamicPosition::Center);
    let below = pen(DynamicPosition::Below);
    assert!((center - above - (ascent - descent) / 2.0).abs() < 1e-6);
    assert!((below - above - ascent).abs() < 1e-6);
}

#[test]
fn dynamic_reverse_flips_direction() {
    let forward = layout_path(&on_line("Turn", DynamicPosition::Above, false)).unwrap();
    let reversed = layout_path(&on_line("Turn", DynamicPosition::Above, true)).unwrap();
    assert!(forward.glyphs.windows(2).all(|w| w[1].x > w[0].x));
    assert!(reversed.glyphs.windows(2).all(|w| w[1].x < w[0].x));
    let turn =
        (reversed.glyphs[0].angle - forward.glyphs[0].angle).rem_euclid(std::f64::consts::TAU);
    assert!((turn - std::f64::consts::PI).abs() < 1e-6, "turn {turn}");
}

#[test]
fn dynamic_transform_refits() {
    let mut doc = Document::new(600, 400, ColorMode::Rgb, BitDepth::Eight);
    let arch = apply_dynamic(
        &point("Arching words"),
        Some(dynamic(DynamicShape::Arch, DynamicPosition::Above, false)),
    )
    .expect("applies");
    let path = crate::add_type_layer(&mut doc, "", &arch);
    let before = crate::type_layer_spec(crate::resolve_path(&doc, &path).unwrap()).unwrap();
    let before_width = {
        let (l, _, r, _) = bounds(&before.path.as_ref().unwrap().subpath);
        r - l
    };
    assert_eq!(
        crate::type_layer::transform_type_layer(&mut doc, &path, [2.0, 0.0, 0.0, 1.0, 0.0, 0.0]),
        Some(true)
    );
    let after = crate::type_layer_spec(crate::resolve_path(&doc, &path).unwrap()).unwrap();
    let text_path = after.path.as_ref().unwrap();
    assert_eq!(text_path.dynamic.map(|d| d.shape), Some(DynamicShape::Arch));
    let (l, _, r, _) = bounds(&text_path.subpath);
    assert!(((r - l) / before_width - 2.0).abs() < 0.01);
    let fit = fit_dynamic(&after).character.size;
    assert!((after.character.size - fit).abs() < 0.01);
    let scaled = before.character.size * 2.0_f64.sqrt();
    assert!(
        ((after.character.size - scaled) / scaled).abs() > 0.03,
        "{} vs the √2 scale {scaled}",
        after.character.size
    );
}

#[test]
fn dynamic_survives_save_and_open() {
    let mut doc = Document::new(400, 300, ColorMode::Rgb, BitDepth::Eight);
    let settings = dynamic(DynamicShape::Circle, DynamicPosition::Below, true);
    let circle = apply_dynamic(&point("All the way round"), Some(settings)).expect("applies");
    let fitted = fit_dynamic(&circle).character.size;
    let path = crate::add_type_layer(&mut doc, "", &circle);
    assert!(!path.is_empty());
    let bytes = pictura_codec::write_psd(&doc).expect("writes");
    let back = pictura_codec::read_psd(&bytes).expect("reads");
    let reopened = crate::type_layer_spec(crate::resolve_path(&back, &path).unwrap()).unwrap();
    let text_path = reopened.path.as_ref().expect("path");
    assert_eq!(text_path.kind, TextPathKind::OnPath);
    assert_eq!(text_path.dynamic, Some(settings));
    assert!(text_path.subpath.closed);
    assert!((reopened.character.size - fitted).abs() < 0.01);
}

#[test]
fn dynamic_switching_keeps_the_frame() {
    let width = |spec: &TypeSpec| {
        let (l, _, r, _) = bounds(&spec.path.as_ref().unwrap().subpath);
        r - l
    };
    let shape = |s| Some(dynamic(s, DynamicPosition::Above, false));
    let circle = apply_dynamic(&point("Dynamic Text"), shape(DynamicShape::Circle)).unwrap();
    let start = width(&circle);
    let mut spec = circle;
    for next in [
        None,
        shape(DynamicShape::Circle),
        shape(DynamicShape::Arch),
        None,
        shape(DynamicShape::Bow),
        shape(DynamicShape::Circle),
    ] {
        spec = apply_dynamic(&spec, next).unwrap();
        assert!(
            (width(&spec) - start).abs() < 0.5,
            "{next:?} changed the frame from {start} to {}",
            width(&spec)
        );
    }
}

#[test]
fn dynamic_fit_spans_markers() {
    let mut whole = on_line("Between the markers", DynamicPosition::Above, false);
    whole.path.as_mut().unwrap().subpath.points[1].anchor = (300.0, 100.0);
    let mut marked = whole.clone();
    let path = marked.path.as_mut().unwrap();
    path.start = 50.0;
    path.end = Some(150.0);
    let whole = fit_dynamic(&whole).into_owned();
    let marked = fit_dynamic(&marked).into_owned();
    let layout = layout_path(&marked).expect("lays out");
    assert!(
        (layout.advance - 100.0).abs() < 1.0,
        "advance {}",
        layout.advance
    );
    assert!(!layout.overflow);
    let ratio = marked.character.size / whole.character.size;
    assert!((ratio - 1.0 / 3.0).abs() < 0.02, "size ratio {ratio}");
}
