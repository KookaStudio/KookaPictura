//! The authored EngineData against Photoshop's key layout (#1781).

use std::collections::BTreeSet;

use super::*;
use crate::engine_data::path;

const RUN_STYLE: &str = "/EngineDict/StyleRun/RunArray[]/StyleSheet/StyleSheetData/";
const SHEET_STYLE: &str = "/ResourceDict/StyleSheetSet[]/StyleSheetData/";

fn spec(text: &str) -> TypeSpec {
    let mut spec = TypeSpec::new(text, "Liberation Sans", 36.0);
    spec.origin = (40.0, 60.0);
    spec
}

fn kind(value: &EngineValue) -> &'static str {
    match value {
        EngineValue::Dict(_) => "dict",
        EngineValue::List(_) => "list",
        EngineValue::Int(_) => "int",
        EngineValue::Double(_) => "real",
        EngineValue::Bool(_) => "bool",
        EngineValue::String(_) => "string",
    }
}

/// Every `path kind` line of a tree, list items written `[]`.
fn all_paths(value: &EngineValue, at: &str, out: &mut BTreeSet<String>) {
    if !at.is_empty() {
        out.insert(format!("{at} {}", kind(value)));
    }
    match value {
        EngineValue::Dict(items) => {
            for (key, child) in items {
                all_paths(child, &format!("{at}/{key}"), out);
            }
        }
        EngineValue::List(items) => {
            for child in items {
                all_paths(child, &format!("{at}[]"), out);
            }
        }
        _ => {}
    }
}

/// The reference layout of a tree: every path except the run style data,
/// where Photoshop writes only what differs from the Normal sheet.
fn layout(root: &EngineValue) -> BTreeSet<String> {
    let mut out = BTreeSet::new();
    all_paths(root, "", &mut out);
    out.retain(|line| !line.starts_with(RUN_STYLE));
    out
}

/// Run style keys must be sheet-set style keys of the same kind.
fn assert_run_style_within_sheet(root: &EngineValue, what: &str) {
    let mut all = BTreeSet::new();
    all_paths(root, "", &mut all);
    let sheet: BTreeSet<&str> = all
        .iter()
        .filter_map(|line| line.strip_prefix(SHEET_STYLE))
        .collect();
    for line in all.iter().filter_map(|line| line.strip_prefix(RUN_STYLE)) {
        assert!(
            sheet.contains(line),
            "{what}: run style `{line}` is not a sheet style key"
        );
    }
}

fn reference() -> BTreeSet<String> {
    let path = concat!(
        env!("CARGO_MANIFEST_DIR"),
        "/tests/fixtures/photoshop_type_layout.txt"
    );
    std::fs::read_to_string(path)
        .expect("read photoshop_type_layout.txt")
        .lines()
        .filter(|line| !line.is_empty() && !line.starts_with('#'))
        .map(str::to_owned)
        .collect()
}

fn assert_same_layout(ours: &BTreeSet<String>, theirs: &BTreeSet<String>, what: &str) {
    let missing: Vec<_> = theirs.difference(ours).collect();
    let extra: Vec<_> = ours.difference(theirs).collect();
    assert!(
        missing.is_empty() && extra.is_empty(),
        "{what}: missing {missing:#?}\nextra {extra:#?}"
    );
}

fn skeleton(spec: &TypeSpec) -> EngineValue {
    parse_engine_data(&engine_data(spec, None, None)).expect("parses")
}

fn values_named<'a>(value: &'a EngineValue, name: &str, out: &mut Vec<&'a EngineValue>) {
    match value {
        EngineValue::Dict(items) => {
            for (key, child) in items {
                if key == name {
                    out.push(child);
                }
                values_named(child, name, out);
            }
        }
        EngineValue::List(items) => {
            for child in items {
                values_named(child, name, out);
            }
        }
        _ => {}
    }
}

fn has_key(root: &EngineValue, name: &str) -> bool {
    let mut out = Vec::new();
    values_named(root, name, &mut out);
    !out.is_empty()
}

fn read_style(tool: &TypeTool) -> pictura_core::TextStyle {
    decode_type_tool(&crate::encode_type_tool(tool))
        .expect("decodes")
        .style
        .expect("style")
}

/// A text descriptor holding `engine` as its EngineData and no private object.
fn descriptor_with_engine(engine: &[u8]) -> Vec<u8> {
    let mut raw = b"tdta".to_vec();
    raw.extend_from_slice(&(engine.len() as u32).to_be_bytes());
    raw.extend_from_slice(engine);
    write_descriptor(&object(
        "TxLr",
        vec![
            (key("Txt "), DescValue::Text("Hi\0".into())),
            (key("EngineData"), DescValue::Raw(raw)),
        ],
    ))
}

/// EngineData in the layout Pictura wrote before #1781.
const LEGACY: &[u8] = b"<< /EngineDict << /Editor << /Text (\xFE\xFF\x00H\x00i\x00\r) >> \
    /StyleRun << /DefaultRunData << /StyleSheet << /StyleSheetData << >> >> >> \
    /RunArray [ << /StyleSheet << /StyleSheetData << /Font 0 /FontSize 20.0 \
    /Language (French) /DiscretionaryLigatures true /Swash true \
    /FillColor << /Type 1 /Values [ 1.0 0.0 0.0 0.0 ] >> >> >> >> ] /RunLengthArray [ 3 ] >> \
    /ParagraphRun << /RunArray [ << /ParagraphSheet << /Properties << /Justification 0 >> >> \
    /Adjustments << /Axis [ 1.0 0.0 1.0 ] /XY [ 0.0 0.0 ] >> >> ] /RunLengthArray [ 3 ] >> >> \
    /ResourceDict << /FontSet [ << /Name (TimesNewRoman) /FontFamily (Times New Roman) \
    /FontStyle (Bold) /Script 0 /FontType 1 /Synthetic 0 >> ] >> >>";

#[test]
fn type_layout_matches_photoshop_reference() {
    let root = skeleton(&spec("Lorem Ipsum Pictura"));
    assert_same_layout(&layout(&root), &reference(), "point skeleton");
    assert_run_style_within_sheet(&root, "point skeleton");
}

/// The `TySh` payloads of a PSD's layers, found by their tagged-block header.
fn type_blocks(bytes: &[u8]) -> Vec<&[u8]> {
    let mut out = Vec::new();
    let mut from = 0;
    while let Some(at) = bytes[from..]
        .windows(8)
        .position(|w| w == b"8BIMTySh")
        .map(|i| from + i)
    {
        let len_at = at + 8;
        let Some(len) = bytes
            .get(len_at..len_at + 4)
            .map(|b| u32::from_be_bytes([b[0], b[1], b[2], b[3]]) as usize)
        else {
            break;
        };
        if let Some(data) = bytes.get(len_at + 4..len_at + 4 + len) {
            out.push(data);
        }
        from = len_at;
    }
    out
}

/// The line cache Photoshop fills and Pictura leaves for it to rebuild.
fn without_line_cache(layout: BTreeSet<String>) -> BTreeSet<String> {
    layout
        .into_iter()
        .filter(|line| !line.contains("/Lines/Children[]"))
        .collect()
}

#[test]
fn type_layout_matches_photoshop_corpus() {
    let Some(dir) = std::env::var_os("PICTURA_PSD_CORPUS") else {
        eprintln!("SKIP: PICTURA_PSD_CORPUS is not set");
        return;
    };
    let mut compared = 0;
    let mut entries: Vec<_> = std::fs::read_dir(&dir)
        .expect("read PICTURA_PSD_CORPUS")
        .filter_map(|entry| entry.ok().map(|e| e.path()))
        .filter(|p| p.extension().is_some_and(|e| e.eq_ignore_ascii_case("psd")))
        .collect();
    entries.sort();
    for file in entries {
        let bytes = std::fs::read(&file).expect("read corpus PSD");
        let saved_by_photoshop = bytes
            .windows(32)
            .any(|w| w == b"<xmp:CreatorTool>Adobe Photoshop");
        if !saved_by_photoshop {
            continue;
        }
        for block in type_blocks(&bytes) {
            let Some(theirs) = decode_type_tool(block)
                .and_then(|tool| existing_engine_tree(&tool.text_desc))
                .filter(|root| !written_by_earlier_pictura(root))
            else {
                continue;
            };
            let mut s = spec("Corpus");
            s.box_bounds = crate::type_shape::extract_box(&theirs);
            let ours = skeleton(&s);
            let what = format!("{} ({:?})", file.display(), s.box_bounds);
            assert_same_layout(
                &without_line_cache(layout(&ours)),
                &without_line_cache(layout(&theirs)),
                &what,
            );
            assert_run_style_within_sheet(&theirs, &what);
            compared += 1;
        }
    }
    assert!(compared > 0, "no Photoshop-saved type layer under {dir:?}");
}

#[test]
fn type_language_is_an_integer_index() {
    let mut s = spec("Bonjour");
    s.character.language = "French".into();
    let root = skeleton(&s);
    let mut languages = Vec::new();
    values_named(&root, "Language", &mut languages);
    assert!(!languages.is_empty());
    assert!(languages.iter().all(|v| **v == EngineValue::Int(0)));
    let tool = author_type_tool(&s, [0.0, -30.0, 100.0, 8.0], None, None);
    assert_eq!(read_style(&tool).character.language, "French");
}

#[test]
fn type_reauthor_keeps_photoshop_language_index() {
    let s = spec("Hallo");
    let mut root = skeleton(&s);
    let run = path(&root, &["EngineDict", "StyleRun", "RunArray"]).cloned();
    let Some(EngineValue::List(mut runs)) = run else {
        panic!("run array");
    };
    set_child(style_data_of(&mut runs[0]), "Language", EngineValue::Int(4));
    set_child(
        child(child(&mut root, "EngineDict"), "StyleRun"),
        "RunArray",
        EngineValue::List(runs),
    );
    let existing = descriptor_with_engine(&encode_engine_data(&root).expect("encodes"));
    let mut resized = s.clone();
    resized.character.size = 48.0;
    let merged = parse_engine_data(&engine_data(&resized, Some(&existing), None)).unwrap();
    let language = path(&merged, &["EngineDict", "StyleRun", "RunArray"])
        .and_then(|list| crate::engine_data::as_list(list).first())
        .and_then(|entry| path(entry, &["StyleSheet", "StyleSheetData", "Language"]))
        .cloned();
    assert_eq!(language, Some(EngineValue::Int(4)));
}

#[test]
fn type_private_style_survives_author_and_read() {
    let mut s = spec("Serif");
    s.character.font_family = "Times New Roman".into();
    s.character.font_style = "Bold".into();
    s.character.swash = true;
    s.character.fractions = true;
    let root = skeleton(&s);
    for name in ["FontFamily", "FontStyle", "Swash", "Fractions"] {
        assert!(!has_key(&root, name), "EngineData carries {name}");
    }
    let style = read_style(&author_type_tool(&s, [0.0, -30.0, 100.0, 8.0], None, None));
    assert_eq!(style.character.font_family, "Times New Roman");
    assert_eq!(style.character.font_style, "Bold");
    assert!(style.character.swash);
    assert!(style.character.fractions);
}

/// Rename every `/FontSet` face (other than `AdobeInvisFont`) to `face`, as
/// a third-party tool that keeps unknown descriptor keys would.
fn rename_faces(value: &mut EngineValue, face: &str) {
    match value {
        EngineValue::Dict(items) => {
            for (k, v) in items {
                if k == "FontSet" {
                    if let EngineValue::List(entries) = v {
                        for entry in entries {
                            if let EngineValue::Dict(fields) = entry {
                                for (name, value) in fields {
                                    if name == "Name"
                                        && !matches!(value, EngineValue::String(s) if s == "AdobeInvisFont")
                                    {
                                        *value = EngineValue::String(face.into());
                                    }
                                }
                            }
                        }
                    }
                } else {
                    rename_faces(v, face);
                }
            }
        }
        EngineValue::List(items) => items.iter_mut().for_each(|v| rename_faces(v, face)),
        _ => {}
    }
}

#[test]
fn type_private_style_ignored_after_font_rewrite() {
    let mut s = spec("Serif");
    s.character.font_family = "Times New Roman".into();
    s.character.font_style = "Bold".into();
    s.character.swash = true;
    let mut tool = author_type_tool(&s, [0.0, -30.0, 100.0, 8.0], None, None);
    let desc = tool.text_desc.as_slice().to_vec();
    let mut reader = crate::common::Reader::new(&desc);
    let DescValue::Object {
        name,
        class_id,
        mut items,
    } = crate::descriptor::read_descriptor(&mut reader).unwrap()
    else {
        panic!("text descriptor is an object");
    };
    for (k, v) in items.iter_mut() {
        if k.as_slice() == b"EngineData" {
            let DescValue::Raw(raw) = v else {
                panic!("raw EngineData")
            };
            let mut root = parse_engine_data(engine_data_payload(raw)).unwrap();
            rename_faces(&mut root, "ArialMT");
            let engine = encode_engine_data(&root).unwrap();
            let mut fresh = b"tdta".to_vec();
            fresh.extend_from_slice(&(engine.len() as u32).to_be_bytes());
            fresh.extend_from_slice(&engine);
            *raw = fresh;
        }
    }
    assert!(get_object_item(&items, TYPE_STYLE_KEY.as_bytes()).is_some());
    tool.text_desc = write_descriptor(&DescValue::Object {
        name,
        class_id,
        items,
    })
    .into();
    let c = read_style(&tool).character;
    assert_eq!(c.font_family, "ArialMT");
    assert!(!c.swash, "stale private object applied");
}

#[test]
fn type_legacy_block_still_reads() {
    let mut tool = author_type_tool(&spec("Hi"), [0.0, -30.0, 100.0, 8.0], None, None);
    tool.text_desc = descriptor_with_engine(LEGACY).into();
    let c = read_style(&tool).character;
    assert_eq!(c.font_family, "Times New Roman");
    assert_eq!(c.font_style, "Bold");
    assert_eq!(c.language, "French");
    assert!(c.discretionary_ligatures);
    assert!(c.swash);
}

#[test]
fn type_legacy_block_is_rebuilt_on_reauthor() {
    let s = spec("Hi");
    let existing = descriptor_with_engine(LEGACY);
    let rebuilt = parse_engine_data(&engine_data(&s, Some(&existing), None)).unwrap();
    assert!(!has_key(&rebuilt, "FontFamily"));
    assert_same_layout(&layout(&rebuilt), &layout(&skeleton(&s)), "rebuilt");
}

#[test]
fn type_tysh_rect_is_zero() {
    let mut boxed = spec("Box");
    boxed.box_bounds = Some([0.0, 0.0, 200.0, 120.0]);
    for (s, bounds) in [
        (spec("Point"), [0.0, -30.0, 100.0, 8.0]),
        (boxed, [0.0, 0.0, 200.0, 120.0]),
    ] {
        let bytes = crate::encode_type_tool(&author_type_tool(&s, bounds, None, None));
        assert_eq!(bytes[bytes.len() - 16..], [0u8; 16]);
    }
}
