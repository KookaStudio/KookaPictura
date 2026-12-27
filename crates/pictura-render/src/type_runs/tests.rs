use super::*;
use pictura_core::Document;

/// `pieces` of text, each at its own size, at a baseline origin of (100, 200).
fn mixed(pieces: &[(&str, f64)]) -> TypeSpec {
    let text: String = pieces.iter().map(|(text, _)| *text).collect();
    let mut spec = TypeSpec::new(text, "Liberation Sans", pieces[0].1);
    spec.origin = (100.0, 200.0);
    spec.runs = pieces
        .iter()
        .map(|(text, size)| CharacterRun {
            len: text.encode_utf16().count(),
            font: None,
            character: CharacterAttrs {
                size: *size,
                ..spec.character.clone()
            },
        })
        .collect();
    fit_type_runs(spec)
}

fn uniform(text: &str, size: f64) -> TypeSpec {
    let mut spec = TypeSpec::new(text, "Liberation Sans", size);
    spec.origin = (100.0, 200.0);
    spec
}

#[test]
fn mixed_line_uses_its_largest_run() {
    let spec = mixed(&[("one ", 24.0), ("two", 96.0), (" six\rnext", 24.0)]);
    let layout = layout(&spec).expect("lays out");
    let face = crate::fonts::face_for("Liberation Sans", "").unwrap();
    let [first, second] = &layout.lines[..] else {
        panic!("two lines");
    };
    assert!((first.ascent - face.ascent(96.0)).abs() < 1e-3);
    assert!((second.ascent - face.ascent(24.0)).abs() < 1e-3);
    assert!(
        first
            .glyphs
            .iter()
            .all(|g| (g.y - first.baseline).abs() < 1e-3),
        "one baseline"
    );
    assert!((first.baseline).abs() < 1.0, "the origin is the baseline");
    assert!(
        (second.baseline - first.baseline - 28.8).abs() < 1e-2,
        "its own leading"
    );
    // The other order: the line below is as far away as its big word needs.
    let spec = mixed(&[("one\rtwo ", 24.0), ("big", 96.0)]);
    let layout = super::layout(&spec).expect("lays out");
    let apart = layout.lines[1].baseline - layout.lines[0].baseline;
    assert!((apart - 115.2).abs() < 1e-2, "{apart}");
}

#[test]
fn mixed_text_wraps_by_run_widths() {
    let boxed = |spec: TypeSpec| TypeSpec {
        box_bounds: Some([0.0, 0.0, 200.0, 400.0]),
        ..spec
    };
    let lines = |spec: &TypeSpec| -> Vec<String> {
        let layout = layout(spec).expect("lays out");
        let text = |l: &Line| layout.chars[l.start..l.end].iter().map(|c| c.0).collect();
        layout.lines.iter().map(text).collect()
    };
    let small = boxed(mixed(&[("aaa ", 20.0), ("bbb", 21.0), (" ccc", 20.0)]));
    assert_eq!(lines(&small), ["aaa bbb ccc"]);
    let big = boxed(mixed(&[("aaa ", 20.0), ("bbb", 90.0), (" ccc", 20.0)]));
    assert_eq!(lines(&big), ["aaa bbb ", "ccc"]);
    let layout = super::layout(&big).unwrap();
    for line in &layout.lines {
        let end = line.stops[line.end - line.start - usize::from(line.soft)];
        assert!(line.stops[0] >= -1.0 && end <= 200.0, "{:?}", line.stops);
    }
    assert!(!crate::type_overflows(&big));
    let short = TypeSpec {
        box_bounds: Some([0.0, 0.0, 200.0, 105.0]),
        ..big.clone()
    };
    assert!(crate::type_overflows(&short));
    // Point type keeps the breaks, the styles and the place.
    let point = crate::type_to_point(&big).expect("converts");
    assert_eq!(point.text, "aaa bbb\rccc");
    let sizes: Vec<_> = point
        .runs
        .iter()
        .map(|r| (r.len, r.character.size))
        .collect();
    assert_eq!(sizes, [(4, 20.0), (3, 90.0), (4, 20.0)]);
    let baseline = |spec: &TypeSpec| crate::type_baselines(spec)[0];
    assert!((baseline(&point)[1] - baseline(&big)[1]).abs() < 1.0);
}

#[test]
fn mixed_caret_stops_match_the_pens() {
    let spec = mixed(&[("ab", 20.0), ("\u{1f600}c", 60.0), ("\rd", 20.0)]);
    let stops = crate::type_caret_stops(&spec);
    assert_eq!(stops.len(), spec.text.encode_utf16().count() + 1);
    let layout = layout(&spec).unwrap();
    let pen = |line: usize, k: usize| f64::from(layout.lines[line].glyphs[k].x) + 100.0;
    for (stop, pen) in [
        (0, pen(0, 0)),
        (1, pen(0, 1)),
        (2, pen(0, 2)),
        (4, pen(0, 3)),
        (6, pen(1, 0)),
    ] {
        assert!((stops[stop][0] - pen).abs() < 0.5, "stop {stop}: {stops:?}");
    }
    assert!(stops[..6].windows(2).all(|s| s[0][0] <= s[1][0]));
    assert!(stops[..6]
        .iter()
        .all(|s| s[1] == stops[0][1] && s[3] == stops[0][3]));
    assert!(
        crate::type_caret_stops(&TypeSpec {
            runs: Vec::new(),
            ..spec
        })
        .len()
            == 8
    );
}

#[test]
fn equal_runs_are_one_style() {
    let split = mixed(&[("Wide ", 32.0), ("text", 32.0)]);
    assert_eq!(split, uniform("Wide text", 32.0));
    // Runs that differ in nothing the glyphs show paint what one style does.
    let mut near = mixed(&[("Wide ", 32.0), ("text", 33.0)]);
    near.runs[1].character = near.runs[0].character.clone();
    near.runs[1].character.language = "French".into();
    let (rect, pixels) = crate::render_type(&near).expect("renders");
    let (one_rect, one) = crate::render_type(&uniform("Wide text", 32.0)).expect("renders");
    assert_eq!(rect, one_rect);
    assert!(pixels.data == one.data, "same pixels");
}

#[test]
fn each_run_paints_in_its_color_and_matches_its_outline() {
    let mut spec = mixed(&[("HH ", 30.0), ("HH", 80.0)]);
    spec.runs[0].character.fill_color = [1.0, 1.0, 0.0, 0.0];
    spec.runs[1].character.fill_color = [1.0, 0.0, 0.0, 1.0];
    spec.runs[1].character.underline = true;
    for matrix in [TypeSpec::IDENTITY, [1.5, 0.0, 0.0, 2.0]] {
        spec.matrix = matrix;
        let (rect, buffer) = crate::render_type(&spec).expect("renders");
        let n = buffer.pixel_count();
        let count = |plane: usize| {
            buffer.data[plane * n..][..n]
                .iter()
                .filter(|v| **v > 200)
                .count()
        };
        assert!(count(0) > 0 && count(2) > count(0) && count(1) == 0);
        let paths = crate::type_outline_paths(&spec).expect("outlines");
        let points = paths.iter().flat_map(|p| &p.points).map(|p| p.anchor);
        for (x, y) in points {
            assert!(x >= f64::from(rect.left) - 1.0 && x <= f64::from(rect.right) + 1.0);
            assert!(y >= f64::from(rect.top) - 1.0 && y <= f64::from(rect.bottom) + 1.0);
        }
        assert_eq!(paths.len(), 5, "four letters and one underline");
    }
}

#[test]
fn mixed_runs_survive_a_psd_round_trip() {
    let mut doc = Document::new(
        600,
        400,
        pictura_core::ColorMode::Rgb,
        pictura_core::BitDepth::Eight,
    );
    let mut spec = mixed(&[("one ", 24.0), ("two", 96.0), (" six", 40.0)]);
    spec.runs[1].character.fill_color = [1.0, 1.0, 0.0, 0.0];
    let path = crate::add_type_layer(&mut doc, "", &spec);
    let read =
        |doc: &Document| crate::type_layer_spec(crate::resolve_path(doc, &path).unwrap()).unwrap();
    let bytes = pictura_codec::write_psd(&doc).expect("writes");
    let back = pictura_codec::read_psd(&bytes).expect("reads");
    let shape = |spec: &TypeSpec| -> Vec<_> {
        let runs = spec.runs.iter();
        runs.map(|r| (r.len, r.character.clone())).collect()
    };
    assert_eq!(read(&back).text, spec.text);
    assert_eq!(shape(&read(&back)), shape(&spec));
    assert!(crate::render_type(&read(&back)).unwrap() == crate::render_type(&spec).unwrap());
}

#[test]
fn a_named_style_sets_only_what_it_defines_on_each_run() {
    let mut doc = Document::new(
        400,
        300,
        pictura_core::ColorMode::Rgb,
        pictura_core::BitDepth::Eight,
    );
    let spec = mixed(&[("small ", 20.0), ("large", 60.0)]);
    let path = crate::add_type_layer(&mut doc, "", &spec);
    doc.text_styles
        .create_character_style(
            "Tight",
            pictura_core::CharacterOverrides {
                tracking: Some(50.0),
                ..Default::default()
            },
        )
        .unwrap();
    assert!(crate::apply_type_style(&mut doc, &path, "Tight", false));
    let layer = crate::resolve_path(&doc, &path).unwrap();
    let runs = crate::type_layer_spec(layer).unwrap().runs;
    let got: Vec<_> = runs
        .iter()
        .map(|run| (run.len, run.character.size, run.character.tracking))
        .collect();
    assert_eq!(got, [(6, 20.0, 50.0), (5, 60.0, 50.0)]);
}

fn layer_runs(doc: &Document, path: &str) -> Vec<(usize, f64, f64)> {
    let spec = crate::type_layer_spec(crate::resolve_path(doc, path).unwrap()).unwrap();
    let runs = spec.runs.iter();
    runs.map(|r| (r.len, r.character.size, r.character.tracking))
        .collect()
}

fn document_with(spec: &TypeSpec) -> (Document, String) {
    let mut doc = Document::new(
        600,
        400,
        pictura_core::ColorMode::Rgb,
        pictura_core::BitDepth::Eight,
    );
    let path = crate::add_type_layer(&mut doc, "", spec);
    (doc, path)
}

#[test]
fn replaced_text_keeps_the_styles_around_it() {
    let spec = mixed(&[("a ", 20.0), ("red", 60.0), (" a cat", 30.0)]);
    let options = pictura_core::ReplaceOptions {
        forward: true,
        case_sensitive: true,
        whole_word: true,
    };
    let (mut doc, path) = document_with(&spec);
    let matches = pictura_core::find_matches(&spec.text, "a", &options);
    assert!(crate::replace_type_matches(
        &mut doc, &path, &matches, "longer"
    ));
    let text = |doc: &Document| {
        crate::type_layer_spec(crate::resolve_path(doc, &path).unwrap())
            .unwrap()
            .text
    };
    assert_eq!(text(&doc), "longer red longer cat");
    let sizes = [(7, 20.0, 0.0), (3, 60.0, 0.0), (11, 30.0, 0.0)];
    assert_eq!(layer_runs(&doc, &path), sizes);

    // A data set gives the whole text: only its changed middle is restyled.
    assert!(crate::replace_variable_text(
        &mut doc,
        &path,
        "longer orange longer cat"
    ));
    assert_eq!(text(&doc), "longer orange longer cat");
    let sizes = [(7, 20.0, 0.0), (6, 60.0, 0.0), (11, 30.0, 0.0)];
    assert_eq!(layer_runs(&doc, &path), sizes);

    // Line breaks count once and match whichever way they are written.
    for text in ["one\n", "longer\n"] {
        let (mut doc, path) = document_with(&mixed(&[("one\r", 20.0), ("two\rsix", 60.0)]));
        for breaks in ["\n", "\r\n"] {
            let text = format!("{text}two\nsix").replace('\n', breaks);
            assert!(crate::replace_variable_text(&mut doc, &path, &text));
            let first = text.find(breaks).unwrap() + 1;
            let sizes = [(first, 20.0, 0.0), (7, 60.0, 0.0)];
            assert_eq!(layer_runs(&doc, &path), sizes, "{text:?}");
        }
    }
}

#[test]
fn a_redefined_style_restyles_every_run() {
    let (mut doc, path) = document_with(&mixed(&[("small ", 20.0), ("large", 60.0)]));
    let tracking = |value| pictura_core::CharacterOverrides {
        tracking: Some(value),
        ..Default::default()
    };
    doc.text_styles
        .create_character_style("Tight", tracking(50.0))
        .unwrap();
    assert!(crate::apply_type_style(&mut doc, &path, "Tight", false));
    crate::edit_named_style(
        &mut doc,
        crate::NamedStyleEdit {
            from: "Tight",
            to: "Wide",
            attrs: pictura_core::NamedStyleAttrs::Character(tracking(200.0)),
        },
    )
    .unwrap();
    assert_eq!(
        layer_runs(&doc, &path),
        [(6, 20.0, 200.0), (5, 60.0, 200.0)]
    );
}

#[test]
fn warping_a_mixed_layer_stores_the_one_style_it_shows() {
    let (mut doc, path) = document_with(&mixed(&[("small ", 20.0), ("large", 60.0)]));
    let read =
        |doc: &Document| crate::type_layer_spec(crate::resolve_path(doc, &path).unwrap()).unwrap();
    let mut spec = read(&doc);
    spec.warp = pictura_core::warp::TextWarp {
        style: pictura_core::warp::WarpStyle::Arc,
        bend: 50.0,
        ..Default::default()
    };
    assert!(crate::replace_type_layer(&mut doc, &path, &spec));
    let layer = crate::resolve_path(&doc, &path).unwrap();
    let style = layer.type_tool().unwrap().style.clone().unwrap();
    assert!(style.runs.is_empty());
    assert_eq!(style.character.size, 20.0);
}

#[test]
fn a_replaced_value_keeps_its_style() {
    let sizes = |pieces: &[(&str, f64)], text: &str| -> Vec<(usize, f64)> {
        let (mut doc, path) = document_with(&mixed(pieces));
        assert!(crate::replace_variable_text(&mut doc, &path, text));
        let runs = layer_runs(&doc, &path).into_iter();
        runs.map(|(len, size, _)| (len, size)).collect()
    };
    let price = [("Price: ", 20.0), ("5", 60.0)];
    assert_eq!(sizes(&price, "Price: 15"), [(7, 20.0), (2, 60.0)]);
    assert_eq!(sizes(&price, "Price: 50"), [(7, 20.0), (2, 60.0)]);
    assert_eq!(sizes(&price, "Price 15"), [(6, 20.0), (2, 60.0)]);
    assert_eq!(sizes(&price, "Cost: 15"), [(6, 20.0), (2, 60.0)]);
    assert_eq!(sizes(&price, "Price: on request"), [(7, 20.0), (10, 60.0)]);
    let city = [("in ", 20.0), ("Rome", 60.0), (" now", 20.0)];
    assert_eq!(
        sizes(&city, "in New York now"),
        [(3, 20.0), (8, 60.0), (4, 20.0)]
    );
    // Two changes: the text between them keeps its own style.
    let two = [("5", 60.0), (" and ", 20.0), ("6", 60.0)];
    assert_eq!(sizes(&two, "15 and 16"), [(2, 60.0), (5, 20.0), (2, 60.0)]);
    // Other words take the styles of the ones they stand for.
    let phrase = [("Buy ", 20.0), ("red", 60.0), (" apples", 20.0)];
    assert_eq!(
        sizes(&phrase, "Get green pears"),
        [(4, 20.0), (5, 60.0), (6, 20.0)]
    );
    // One word in two styles keeps the characters it shares.
    let word = [("5", 60.0), ("kg", 20.0)];
    assert_eq!(sizes(&word, "50kg"), [(2, 60.0), (2, 20.0)]);
}

#[test]
fn every_line_break_paints_the_same() {
    let painted = |breaks: &str| {
        let (mut doc, path) = document_with(&mixed(&[("one\rtwo\r", 20.0), ("six", 60.0)]));
        let text = "uno\ndue\nsix".replace('\n', breaks);
        assert!(crate::replace_variable_text(&mut doc, &path, &text));
        let layer = crate::resolve_path(&doc, &path).unwrap();
        let planes = layer.channels().iter().map(|c| c.data.to_vec());
        (layer.rect, planes.collect::<Vec<_>>())
    };
    let one = painted("\r");
    assert!(painted("\n") == one, "\\n");
    assert!(painted("\r\n") == one, "\\r\\n");
}

#[test]
fn a_redefined_style_leaves_manual_formatting() {
    let style = |size, tracking| pictura_core::CharacterOverrides {
        size: Some(size),
        tracking: Some(tracking),
        ..Default::default()
    };
    let (mut doc, path) = document_with(&mixed(&[("a ", 20.0), ("b ", 60.0), ("c", 20.0)]));
    let styles = &mut doc.text_styles;
    // The layer stores the fractional tracking as 0.
    styles
        .create_character_style("Body", style(20.0, 0.4))
        .unwrap();
    assert!(crate::apply_type_style(&mut doc, &path, "Body", false));
    // By hand: a size on the first word, which the layer records, and tracking
    // on the last, which it does not.
    let mut spec = crate::type_layer_spec(crate::resolve_path(&doc, &path).unwrap()).unwrap();
    let run = |len, size, tracking| CharacterRun {
        len,
        font: None,
        character: CharacterAttrs {
            size,
            tracking,
            ..spec.character.clone()
        },
    };
    spec.runs = vec![run(2, 40.0, 0.0), run(2, 20.0, 0.0), run(1, 20.0, 75.0)];
    spec.character = spec.runs[0].character.clone();
    spec.overrides.character.size = Some(40.0);
    assert!(crate::replace_type_layer(&mut doc, &path, &spec));
    crate::edit_named_style(
        &mut doc,
        crate::NamedStyleEdit {
            from: "Body",
            to: "Body",
            attrs: pictura_core::NamedStyleAttrs::Character(style(30.0, 10.0)),
        },
    )
    .unwrap();
    assert_eq!(
        layer_runs(&doc, &path),
        [(2, 40.0, 10.0), (2, 30.0, 10.0), (1, 30.0, 75.0)]
    );
}

#[test]
fn a_restyled_run_names_its_new_face() {
    let family = "Run Face Test";
    for (style, bytes) in [
        (
            "Regular",
            &include_bytes!("../../../../assets/fonts/NotoSans-Regular.ttf")[..],
        ),
        (
            "Bold",
            &include_bytes!("../../../../assets/fonts/NotoSans-Bold.ttf")[..],
        ),
    ] {
        assert!(crate::fonts::register_font(family, style, bytes.to_vec()));
    }
    let mut spec = mixed(&[("small ", 20.0), ("large", 60.0)]);
    for run in &mut spec.runs {
        run.character.font_family = family.into();
        run.character.font_style = "Regular".into();
    }
    let (mut doc, path) = document_with(&fit_type_runs(spec));
    let style = |name: &str| pictura_core::CharacterOverrides {
        font_family: Some(family.into()),
        font_style: Some(name.into()),
        ..Default::default()
    };
    let faces = |doc: &Document| -> Vec<Option<String>> {
        let bytes = pictura_codec::write_psd(doc).expect("writes");
        let back = pictura_codec::read_psd(&bytes).expect("reads");
        let layer = crate::resolve_path(&back, &path).unwrap();
        let runs = layer.type_tool().unwrap().style.clone().unwrap().runs;
        runs.into_iter().map(|run| run.font).collect()
    };
    doc.text_styles
        .create_character_style("Face", style("Regular"))
        .unwrap();
    assert!(crate::apply_type_style(&mut doc, &path, "Face", false));
    let named = |style| vec![crate::font_postscript_name(family, style); 2];
    assert_ne!(faces(&doc), named("Bold"));
    crate::edit_named_style(
        &mut doc,
        crate::NamedStyleEdit {
            from: "Face",
            to: "Face",
            attrs: pictura_core::NamedStyleAttrs::Character(style("Bold")),
        },
    )
    .unwrap();
    assert_eq!(faces(&doc), named("Bold"));
}
