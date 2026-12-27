use super::*;
use crate::descriptor::read_descriptor;
use crate::engine_data::{as_list, extract_fonts, extract_style, path};
use pictura_core::{AntiAlias, Justify, TextDirection};

fn spec(text: &str, vertical: bool) -> TypeSpec {
    let mut spec = TypeSpec::new(text, "Liberation Sans", 36.0);
    spec.vertical = vertical;
    spec.origin = (40.0, 60.0);
    spec.character.fill_color = [1.0, 1.0, 0.0, 0.0];
    spec.paragraph.justify = Justify::Center;
    spec
}

fn read_style(tool: &TypeTool) -> pictura_core::TextStyle {
    decode_type_tool(&crate::encode_type_tool(tool))
        .expect("decodes")
        .style
        .expect("style")
}

/// A version-16 text descriptor carrying `engine` as its EngineData.
fn descriptor_with_engine(engine: &[u8]) -> Vec<u8> {
    let mut raw = b"tdta".to_vec();
    raw.extend_from_slice(&(engine.len() as u32).to_be_bytes());
    raw.extend_from_slice(engine);
    write_descriptor(&object(
        "TxLr",
        vec![
            (key("Txt "), DescValue::Text("Hi\0".into())),
            (key("AntA"), enumerated("Annt", "antiAliasNone")),
            (key("EngineData"), DescValue::Raw(raw)),
        ],
    ))
}

#[test]
fn authored_type_tool_reads_back_as_written() {
    let tool = author_type_tool(
        &spec("Hi (there)\rtwo", false),
        [-50.0, -30.0, 50.0, 40.0],
        None,
        None,
    );
    let back = decode_type_tool(&crate::encode_type_tool(&tool)).expect("decodes");
    assert_eq!(back, tool);
    assert_eq!(back.text, "Hi (there)\rtwo");
    assert_eq!(back.transform, [1.0, 0.0, 0.0, 1.0, 40.0, 60.0]);
    assert_eq!(
        back.bounds, [0; 4],
        "Photoshop writes the trailing rect as zeros"
    );
    assert!(!back.vertical);
    assert_eq!(back.fonts, ["AdobeInvisFont", "LiberationSans"]);
    let style = back.style.expect("style");
    assert_eq!(style.font.as_deref(), Some("LiberationSans"));
    assert_eq!(style.character.font_family, "Liberation Sans");
    assert_eq!(style.character.size, 36.0);
    assert_eq!(style.rgba(), [255, 0, 0, 255]);
    assert_eq!(style.paragraph.justify.index(), 2);
}

#[test]
fn vertical_orientation_round_trips() {
    let tool = author_type_tool(&spec("V", true), [0.0, 0.0, 10.0, 10.0], None, None);
    assert!(tool.vertical);
    let back = decode_type_tool(&crate::encode_type_tool(&tool)).expect("decodes");
    assert!(back.vertical);
}

#[test]
fn run_lengths_cover_the_engine_text() {
    let engine = skeleton_engine_data(&spec("ab\rcd", false), None);
    assert_eq!(engine.len() % 2, 0);
    let root = parse_engine_data(&engine).expect("parses");
    let text = format!("{root:?}");
    assert!(text.contains("String(\"ab\\rcd\\r\")"), "{text}");
    assert!(text.contains("(\"RunLengthArray\", List([Int(3), Int(3)]))"));
    assert!(text.contains("(\"RunLengthArray\", List([Int(6)]))"));
}

#[test]
fn every_modelled_character_and_paragraph_key_reads_back() {
    let mut s = spec("Track", false);
    s.character.tracking = 120.0;
    s.character.horizontal_scale = 85.0;
    s.character.vertical_scale = 110.0;
    s.character.leading = Leading::Fixed(26.0);
    s.character.kerning = KerningMode::Manual(-25);
    s.character.baseline_shift = -4.0;
    s.character.all_caps = true;
    s.character.underline = true;
    s.character.strikethrough = true;
    s.character.fractional_widths = false;
    s.paragraph.first_line_indent = 24.0;
    s.paragraph.start_indent = 6.0;
    s.paragraph.end_indent = 3.0;
    s.paragraph.space_before = 5.0;
    s.paragraph.space_after = 12.0;
    s.paragraph.hanging = true;
    s.paragraph.hyphenate = true;
    s.paragraph.composer = Composer::EveryLine;
    s.paragraph.word_spacing = [0.8, 1.1, 1.33];
    s.paragraph.letter_spacing = [-0.1, 0.0, 0.2];
    s.paragraph.glyph_spacing = [0.9, 1.0, 1.1];

    let style = read_style(&author_type_tool(&s, [0.0, 0.0, 10.0, 10.0], None, None));
    let c = &style.character;
    assert_eq!(c.tracking, 120.0);
    assert!((c.horizontal_scale - 85.0).abs() < 1e-6);
    assert!((c.vertical_scale - 110.0).abs() < 1e-6);
    assert_eq!(c.leading, Leading::Fixed(26.0));
    assert_eq!(c.kerning, KerningMode::Manual(-25));
    assert_eq!(c.baseline_shift, -4.0);
    assert!(c.all_caps && !c.small_caps);
    assert!(c.underline && c.strikethrough);
    assert!(!c.fractional_widths);
    let p = &style.paragraph;
    assert_eq!(p.first_line_indent, 24.0);
    assert_eq!(p.start_indent, 6.0);
    assert_eq!(p.end_indent, 3.0);
    assert_eq!(p.space_before, 5.0);
    assert_eq!(p.space_after, 12.0);
    assert!(p.hanging && p.hyphenate);
    assert_eq!(p.composer, Composer::EveryLine);
    assert_eq!(p.word_spacing, [0.8, 1.1, 1.33]);
    assert_eq!(p.letter_spacing, [-0.1, 0.0, 0.2]);
    assert_eq!(p.glyph_spacing, [0.9, 1.0, 1.1]);
}

#[test]
fn each_anti_alias_method_authors_to_descriptor_and_flag() {
    for method in [
        AntiAlias::None,
        AntiAlias::Sharp,
        AntiAlias::Crisp,
        AntiAlias::Strong,
        AntiAlias::Smooth,
    ] {
        let mut s = spec("A", false);
        s.character.anti_alias = method;
        let tool = author_type_tool(&s, [0.0, 0.0, 10.0, 10.0], None, None);
        let value =
            read_descriptor(&mut crate::common::Reader::new(&tool.text_desc)).expect("descriptor");
        let DescValue::Object { items, .. } = &value else {
            panic!("object");
        };
        let Some(DescValue::Enum { value, .. }) = get_object_item(items, b"AntA") else {
            panic!("AntA");
        };
        assert_eq!(value.as_slice(), ant_alias_spelling(method).as_bytes());

        let root = parse_engine_data(&skeleton_engine_data(&s, None)).expect("parses");
        assert_eq!(
            get(&root, "EngineDict").and_then(|e| get(e, "AntiAlias")),
            Some(&EngineValue::Int(method.index() as i64))
        );
        assert_eq!(read_style(&tool).character.anti_alias, method);
    }
}

#[test]
fn re_author_preserves_unmodeled_keys_and_merges_the_model() {
    let source = b"<< /EngineDict << /Editor << /Text (\xFE\xFF\x00H\x00i\x00\r) >> \
            /StyleRun << /RunArray [ << /StyleSheet << /StyleSheetData << \
            /Font 0 /FontSize 20.0 /Tracking 5 /NoBreak true /Ligatures false \
            /FillColor << /Values [ 1.0 0.0 0.0 1.0 ] >> >> >> >> ] >> \
            /ParagraphRun << /RunArray [ << /ParagraphSheet << /Properties << /Justification 0 >> >> >> ] >> \
            >> /ResourceDict << /FontSet [ << /Name (LiberationSans) >> ] \
            /StyleSheetSet [ << /StyleSheetData << /Font 0 /Tracking 9 >> >> ] >> >>";
    let existing = descriptor_with_engine(source);
    let mut s = spec("Hi", false);
    s.character.tracking = 77.0;

    let merged = engine_data(&s, Some(&existing), None);
    let root = parse_engine_data(&merged).expect("parses");
    let fonts = extract_fonts(&root);
    let style = extract_style(&root, &fonts);
    assert_eq!(style.character.tracking, 77.0, "the model is merged");
    let data = path(&root, &["EngineDict", "StyleRun", "RunArray"])
        .and_then(|list| as_list(list).first())
        .and_then(|entry| path(entry, &["StyleSheet", "StyleSheetData"]))
        .expect("style data");
    assert_eq!(get(data, "NoBreak"), Some(&EngineValue::Bool(true)));
    // `Ligatures` is modelled now, so the model's default (true) wins over the
    // source's false; `NoBreak` above proves unmodelled keys survive.
    assert_eq!(get(data, "Ligatures"), Some(&EngineValue::Bool(true)));
}

#[test]
fn no_existing_engine_data_authors_a_complete_skeleton() {
    let tool = author_type_tool(&spec("New", false), [0.0, 0.0, 10.0, 10.0], None, None);
    let root = parse_engine_data(&engine_data(&spec("New", false), None, None)).expect("parses");
    let fonts = extract_fonts(&root);
    let style = extract_style(&root, &fonts);
    assert_eq!(style.character.size, 36.0);
    assert_eq!(style.font.as_deref(), Some("LiberationSans"));
    assert_eq!(style.paragraph.justify, Justify::Center);
    assert!(style.character.standard_ligatures);
    assert!(style.character.contextual_alternates);
    assert!(!style.character.faux_bold);
    assert_eq!(style.paragraph.auto_leading, 120.0);
    assert_eq!(style.paragraph.hyphenate_word_size, 5);
    assert_eq!(style.paragraph.hyphen_limit, 2);
    assert_eq!(tool.text, "New");
}

#[test]
fn one_style_replaces_several_runs() {
    let source = b"<< /EngineDict << /Editor << /Text (\xFE\xFF\x00a\x00\r) >> \
            /StyleRun << /RunArray [ \
            << /StyleSheet << /StyleSheetData << /Font 0 /FontSize 10.0 >> >> >> \
            << /StyleSheet << /StyleSheetData << /Font 0 /FontSize 40.0 >> >> >> ] \
            /RunLengthArray [ 1 1 ] >> \
            /ParagraphRun << /RunArray [ << /ParagraphSheet << /Properties << /Justification 0 >> >> >> ] >> \
            >> /ResourceDict << /FontSet [ << /Name (X) >> ] >> >>";
    let existing = descriptor_with_engine(source);
    let merged = engine_data(&spec("a", false), Some(&existing), None);
    let root = parse_engine_data(&merged).expect("parses");
    let runs = path(&root, &["EngineDict", "StyleRun", "RunArray"])
        .map(as_list)
        .expect("run array");
    assert_eq!(runs.len(), 1);
    let lengths = path(&root, &["EngineDict", "StyleRun", "RunLengthArray"])
        .map(as_list)
        .expect("lengths");
    assert_eq!(lengths, [EngineValue::Int(2)]);
}

fn run(len: usize, family: &str, size: f64) -> CharacterRun {
    let mut run = CharacterRun {
        len,
        font: None,
        character: spec("", false).character,
    };
    run.character.font_family = family.into();
    run.character.size = size;
    run
}

#[test]
fn runs_read_back_as_written() {
    let mut mixed = spec("one \u{1f600} three", false);
    mixed.runs = vec![
        run(4, "Liberation Sans", 36.0),
        run(3, "DejaVu Serif", 96.0),
        run(5, "Liberation Sans", 12.0),
    ];
    mixed.runs[1].character.swash = true;
    mixed.runs[2].character.fill_color = [1.0, 0.0, 0.0, 1.0];
    let authored = |existing: Option<&[u8]>| {
        let tool = author_type_tool(&mixed, [0.0, 0.0, 9.0, 9.0], existing, None);
        (read_style(&tool), tool)
    };
    let (style, tool) = authored(None);
    let plain = |runs: &[CharacterRun]| -> Vec<_> {
        runs.iter().map(|r| (r.len, r.character.clone())).collect()
    };
    assert_eq!(plain(&style.runs), plain(&mixed.runs));
    assert_eq!(style.character, mixed.runs[0].character);
    assert_eq!(
        tool.fonts,
        ["AdobeInvisFont", "LiberationSans", "DejaVuSerif"]
    );
    // Writing over its own descriptor changes nothing.
    assert_eq!(authored(Some(&tool.text_desc)).0, style);
}

#[test]
fn runs_that_differ_only_in_private_attributes_read_back() {
    let mut mixed = spec("one two six", false);
    mixed.runs = vec![
        run(4, "Liberation Sans", 36.0),
        run(3, "Liberation Sans", 36.0),
        run(4, "Liberation Sans", 36.0),
    ];
    mixed.runs[1].character.font_style = "Bold".into();
    mixed.runs[2].character.oldstyle = true;
    let tool = author_type_tool(&mixed, [0.0, 0.0, 9.0, 9.0], None, None);
    let read: Vec<_> = read_style(&tool)
        .runs
        .into_iter()
        .map(|r| (r.len, r.character))
        .collect();
    let wrote: Vec<_> = mixed
        .runs
        .into_iter()
        .map(|r| (r.len, r.character))
        .collect();
    assert_eq!(read, wrote);
}

#[test]
fn editing_one_run_keeps_the_others() {
    let source = b"<< /EngineDict << /Editor << /Text (\xFE\xFF\x00a\x00b\x00c\x00\r) >> \
            /StyleRun << /RunArray [ \
            << /StyleSheet << /StyleSheetData << /Font 0 /FontSize 10.0 /Kashida 7 >> >> >> \
            << /StyleSheet << /StyleSheetData << /Font 0 /FontSize 40.0 /Kashida 8 >> >> >> ] \
            /RunLengthArray [ 1 3 ] >> \
            /ParagraphRun << /RunArray [ << /ParagraphSheet << /Properties << /Justification 0 >> >> >> ] >> \
            >> /ResourceDict << /FontSet [ << /Name (X) >> ] >> >>";
    let existing = descriptor_with_engine(source);
    let root = existing_engine_tree(&existing).expect("parses");
    let mut runs = extract_style(&root, &extract_fonts(&root)).runs;
    let sizes = |runs: &[CharacterRun]| -> Vec<_> {
        runs.iter().map(|r| (r.len, r.character.size)).collect()
    };
    assert_eq!(sizes(&runs), [(1, 10.0), (2, 40.0)]);

    let kashida = |engine: &[u8]| -> Vec<EngineValue> {
        let root = parse_engine_data(engine).expect("parses");
        let runs = path(&root, &["EngineDict", "StyleRun", "RunArray"]).map(as_list);
        let data = |run| path(run, &["StyleSheet", "StyleSheetData", "Kashida"]).cloned();
        runs.expect("runs").iter().filter_map(data).collect()
    };
    let mut edited = spec("aaaaabc", false);
    runs[0].len = 5;
    runs[0].character.size = 96.0;
    edited.character = runs[0].character.clone();
    edited.runs = runs.clone();
    let engine = engine_data(&edited, Some(&existing), None);
    let root = parse_engine_data(&engine).expect("parses");
    let back = extract_style(&root, &extract_fonts(&root)).runs;
    assert_eq!(sizes(&back), [(5, 96.0), (2, 40.0)]);
    assert_eq!(back[1], runs[1], "the other run");
    assert_eq!(kashida(&engine), [EngineValue::Int(7), EngineValue::Int(8)]);

    // A run split in two copies the keys of the run it came from.
    let mut split = spec("abc", false);
    runs[0].len = 1;
    runs[1].len = 1;
    let mut third = runs[1].clone();
    third.character.size = 20.0;
    runs.push(third);
    split.runs = runs;
    let engine = engine_data(&split, Some(&existing), None);
    assert_eq!(
        kashida(&engine),
        [
            EngineValue::Int(7),
            EngineValue::Int(8),
            EngineValue::Int(8)
        ]
    );
}

#[test]
fn merge_preserves_the_unmodeled_leading_type() {
    let source = b"<< /EngineDict << /Editor << /Text (\xFE\xFF\x00H\x00i\x00\r) >> \
            /StyleRun << /RunArray [ << /StyleSheet << /StyleSheetData << /Font 0 /FontSize 20.0 \
            /FillColor << /Values [ 1.0 0.0 0.0 1.0 ] >> >> >> >> ] >> \
            /ParagraphRun << /RunArray [ << /ParagraphSheet << /Properties << \
            /Justification 0 /LeadingType 2 >> >> >> ] >> \
            >> /ResourceDict << /FontSet [ << /Name (LiberationSans) >> ] >> >>";
    let existing = descriptor_with_engine(source);
    let merged = engine_data(&spec("Hi", false), Some(&existing), None);
    let root = parse_engine_data(&merged).expect("parses");
    let props = path(&root, &["EngineDict", "ParagraphRun", "RunArray"])
        .and_then(|list| as_list(list).first())
        .and_then(|entry| path(entry, &["ParagraphSheet", "Properties"]))
        .expect("paragraph properties");
    assert_eq!(
        get(props, "LeadingType"),
        Some(&EngineValue::Int(2)),
        "a merge must not clobber the unmodeled /LeadingType"
    );
}

#[test]
fn every_justification_value_authors_and_reads_back() {
    for value in [
        Justify::Left,
        Justify::Right,
        Justify::Center,
        Justify::JustifyLastLeft,
        Justify::JustifyLastRight,
        Justify::JustifyLastCenter,
        Justify::JustifyAll,
    ] {
        let mut s = spec("J", false);
        s.paragraph.justify = value;
        let style = read_style(&author_type_tool(&s, [0.0, 0.0, 10.0, 10.0], None, None));
        assert_eq!(style.paragraph.justify, value);
        assert_eq!(style.paragraph.justify.index(), value.index());
    }
}

#[test]
fn all_caps_wins_over_small_caps() {
    let mut s = spec("Caps", false);
    s.character.all_caps = true;
    s.character.small_caps = true;
    let tool = author_type_tool(&s, [0.0, 0.0, 10.0, 10.0], None, None);
    let style = read_style(&tool);
    assert!(style.character.all_caps);
    assert!(!style.character.small_caps);

    let root = parse_engine_data(&engine_data(&s, None, None)).expect("parses");
    let data = path(&root, &["EngineDict", "StyleRun", "RunArray"])
        .and_then(|list| as_list(list).first())
        .and_then(|entry| path(entry, &["StyleSheet", "StyleSheetData"]))
        .expect("style data");
    assert_eq!(get(data, "FontCaps"), Some(&EngineValue::Int(2)));
}

fn font_set(root: &EngineValue, container: &str) -> Vec<(String, EngineValue)> {
    path(root, &[container, "FontSet"])
        .map(as_list)
        .unwrap_or(&[])
        .iter()
        .map(|entry| {
            (
                get(entry, "Name")
                    .and_then(as_str)
                    .unwrap_or("")
                    .to_string(),
                entry.clone(),
            )
        })
        .collect()
}

fn run_font_index(root: &EngineValue) -> i64 {
    path(root, &["EngineDict", "StyleRun", "RunArray"])
        .and_then(|list| as_list(list).first())
        .and_then(|entry| path(entry, &["StyleSheet", "StyleSheetData"]))
        .and_then(|data| get(data, "Font"))
        .and_then(|value| match value {
            EngineValue::Int(index) => Some(*index),
            _ => None,
        })
        .expect("run font index")
}

#[test]
fn re_author_matches_font_by_name() {
    let source = b"<< /EngineDict << /Editor << /Text (\xFE\xFF\x00H\x00i\x00\r) >> \
            /StyleRun << /RunArray [ << /StyleSheet << /StyleSheetData << /Font 0 /FontSize 20.0 \
            /FillColor << /Values [ 1.0 0.0 0.0 1.0 ] >> >> >> >> ] >> \
            /ParagraphRun << /RunArray [ << /ParagraphSheet << /Properties << /Justification 0 >> >> >> ] >> \
            >> /ResourceDict << /FontSet [ << /Name (ArialMT) /Script 0 /FontType 0 /Synthetic 0 >> ] >> >>";
    let existing = descriptor_with_engine(source);
    let mut s = spec("Hi", false);
    s.character.font_family = "Arial".into();
    s.character.font_style = "Bold".into();
    let root = parse_engine_data(&engine_data(&s, Some(&existing), Some("ArialMT"))).unwrap();

    let fonts = font_set(&root, "ResourceDict");
    assert_eq!(fonts.len(), 1, "the name match reuses the entry");
    assert_eq!(
        get(&fonts[0].1, "FontStyle"),
        None,
        "style rides in picturaTypeStyle"
    );
    assert_eq!(run_font_index(&root), 0);
}

#[test]
fn appended_font_entry_has_photoshop_keys_only() {
    let source = b"<< /EngineDict << /Editor << /Text (\xFE\xFF\x00H\x00i\x00\r) >> \
            /StyleRun << /RunArray [ << /StyleSheet << /StyleSheetData << /Font 0 /FontSize 20.0 \
            /FillColor << /Values [ 1.0 0.0 0.0 1.0 ] >> >> >> >> ] >> \
            /ParagraphRun << /RunArray [ << /ParagraphSheet << /Properties << /Justification 0 >> >> >> ] >> \
            >> /ResourceDict << /FontSet [ << /Name (Other) >> ] >> >>";
    let existing = descriptor_with_engine(source);
    let mut s = spec("Hi", false);
    s.character.font_family = "Arial".into();
    s.character.font_style = "Bold".into();
    let root = parse_engine_data(&engine_data(&s, Some(&existing), None)).unwrap();

    let fonts = font_set(&root, "ResourceDict");
    assert_eq!(fonts.len(), 2);
    assert_eq!(fonts[1].0, "Arial");
    let EngineValue::Dict(keys) = &fonts[1].1 else {
        panic!("font entry is a dict");
    };
    let keys: Vec<&str> = keys.iter().map(|(k, _)| k.as_str()).collect();
    assert_eq!(keys, ["Name", "Script", "FontType", "Synthetic"]);
    assert_eq!(run_font_index(&root), 1);
}

#[test]
fn font_index_ignores_a_document_resources_set_the_reader_skips() {
    let source = b"<< /EngineDict << /Editor << /Text (\xFE\xFF\x00H\x00i\x00\r) >> \
            /StyleRun << /RunArray [ << /StyleSheet << /StyleSheetData << /Font 0 /FontSize 20.0 \
            /FillColor << /Values [ 1.0 0.0 0.0 1.0 ] >> >> >> >> ] >> \
            /ParagraphRun << /RunArray [ << /ParagraphSheet << /Properties << /Justification 0 >> >> >> ] >> \
            >> /ResourceDict << /FontSet [ << /Name (Other) >> ] >> \
            /DocumentResources << /FontSet [ << /Name (Arial) >> ] >> >>";
    let existing = descriptor_with_engine(source);
    let mut s = spec("Hi", false);
    s.character.font_family = "Arial".into();
    let root = parse_engine_data(&engine_data(&s, Some(&existing), None)).unwrap();

    assert_eq!(font_set(&root, "ResourceDict").len(), 2);
    assert_eq!(font_set(&root, "DocumentResources").len(), 1);
    assert_eq!(run_font_index(&root), 1, "the index names the reader's set");
}

fn shape_type(root: &EngineValue) -> Option<&EngineValue> {
    path(root, &["EngineDict", "Rendered", "Shapes", "Children"])
        .and_then(|list| as_list(list).first())
        .and_then(|shape| path(shape, &["Cookie", "Photoshop", "ShapeType"]))
}

#[test]
fn paragraph_box_round_trips() {
    let mut boxed = spec("a long caption", false);
    boxed.box_bounds = Some([0.0, 0.0, 120.5, 80.0]);
    let tool = author_type_tool(&boxed, [0.0, 0.0, 120.5, 80.0], None, None);
    let back = decode_type_tool(&crate::encode_type_tool(&tool)).expect("decodes");
    assert_eq!(back.box_bounds, Some([0.0, 0.0, 120.5, 80.0]));
    assert_eq!(back, tool);
    let root = parse_engine_data(&skeleton_engine_data(&boxed, None)).expect("parses");
    assert_eq!(shape_type(&root), Some(&EngineValue::Int(1)));

    let point = author_type_tool(&spec("Hi", false), [0.0, -30.0, 40.0, 10.0], None, None);
    let back = decode_type_tool(&crate::encode_type_tool(&point)).expect("decodes");
    assert_eq!(back.box_bounds, None);
    let root = parse_engine_data(&skeleton_engine_data(&spec("Hi", false), None)).expect("parses");
    assert_eq!(shape_type(&root), Some(&EngineValue::Int(0)));

    // A merge over existing EngineData (no shape, or the other kind) writes
    // the spec's shape, and a box with a non-zero corner survives.
    let existing = descriptor_with_engine(
        b"<< /EngineDict << /Editor << /Text (\xFE\xFF\x00H\x00i\x00\r) >> >> >>",
    );
    boxed.box_bounds = Some([-10.0, -20.0, 50.0, 30.0]);
    let merged = author_type_tool(&boxed, [-10.0, -20.0, 50.0, 30.0], Some(&existing), None);
    let back = decode_type_tool(&crate::encode_type_tool(&merged)).expect("decodes");
    assert_eq!(back.box_bounds, Some([-10.0, -20.0, 50.0, 30.0]));
    let to_point = author_type_tool(&spec("Hi", false), [0.0; 4], Some(&merged.text_desc), None);
    let back = decode_type_tool(&crate::encode_type_tool(&to_point)).expect("decodes");
    assert_eq!(back.box_bounds, None, "re-set as point type drops the box");
}

#[test]
fn optical_kerning_survives_authoring_but_saves_as_metrics() {
    let mut s = spec("AV", false);
    s.character.kerning = KerningMode::Optical;
    let tool = author_type_tool(&s, [0.0, 0.0, 10.0, 10.0], None, None);
    let authored = tool.style.as_ref().expect("style");
    assert_eq!(authored.character.kerning, KerningMode::Optical);
    assert_eq!(read_style(&tool).character.kerning, KerningMode::Metrics);
}

#[test]
fn authors_the_warp_descriptor() {
    let mut warped = spec("Hi", false);
    warped.warp = TextWarp {
        style: WarpStyle::Fish,
        bend: 40.0,
        h_distort: -10.0,
        v_distort: 25.0,
        vertical: true,
    };
    let tool = author_type_tool(&warped, [0.0, -30.0, 40.0, 8.0], None, None);
    let DescValue::Object { items, .. } =
        read_descriptor(&mut crate::common::Reader::new(&tool.warp_desc)).expect("reads")
    else {
        panic!("warp descriptor is an object");
    };
    let item = |k: &[u8]| get_object_item(&items, k).cloned();
    assert_eq!(
        item(b"warpStyle"),
        Some(enumerated("warpStyle", "warpFish"))
    );
    assert_eq!(item(b"warpValue"), Some(DescValue::Double(40.0)));
    assert_eq!(item(b"warpPerspective"), Some(DescValue::Double(-10.0)));
    assert_eq!(item(b"warpPerspectiveOther"), Some(DescValue::Double(25.0)));
    assert_eq!(item(b"warpRotate"), Some(enumerated("Ornt", "Vrtc")));
    assert_eq!(crate::decode_type_warp(&tool.warp_desc), warped.warp);

    let plain = author_type_tool(&spec("Hi", false), [0.0, -30.0, 40.0, 8.0], None, None);
    assert_eq!(
        crate::decode_type_warp(&plain.warp_desc),
        TextWarp::default()
    );
}

#[test]
fn tsume_language_and_direction_survive_author_and_read() {
    let mut s = spec("abc", false);
    s.character.tsume = 60.0;
    s.character.language = "French".to_string();
    s.paragraph.direction = TextDirection::Rtl;
    let tool = author_type_tool(&s, [0.0, 0.0, 10.0, 10.0], None, None);
    let back = read_style(&tool);
    assert_eq!(back.character.tsume, 60.0);
    assert_eq!(back.character.language, "French");
    assert_eq!(back.paragraph.direction, TextDirection::Rtl);
}

#[test]
fn existing_direction_survives_unrelated_reauthor() {
    let mut s = spec("abc", false);
    s.paragraph.direction = TextDirection::Rtl;
    let tool = author_type_tool(&s, [0.0, 0.0, 10.0, 10.0], None, None);
    let decoded = decode_type_tool(&crate::encode_type_tool(&tool)).expect("decodes");
    let style = decoded.style.expect("style");

    let mut re_spec = spec("abc", false);
    re_spec.character = style.character;
    re_spec.paragraph = style.paragraph;
    re_spec.character.size = 40.0;
    let merged = author_type_tool(
        &re_spec,
        [0.0, 0.0, 10.0, 10.0],
        Some(&tool.text_desc),
        None,
    );
    assert_eq!(read_style(&merged).paragraph.direction, TextDirection::Rtl);
}

#[test]
fn dynamic_text_descriptor_round_trips() {
    use pictura_core::path::{PathPoint, Subpath};
    use pictura_core::{DynamicPosition, DynamicShape, DynamicText, TextPath, TextPathKind};

    let line = Subpath {
        points: [(0.0, 50.0), (200.0, 50.0)]
            .into_iter()
            .map(|anchor| PathPoint {
                anchor,
                in_handle: None,
                out_handle: None,
                smooth: false,
            })
            .collect(),
        closed: false,
    };
    let bow = DynamicText {
        shape: DynamicShape::Bow,
        position: DynamicPosition::Center,
        reverse: true,
    };
    let mut dynamic = spec("Hi", false);
    dynamic.path = Some(TextPath {
        kind: TextPathKind::OnPath,
        subpath: line.clone(),
        start: 0.0,
        end: None,
        flip: false,
        dynamic: Some(bow),
    });
    let mut plain = dynamic.clone();
    plain.path.as_mut().unwrap().dynamic = None;

    let bounds = [0.0, -36.0, 200.0, 10.0];
    let dynamic_tool = author_type_tool(&dynamic, bounds, None, None);
    let plain_tool = author_type_tool(&plain, bounds, None, None);
    assert_eq!(
        crate::decode_dynamic_text(&dynamic_tool.text_desc),
        Some(bow)
    );
    assert_eq!(crate::decode_dynamic_text(&plain_tool.text_desc), None);
    let Ok(DescValue::Object { items, .. }) =
        read_descriptor(&mut crate::common::Reader::new(&plain_tool.text_desc))
    else {
        panic!("plain text descriptor decodes");
    };
    assert!(get_object_item(&items, DYNAMIC_TEXT_KEY.as_bytes()).is_none());
}

#[test]
fn dynamic_block_descriptor_round_trips() {
    use pictura_core::DynamicBlock;

    let mut block = spec("Big words", false);
    block.box_bounds = Some([0.0, 0.0, 200.0, 120.0]);
    block.block = Some(DynamicBlock::new(40.0, 15.0));
    let tool = author_type_tool(&block, [0.0, 0.0, 200.0, 120.0], None, None);
    assert_eq!(
        crate::decode_dynamic_block(&tool.text_desc),
        Some(DynamicBlock::new(40.0, 15.0))
    );
    assert_eq!(crate::decode_dynamic_text(&tool.text_desc), None);

    block.block = None;
    let plain = author_type_tool(&block, [0.0, 0.0, 200.0, 120.0], None, None);
    assert_eq!(crate::decode_dynamic_block(&plain.text_desc), None);
}
