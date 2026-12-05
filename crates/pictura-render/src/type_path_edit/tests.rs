use super::*;
use crate::type_path::layout_path;
use pictura_core::path::PathPoint;
use pictura_core::{BitDepth, ColorMode, Document, DynamicPosition, DynamicText};

fn corner(anchor: (f64, f64)) -> PathPoint {
    PathPoint {
        anchor,
        in_handle: None,
        out_handle: None,
        smooth: false,
    }
}

fn line(points: &[(f64, f64)]) -> Subpath {
    Subpath {
        operation: Default::default(),
        points: points.iter().copied().map(corner).collect(),
        closed: false,
    }
}

fn rect(left: f64, top: f64, w: f64, h: f64) -> Subpath {
    Subpath {
        operation: Default::default(),
        points: [
            (left, top),
            (left + w, top),
            (left + w, top + h),
            (left, top + h),
        ]
        .into_iter()
        .map(corner)
        .collect(),
        closed: true,
    }
}

fn typed(text: &str, kind: TextPathKind, subpath: Subpath, start: f64) -> TypeSpec {
    let mut spec = TypeSpec::new(text, "Liberation Sans", 20.0);
    spec.character.fill_color = [1.0, 0.0, 0.0, 0.0];
    spec.path = Some(TextPath {
        kind,
        subpath,
        start,
        end: None,
        flip: false,
        dynamic: None,
    });
    spec
}

fn text_path(spec: &TypeSpec) -> &TextPath {
    spec.path.as_ref().expect("path type")
}

fn near(a: (f64, f64), b: (f64, f64)) -> bool {
    (a.0 - b.0).abs() < 0.5 && (a.1 - b.1).abs() < 0.5
}

#[test]
fn type_path_edit_keeps_its_form() {
    let on_path = typed(
        "Form",
        TextPathKind::OnPath,
        line(&[(0.0, 100.0), (300.0, 100.0)]),
        0.0,
    );
    let two = [
        line(&[(0.0, 0.0), (10.0, 0.0)]),
        line(&[(0.0, 20.0), (10.0, 20.0)]),
    ];
    assert!(edit_type_path(&on_path, &two).is_none());
    assert!(edit_type_path(&on_path, &[line(&[(0.0, 0.0)])]).is_none());
    assert!(edit_type_path(&on_path, &[]).is_none());
    let area = typed(
        "Area",
        TextPathKind::Area,
        rect(0.0, 0.0, 200.0, 100.0),
        0.0,
    );
    let mut opened = rect(0.0, 0.0, 200.0, 100.0);
    opened.closed = false;
    assert!(edit_type_path(&area, &[opened]).is_none());
    let three = line(&[(0.0, 100.0), (150.0, 60.0), (300.0, 100.0)]);
    let edited = edit_type_path(&on_path, std::slice::from_ref(&three)).expect("accepted");
    assert_eq!(text_path(&edited).subpath, three);
}

#[test]
fn type_path_edit_refits_dynamic() {
    let settings = DynamicText {
        shape: DynamicShape::Arch,
        position: DynamicPosition::Center,
        reverse: true,
    };
    let mut point = TypeSpec::new("Stretch me", "Liberation Sans", 20.0);
    point.origin = (200.0, 200.0);
    let arch = crate::apply_dynamic(&point, Some(settings)).expect("arch");
    let mut longer = text_path(&arch).subpath.clone();
    let last = longer.points.last_mut().unwrap();
    last.anchor.0 += 200.0;
    if let Some(handle) = last.in_handle.as_mut() {
        handle.0 += 200.0;
    }
    let edited = edit_type_path(&arch, &[longer]).expect("accepted");
    let dynamic = text_path(&edited).dynamic.expect("still dynamic");
    assert_eq!(dynamic.shape, DynamicShape::Path);
    assert_eq!(dynamic.position, DynamicPosition::Center);
    assert!(dynamic.reverse);
    assert!(edited.character.size > arch.character.size);
    let refit = crate::type_dynamic::fit_dynamic(&edited);
    assert!((refit.character.size - edited.character.size).abs() < 1e-6);
}

#[test]
fn type_path_edit_reflows_area() {
    let text = "Area type reflows inside its frame when the frame narrows";
    let wide = typed(
        text,
        TextPathKind::Area,
        rect(10.0, 10.0, 300.0, 200.0),
        0.0,
    );
    let narrow = edit_type_path(&wide, &[rect(10.0, 10.0, 150.0, 200.0)]).expect("accepted");
    let lines = |spec: &TypeSpec| crate::type_baselines(spec).len();
    assert!(
        lines(&narrow) > lines(&wide),
        "{} vs {}",
        lines(&narrow),
        lines(&wide)
    );
    let width = |spec: &TypeSpec| crate::type_placement(spec).expect("placed").rect.width();
    assert!(width(&narrow) < width(&wide));
}

#[test]
fn path_layout_honours_end_marker() {
    let text = "Marker";
    let mut whole = typed(
        text,
        TextPathKind::OnPath,
        line(&[(0.0, 100.0), (300.0, 100.0)]),
        0.0,
    );
    let natural = layout_path(&whole).expect("lays out").advance;
    // Size the text so it fits the whole path but not half of it.
    whole.character.size *= 250.0 / natural;
    let layout = layout_path(&whole).expect("lays out");
    assert!(!layout.overflow);
    let mut half = whole.clone();
    half.path.as_mut().unwrap().end = Some(150.0);
    let layout = layout_path(&half).expect("lays out");
    assert!(layout.overflow);
    assert!(near(layout.end, (150.0, 100.0)), "end {:?}", layout.end);
    assert!(layout.glyphs.iter().all(|g| g.x < 150.0));
}

#[test]
fn type_path_markers_sit_on_the_path() {
    let spec = typed(
        "Markers",
        TextPathKind::OnPath,
        line(&[(0.0, 100.0), (300.0, 100.0)]),
        20.0,
    );
    let [start, end] = type_path_markers(&spec).expect("markers");
    assert!(near(start.point, (20.0, 100.0)));
    assert!(near(end.point, (300.0, 100.0)));
    assert!(near(start.up, (0.0, -1.0)), "up {:?}", start.up);
    let (moved, marker) =
        move_type_path_marker(&spec, TypePathMarker::Start, (400.0, 98.0), 4.0).expect("moves");
    assert_eq!(marker, TypePathMarker::Start);
    let path = text_path(&moved);
    assert!((path.start - 300.0).abs() < 0.5);
    let mut ended = spec.clone();
    ended.path.as_mut().unwrap().end = Some(200.0);
    let (moved, _) =
        move_type_path_marker(&ended, TypePathMarker::Start, (260.0, 98.0), 4.0).expect("moves");
    assert!((text_path(&moved).start - 200.0).abs() < 0.5);
    assert!(type_path_markers(&typed(
        "Area",
        TextPathKind::Area,
        rect(0.0, 0.0, 50.0, 50.0),
        0.0
    ))
    .is_none());
}

#[test]
fn flip_reverses_and_swaps_markers() {
    let mut spec = typed(
        "Flip",
        TextPathKind::OnPath,
        line(&[(0.0, 100.0), (300.0, 100.0)]),
        10.0,
    );
    spec.path.as_mut().unwrap().end = Some(150.0);
    let before = layout_path(&spec).expect("lays out");
    let flipped = flip_type_path(&spec).expect("flips");
    let path = text_path(&flipped);
    assert!(path.flip);
    let [start, end] = type_path_markers(&flipped).expect("markers");
    assert!(near(start.point, (150.0, 100.0)), "start {:?}", start.point);
    assert!(near(end.point, (10.0, 100.0)), "end {:?}", end.point);
    assert!(
        near(start.up, (0.0, 1.0)),
        "glyphs below the path: {:?}",
        start.up
    );
    let layout = layout_path(&flipped).expect("lays out");
    assert!(
        layout.glyphs[1].x < layout.glyphs[0].x,
        "reads right to left"
    );
    assert!((layout.glyphs[0].x - 150.0).abs() < 0.5);
    let back = flip_type_path(&flipped).expect("flips back");
    assert_eq!(text_path(&back), text_path(&spec));
    assert_eq!(layout_path(&back).expect("lays out"), before);

    let (dragged, marker) =
        move_type_path_marker(&spec, TypePathMarker::Start, (10.0, 130.0), 4.0).expect("drags");
    assert!(text_path(&dragged).flip, "dragged across the path");
    assert_eq!(marker, TypePathMarker::End);
}

#[test]
fn edited_type_path_survives_save_and_open() {
    let settings = DynamicText {
        shape: DynamicShape::Bow,
        position: DynamicPosition::Above,
        reverse: false,
    };
    let mut point = TypeSpec::new("Bow and flip", "Liberation Sans", 20.0);
    point.origin = (200.0, 150.0);
    point.character.fill_color = [1.0, 0.0, 0.0, 0.0];
    let bow = crate::apply_dynamic(&point, Some(settings)).expect("bow");
    let mut subpath = text_path(&bow).subpath.clone();
    subpath.points[0].anchor.1 -= 20.0;
    let edited = edit_type_path(&bow, &[subpath]).expect("edited");
    let flipped = flip_type_path(&edited).expect("flipped");
    let total = travel(text_path(&flipped)).flattened(FLATTEN).total;
    let mut marked = flipped.clone();
    marked.path.as_mut().unwrap().end = Some(total * 0.8);
    let marked = crate::type_dynamic::fit_dynamic(&marked).into_owned();

    let mut doc = Document::new(400, 300, ColorMode::Rgb, BitDepth::Eight);
    let layer = crate::add_type_layer(&mut doc, "", &marked);
    // Read back in memory first: the stored layer keeps the same reversal.
    let stored = crate::type_layer_spec(crate::resolve_path(&doc, &layer).unwrap()).unwrap();
    assert_eq!(text_path(&stored).flip, text_path(&marked).flip);
    assert_eq!(text_path(&stored).dynamic, text_path(&marked).dynamic);
    let bytes = pictura_codec::write_psd(&doc).expect("writes");
    let back = pictura_codec::read_psd(&bytes).expect("reads");
    let reopened = crate::type_layer_spec(crate::resolve_path(&back, &layer).unwrap()).unwrap();
    let path = text_path(&reopened);
    let want = text_path(&marked);
    for (got, want) in path.subpath.points.iter().zip(&want.subpath.points) {
        assert!(
            near(got.anchor, want.anchor),
            "{:?} vs {:?}",
            got.anchor,
            want.anchor
        );
    }
    let dynamic = path.dynamic.expect("dynamic");
    assert_eq!(dynamic.shape, DynamicShape::Path);
    assert!(dynamic.reverse);
    assert!(!path.flip);
    assert!((path.end.expect("end marker") - total * 0.8).abs() < 1.0);
    assert!((reopened.character.size - marked.character.size).abs() < 0.05);
}
