//! Author a new type layer's `TySh` block from a [`TypeSpec`].
//!
//! The read side ([`crate::type_tool`]) keeps an opened file's descriptors
//! verbatim; a layer the Type tools create has none, so this writes them. The
//! text descriptor carries the string and the layer-level choices (orientation,
//! anti-aliasing, bounds); its `EngineData` is the text engine's own dump. That
//! dump has to be complete enough for Photoshop to build a live text object —
//! the run lengths must add up to the string, the run must name a font in the
//! font set — or it falls back to the pixels. `/Rendered` carries only the
//! shape (point or paragraph box, [`crate::type_shape`]); its line cache is
//! left for Photoshop to rebuild. The warp descriptor carries
//! `TypeSpec::warp`. The skeleton follows Photoshop CC 2015's key layout
//! ([`photoshop_layout`]); modelled data with no confirmed Photoshop key goes
//! in the text descriptor's private `picturaTypeStyle` object. Ported from
//! photorust's `core/src/psd/text_write.rs`.
//!
//! When the layer already has a text descriptor, its EngineData is parsed and
//! the modelled keys of the style runs, paragraph sheet, and text are
//! overwritten in place; every other key survives, each written run starting
//! from the original run it matches. With no parseable block, or one an earlier Pictura wrote in its own
//! layout, the from-scratch skeleton is emitted.

mod photoshop_layout;

use pictura_core::warp::{TextWarp, WarpStyle};
use pictura_core::{
    CharacterAttrs, CharacterRun, Composer, DynamicBlock, DynamicText, KerningMode, Leading,
    TypeSpec, TypeTool, DEFAULT_LANGUAGE,
};

use crate::descriptor::{get_object_item, write_descriptor, DescValue};
use crate::encode_engine_data;
use crate::engine_data::{
    as_list, as_str, extract_fonts, extract_style, get, parse_engine_data, EngineValue,
};
use crate::type_tool::{ant_alias_spelling, decode_type_tool, engine_data_payload};
use photoshop_layout::skeleton_engine_data;

/// `/Language` as an EngineData index. Only English: USA's (0) is known;
/// every language is written as it until Adobe's table is (#1785),
/// and the name rides in `picturaTypeStyle`.
const LANGUAGE_INDEX_DEFAULT: i64 = 0;

/// The `TySh` view for `spec`, decoded back from the bytes it encodes to so the
/// fonts and style match what a reopened file reports. `bounds` is the text box
/// relative to the origin: left, top, right, bottom. `existing` is the layer's
/// current text descriptor bytes, whose EngineData is merged over.
/// `font_name` is the face's PostScript name when the caller read one (a
/// reopened layer's `TextStyle::font`), so its `/FontSet` entry is matched
/// rather than duplicated.
pub fn author_type_tool(
    spec: &TypeSpec,
    bounds: [f64; 4],
    existing: Option<&[u8]>,
    font_name: Option<&str>,
) -> TypeTool {
    let mut tool = TypeTool {
        transform: [
            spec.matrix[0],
            spec.matrix[1],
            spec.matrix[2],
            spec.matrix[3],
            spec.origin.0,
            spec.origin.1,
        ],
        text: spec.text.clone(),
        // Photoshop writes the trailing four integers as zeros (#1781).
        bounds: [0; 4],
        text_desc: text_descriptor(spec, bounds, existing, font_name).into(),
        warp_desc: warp_descriptor(&spec.warp).into(),
        fonts: Vec::new(),
        style: None,
        vertical: spec.vertical,
        box_bounds: spec.box_bounds,
        // The tool's flip is the file's: the whole reversal, Dynamic Text's
        // Reverse Direction included (`picturaDynamicText` keeps that apart).
        path: spec.path.clone().map(|mut path| {
            path.flip = path.reversed();
            path
        }),
    };
    if let Some(decoded) = decode_type_tool(&crate::encode_type_tool(&tool)) {
        tool.fonts = decoded.fonts;
        tool.style = decoded.style;
    }
    // EngineData writes Optical as Metrics (see `merge_character`), so carry
    // the authored mode onto the decoded style for the open document.
    if let Some(style) = tool.style.as_mut() {
        if spec.character.kerning == KerningMode::Optical {
            style.character.kerning = KerningMode::Optical;
        }
        if style.runs.len() == spec.runs.len() {
            for (run, authored) in style.runs.iter_mut().zip(&spec.runs) {
                if authored.character.kerning == KerningMode::Optical {
                    run.character.kerning = KerningMode::Optical;
                }
            }
        }
    }
    tool
}

fn key(name: &str) -> Vec<u8> {
    name.as_bytes().to_vec()
}

fn enumerated(kind: &str, value: &str) -> DescValue {
    DescValue::Enum {
        kind: key(kind),
        value: key(value),
    }
}

fn object(class: &str, items: Vec<(Vec<u8>, DescValue)>) -> DescValue {
    DescValue::Object {
        name: String::new(),
        class_id: key(class),
        items,
    }
}

fn bounds_object(class: &str, bounds: [f64; 4]) -> DescValue {
    let items = ["Left", "Top ", "Rght", "Btom"]
        .iter()
        .zip(bounds)
        .map(|(name, value)| {
            (
                key(name),
                DescValue::UnitFloat {
                    unit: *b"#Pnt",
                    value,
                },
            )
        })
        .collect();
    object(class, items)
}

fn text_descriptor(
    spec: &TypeSpec,
    bounds: [f64; 4],
    existing: Option<&[u8]>,
    font_name: Option<&str>,
) -> Vec<u8> {
    let engine = engine_data(spec, existing, font_name);
    let mut raw = b"tdta".to_vec();
    raw.extend_from_slice(&(engine.len() as u32).to_be_bytes());
    raw.extend_from_slice(&engine);
    let mut items = vec![
        (
            key("Txt "),
            DescValue::Text(format!("{}\0", engine_text(&spec.text))),
        ),
        (key("textGridding"), enumerated("textGridding", "None")),
        (
            key("Ornt"),
            enumerated("Ornt", if spec.vertical { "Vrtc" } else { "Hrzn" }),
        ),
        // ponytail: the Crisp/Strong/Smooth `AntA` spellings are inferred;
        // validated against a CS6-authored PSD in the type-style-model
        // follow-up.
        (
            key("AntA"),
            enumerated("Annt", ant_alias_spelling(spec.character.anti_alias)),
        ),
        // Unwarped type occupies exactly its own box: the text's for
        // point type, the paragraph box for paragraph type.
        (key("bounds"), bounds_object("bounds", bounds)),
        (key("boundingBox"), bounds_object("boundingBox", bounds)),
        (key("TextIndex"), DescValue::Long(0)),
        (key("EngineData"), DescValue::Raw(raw)),
    ];
    let (face, faces) = written_faces(&engine);
    items.push((
        key(TYPE_STYLE_KEY),
        type_style_object(&spec.character, &face),
    ));
    if !spec.runs.is_empty() {
        let runs = spec.runs.iter().zip(&faces);
        items.push((
            key(TYPE_RUNS_KEY),
            DescValue::List(
                runs.map(|(run, face)| type_style_object(&run.character, face))
                    .collect(),
            ),
        ));
    }
    if let Some(dynamic) = spec.path.as_ref().and_then(|path| path.dynamic) {
        items.push((key(DYNAMIC_TEXT_KEY), dynamic_object(dynamic)));
    } else if let Some(block) = spec
        .block
        .filter(|_| spec.box_bounds.is_some() && spec.path.is_none())
    {
        items.push((key(DYNAMIC_TEXT_KEY), block_object(block)));
    }
    write_descriptor(&object("TxLr", items))
}

/// Pictura's private Dynamic Text settings in the text descriptor. Photoshop's
/// own encoding is undocumented; other readers ignore this key and see plain
/// type on a path.
pub(crate) const DYNAMIC_TEXT_KEY: &str = "picturaDynamicText";

/// Pictura's private style object in the text descriptor: the modelled
/// character data Photoshop's EngineData layout has no confirmed key for.
/// Other readers ignore it; Pictura's reader prefers it while `fontName`
/// still names the face EngineData's first run uses.
pub(crate) const TYPE_STYLE_KEY: &str = "picturaTypeStyle";

/// As [`TYPE_STYLE_KEY`], one object per run of text with several styles.
pub(crate) const TYPE_RUNS_KEY: &str = "picturaTypeRuns";

/// The faces EngineData's first style run and each of its runs name, as the
/// reader decodes them, so the private objects can tell when another tool has
/// changed the font.
fn written_faces(engine: &[u8]) -> (String, Vec<String>) {
    let Ok(root) = parse_engine_data(engine) else {
        return Default::default();
    };
    let style = extract_style(&root, &extract_fonts(&root));
    let runs = style.runs.into_iter();
    (
        style.font.unwrap_or_default(),
        runs.map(|run| run.font.unwrap_or_default()).collect(),
    )
}

/// The style runs to write over `body`: `spec`'s runs, or its one style, each
/// with its face's PostScript name. The last run counts the closing return.
fn written_runs<'a>(
    spec: &'a TypeSpec,
    font_name: Option<&str>,
    body: &str,
) -> Vec<(usize, String, &'a CharacterAttrs)> {
    let total = body.encode_utf16().count();
    let name = |known: Option<&str>, c: &CharacterAttrs| {
        known
            .map(str::to_owned)
            .unwrap_or_else(|| postscript_name(&c.font_family))
    };
    if spec.runs.is_empty() {
        let c = &spec.character;
        return vec![(total, name(font_name, c), c)];
    }
    let before: usize = spec.runs[..spec.runs.len() - 1].iter().map(|r| r.len).sum();
    let last = spec.runs.len() - 1;
    let written = |(i, run): (usize, &'a CharacterRun)| {
        let len = if i == last {
            total.saturating_sub(before)
        } else {
            run.len
        };
        (
            len,
            name(run.font.as_deref(), &run.character),
            &run.character,
        )
    };
    spec.runs.iter().enumerate().map(written).collect()
}

fn type_style_object(c: &CharacterAttrs, face: &str) -> DescValue {
    let text = |value: &str| DescValue::Text(format!("{value}\0"));
    object(
        TYPE_STYLE_KEY,
        vec![
            (key("fontName"), text(face)),
            (key("fontFamily"), text(&c.font_family)),
            (key("fontStyle"), text(&c.font_style)),
            (key("language"), text(&c.language)),
            (
                key("contextualAlternates"),
                DescValue::Bool(c.contextual_alternates),
            ),
            (key("swash"), DescValue::Bool(c.swash)),
            (key("oldstyle"), DescValue::Bool(c.oldstyle)),
            (
                key("stylisticAlternates"),
                DescValue::Bool(c.stylistic_alternates),
            ),
            (
                key("titlingAlternates"),
                DescValue::Bool(c.titling_alternates),
            ),
            (key("ornaments"), DescValue::Bool(c.ornaments)),
            (key("ordinals"), DescValue::Bool(c.ordinals)),
            (key("fractions"), DescValue::Bool(c.fractions)),
        ],
    )
}

fn dynamic_object(dynamic: DynamicText) -> DescValue {
    object(
        DYNAMIC_TEXT_KEY,
        vec![
            (key("shape"), DescValue::Long(dynamic.shape.id())),
            (key("position"), DescValue::Long(dynamic.position.id())),
            (key("reverse"), DescValue::Bool(dynamic.reverse)),
        ],
    )
}

fn block_object(block: DynamicBlock) -> DescValue {
    object(
        DYNAMIC_TEXT_KEY,
        vec![
            (key("shape"), DescValue::Long(DynamicBlock::ID)),
            (key("wordGap"), DescValue::Double(block.word_gap)),
            (key("lineGap"), DescValue::Double(block.line_gap)),
        ],
    )
}

/// `Type > Warp Text`'s descriptor. A style type cannot carry (custom) is
/// written as none.
fn warp_descriptor(warp: &TextWarp) -> Vec<u8> {
    let style = if warp.style.is_preset() {
        warp.style
    } else {
        WarpStyle::None
    };
    write_descriptor(&object(
        "warp",
        vec![
            (key("warpStyle"), enumerated("warpStyle", style.psd_name())),
            (key("warpValue"), DescValue::Double(warp.bend)),
            (key("warpPerspective"), DescValue::Double(warp.h_distort)),
            (
                key("warpPerspectiveOther"),
                DescValue::Double(warp.v_distort),
            ),
            (
                key("warpRotate"),
                enumerated("Ornt", if warp.vertical { "Vrtc" } else { "Hrzn" }),
            ),
        ],
    ))
}

/// Line breaks as the engine wants them: carriage returns only. A `\n` left in
/// the string shows in Photoshop as a missing-glyph box.
fn engine_text(text: &str) -> String {
    text.replace("\r\n", "\r").replace('\n', "\r")
}

/// EngineData's `/Text`, which always ends in a paragraph-closing `\r` that the
/// descriptor's `Txt ` does not carry; the run lengths count it.
fn engine_body(text: &str) -> String {
    let mut body = engine_text(text);
    if !body.ends_with('\r') {
        body.push('\r');
    }
    body
}

/// The EngineData for a re-set layer: merge over the existing tree when one
/// parses, else the complete skeleton.
fn engine_data(spec: &TypeSpec, existing: Option<&[u8]>, font_name: Option<&str>) -> Vec<u8> {
    let existing = existing
        .and_then(existing_engine_tree)
        .filter(|root| !written_by_earlier_pictura(root));
    if let Some(root) = existing {
        let mut root = root;
        merge_engine_data(&mut root, spec, font_name);
        // A parsed tree is bounded by the parser's depth cap, so encoding it
        // cannot exceed the encoder's cap; fall back to the skeleton only if a
        // programmatic tree ever did.
        if let Ok(bytes) = encode_engine_data(&root) {
            return bytes;
        }
    }
    skeleton_engine_data(spec, font_name)
}

/// Whether a block is in the layout Pictura wrote before #1781: its font set
/// entries carry `FontFamily`, which Photoshop never writes. Every key of such
/// a block is modelled, so it is rebuilt rather than merged.
fn written_by_earlier_pictura(root: &EngineValue) -> bool {
    ["ResourceDict", "DocumentResources"]
        .into_iter()
        .any(|container| {
            matches!(
                crate::engine_data::path(root, &[container, "FontSet"]),
                Some(EngineValue::List(entries))
                    if entries.iter().any(|entry| get(entry, "FontFamily").is_some())
            )
        })
}

/// The parsed EngineData of a text descriptor, or `None` when the descriptor or
/// its EngineData is missing or unparseable.
pub(crate) fn existing_engine_tree(text_desc: &[u8]) -> Option<EngineValue> {
    let mut reader = crate::common::Reader::new(text_desc);
    let value = crate::descriptor::read_descriptor(&mut reader).ok()?;
    let DescValue::Object { items, .. } = value else {
        return None;
    };
    let DescValue::Raw(raw) = get_object_item(&items, b"EngineData")? else {
        return None;
    };
    parse_engine_data(engine_data_payload(raw)).ok()
}

/// Whether this type layer's runs can be reproduced by a single style.
pub fn type_tool_has_uniform_runs(tool: &TypeTool) -> bool {
    uniform(tool, &["StyleRun", "ParagraphRun"])
}

/// Whether this type layer's paragraphs all share one style.
pub fn type_tool_has_uniform_paragraphs(tool: &TypeTool) -> bool {
    uniform(tool, &["ParagraphRun"])
}

fn uniform(tool: &TypeTool, keys: &[&str]) -> bool {
    let Some(root) = existing_engine_tree(&tool.text_desc) else {
        return false;
    };
    keys.iter().all(|key| {
        let Some(EngineValue::List(runs)) =
            crate::engine_data::path(&root, &["EngineDict", key, "RunArray"])
        else {
            return false;
        };
        runs.first()
            .is_some_and(|first| runs.iter().all(|run| run == first))
    })
}

/// Overwrite the modelled keys of the parsed tree, preserving every unmodeled
/// one; rebuild the style and paragraph runs to match the text.
fn merge_engine_data(root: &mut EngineValue, spec: &TypeSpec, font_name: Option<&str>) {
    let body = engine_body(&spec.text);
    let runs: Vec<(usize, i64, &CharacterAttrs)> = written_runs(spec, font_name, &body)
        .into_iter()
        .map(|(len, font, c)| (len, ensure_font(root, &font), c))
        .collect();
    let font_index = runs[0].1;
    let para_lengths: Vec<i64> = paragraph_lengths(&body)
        .into_iter()
        .map(|n| n as i64)
        .collect();

    let engine = child(root, "EngineDict");
    set_child(
        child(engine, "Editor"),
        "Text",
        EngineValue::String(body.clone()),
    );
    set_child(
        engine,
        "AntiAlias",
        EngineValue::Int(spec.character.anti_alias.index() as i64),
    );
    set_child(
        engine,
        "UseFractionalGlyphWidths",
        EngineValue::Bool(spec.character.fractional_widths),
    );
    set_child(
        engine,
        "Rendered",
        crate::type_shape::rendered(spec.box_bounds, spec.paragraph.direction.index()),
    );

    let style_run = child(engine, "StyleRun");
    let templates = run_templates(style_run, &runs);
    let entries = templates
        .into_iter()
        .zip(&runs)
        .map(|(mut entry, (_, font, c))| {
            merge_character(style_data_of(&mut entry), c, *font);
            entry
        })
        .collect();
    set_child(style_run, "RunArray", EngineValue::List(entries));
    set_child(
        style_run,
        "RunLengthArray",
        EngineValue::List(
            runs.iter()
                .map(|(len, ..)| EngineValue::Int(*len as i64))
                .collect(),
        ),
    );

    let para_run = child(engine, "ParagraphRun");
    let para_template = {
        let entry = first_entry(para_run);
        merge_paragraph(paragraph_props_of(entry), spec);
        entry.clone()
    };
    let count = para_lengths.len().max(1);
    set_child(
        para_run,
        "RunArray",
        EngineValue::List(vec![para_template; count]),
    );
    set_child(
        para_run,
        "RunLengthArray",
        EngineValue::List(para_lengths.iter().map(|n| EngineValue::Int(*n)).collect()),
    );

    for container in ["ResourceDict", "DocumentResources"] {
        let Some(res) = dict_get_mut(root, container) else {
            continue;
        };
        if let Some(data) = set_style_data(res, "StyleSheetSet") {
            merge_character(data, &spec.character, font_index);
        }
        if let Some(props) = set_paragraph_props(res, "ParagraphSheetSet") {
            merge_paragraph(props, spec);
        }
    }
}

/// The original run each of `runs` starts from: its namesake when no run was
/// added or removed, else the one that covered its first character.
fn run_templates(
    style_run: &mut EngineValue,
    runs: &[(usize, i64, &CharacterAttrs)],
) -> Vec<EngineValue> {
    first_entry(style_run);
    let original = get(style_run, "RunArray").map_or(&[][..], as_list);
    let lengths = get(style_run, "RunLengthArray").map_or(&[][..], as_list);
    if runs.len() == original.len() || original.len() == 1 {
        let entry = |i: usize| original[i.min(original.len() - 1)].clone();
        return (0..runs.len()).map(entry).collect();
    }
    let mut ends = Vec::new();
    for len in lengths {
        let len = match len {
            EngineValue::Int(n) => usize::try_from(*n).unwrap_or(0),
            _ => 0,
        };
        ends.push(ends.last().copied().unwrap_or(0) + len);
    }
    let mut start = 0;
    runs.iter()
        .map(|(len, ..)| {
            let covering = ends.iter().position(|end| start < *end);
            start += len;
            original[covering.unwrap_or(original.len()).min(original.len() - 1)].clone()
        })
        .collect()
}

/// Overwrite the modelled character keys of one `StyleSheetData`, preserving
/// the rest.
fn merge_character(data: &mut EngineValue, c: &CharacterAttrs, font_index: i64) {
    set_child(data, "Font", EngineValue::Int(font_index));
    set_child(data, "FontSize", EngineValue::Double(c.size));
    match c.leading {
        Leading::Auto => {
            set_child(data, "AutoLeading", EngineValue::Bool(true));
            set_child(data, "Leading", EngineValue::Double(c.size * 1.2));
        }
        Leading::Fixed(value) => {
            set_child(data, "AutoLeading", EngineValue::Bool(false));
            set_child(data, "Leading", EngineValue::Double(value));
        }
    }
    // Tracking is 1/1000 em, an integer in EngineData (psd-tools `tracking`).
    set_child(
        data,
        "Tracking",
        EngineValue::Int(c.tracking.round() as i64),
    );
    let (auto_kerning, kerning) = match c.kerning {
        KerningMode::Manual(value) => (false, value),
        // ponytail: EngineData has no groundable Optical key; it reopens as Metrics.
        KerningMode::Metrics | KerningMode::Optical => (true, 0),
    };
    set_child(data, "Kerning", EngineValue::Int(kerning as i64));
    set_child(data, "AutoKerning", EngineValue::Bool(auto_kerning));
    set_child(
        data,
        "HorizontalScale",
        EngineValue::Double(c.horizontal_scale / 100.0),
    );
    set_child(
        data,
        "VerticalScale",
        EngineValue::Double(c.vertical_scale / 100.0),
    );
    set_child(data, "BaselineShift", EngineValue::Double(c.baseline_shift));
    set_child(data, "Tsume", EngineValue::Double(c.tsume));
    let language = language_index(get(data, "Language"), &c.language);
    set_child(data, "Language", EngineValue::Int(language));
    set_child(data, "FontCaps", EngineValue::Int(font_caps(c)));
    set_child(data, "FontBaseline", EngineValue::Int(font_baseline(c)));
    set_child(data, "Underline", EngineValue::Bool(c.underline));
    set_child(data, "Strikethrough", EngineValue::Bool(c.strikethrough));
    set_child(data, "FauxBold", EngineValue::Bool(c.faux_bold));
    set_child(data, "FauxItalic", EngineValue::Bool(c.faux_italic));
    // The other OpenType toggles have no confirmed Photoshop key and ride in
    // `picturaTypeStyle`; `vertical_roman_alignment` is not encoded at all.
    set_child(data, "Ligatures", EngineValue::Bool(c.standard_ligatures));
    set_child(
        data,
        "DLigatures",
        EngineValue::Bool(c.discretionary_ligatures),
    );
    let mut fill = EngineValue::Dict(Vec::new());
    set_child(&mut fill, "Type", EngineValue::Int(1));
    set_child(
        &mut fill,
        "Values",
        EngineValue::List(
            c.fill_color
                .iter()
                .map(|v| EngineValue::Double(*v))
                .collect(),
        ),
    );
    set_child(data, "FillColor", fill);
}

/// Overwrite the modelled paragraph keys of one `Properties`, preserving the
/// rest.
fn merge_paragraph(props: &mut EngineValue, spec: &TypeSpec) {
    let p = &spec.paragraph;
    set_child(
        props,
        "Justification",
        EngineValue::Int(p.justify.index() as i64),
    );
    set_child(
        props,
        "FirstLineIndent",
        EngineValue::Double(p.first_line_indent),
    );
    set_child(props, "StartIndent", EngineValue::Double(p.start_indent));
    set_child(props, "EndIndent", EngineValue::Double(p.end_indent));
    set_child(props, "SpaceBefore", EngineValue::Double(p.space_before));
    set_child(props, "SpaceAfter", EngineValue::Double(p.space_after));
    set_child(props, "AutoHyphenate", EngineValue::Bool(p.hyphenate));
    set_child(props, "Hanging", EngineValue::Bool(p.hanging));
    // ponytail: `hyphenate_caps` stays in the model (its EngineData key is not
    // confirmed); the rest of the hyphenation dictionary is authored.
    set_child(
        props,
        "HyphenatedWordSize",
        EngineValue::Int(i64::from(p.hyphenate_word_size)),
    );
    set_child(
        props,
        "PreHyphen",
        EngineValue::Int(i64::from(p.hyphenate_pre)),
    );
    set_child(
        props,
        "PostHyphen",
        EngineValue::Int(i64::from(p.hyphenate_post)),
    );
    set_child(
        props,
        "ConsecutiveHyphens",
        EngineValue::Int(i64::from(p.hyphen_limit)),
    );
    set_child(props, "Zone", EngineValue::Double(p.hyphenation_zone));
    set_child(
        props,
        "AutoLeading",
        EngineValue::Double(p.auto_leading / 100.0),
    );
    for (key, values) in [
        ("WordSpacing", p.word_spacing),
        ("LetterSpacing", p.letter_spacing),
        ("GlyphSpacing", p.glyph_spacing),
    ] {
        set_child(
            props,
            key,
            EngineValue::List(values.iter().map(|v| EngineValue::Double(*v)).collect()),
        );
    }
    // `/LeadingType` has no model field: a merge must preserve the existing
    // value. The from-scratch skeleton writes the constant 0.
    set_child(
        props,
        "EveryLineComposer",
        EngineValue::Bool(p.composer == Composer::EveryLine),
    );
}

/// The `/Language` index to write: an existing index is kept while the
/// language is the default (all an index other than 0 decodes to), so a
/// Photoshop layer's language survives a re-save; any other choice writes 0.
fn language_index(existing: Option<&EngineValue>, language: &str) -> i64 {
    match existing {
        Some(EngineValue::Int(index)) if language == DEFAULT_LANGUAGE => *index,
        _ => LANGUAGE_INDEX_DEFAULT,
    }
}

fn font_caps(c: &CharacterAttrs) -> i64 {
    if c.all_caps {
        2
    } else if c.small_caps {
        1
    } else {
        0
    }
}

fn font_baseline(c: &CharacterAttrs) -> i64 {
    if c.superscript {
        1
    } else if c.subscript {
        2
    } else {
        0
    }
}

/// The `FontSet` the reader resolves `/Font` against: the first of
/// `ResourceDict`, then `DocumentResources`, that carries one; created under
/// `ResourceDict` when neither does. `extract_fonts` makes the same choice, so
/// an index into this list names the face the reader sees.
fn reader_font_set(root: &mut EngineValue) -> &mut EngineValue {
    let container = ["ResourceDict", "DocumentResources"]
        .into_iter()
        .find(|name| get(root, name).and_then(|c| get(c, "FontSet")).is_some())
        .unwrap_or("ResourceDict");
    let set = child(child(root, container), "FontSet");
    if !matches!(set, EngineValue::List(_)) {
        *set = EngineValue::List(Vec::new());
    }
    set
}

/// The index of the face in the reader's `FontSet`, matched on its `/Name`
/// (the PostScript name). An absent face is appended, after Photoshop's
/// `AdobeInvisFont` when the set was empty, so the run can always name it.
fn ensure_font(root: &mut EngineValue, name: &str) -> i64 {
    let set = reader_font_set(root);
    let EngineValue::List(items) = set else {
        unreachable!()
    };
    if let Some(index) = items
        .iter()
        .position(|entry| get(entry, "Name").and_then(as_str) == Some(name))
    {
        return index as i64;
    }
    let entry = |name: &str| {
        let mut entry = EngineValue::Dict(Vec::new());
        set_child(&mut entry, "Name", EngineValue::String(name.to_string()));
        set_child(&mut entry, "Script", EngineValue::Int(0));
        set_child(&mut entry, "FontType", EngineValue::Int(0));
        set_child(&mut entry, "Synthetic", EngineValue::Int(0));
        entry
    };
    if items.is_empty() {
        items.push(entry("AdobeInvisFont"));
    }
    items.push(entry(name));
    items.len() as i64 - 1
}

fn dict_get_mut<'a>(value: &'a mut EngineValue, key: &str) -> Option<&'a mut EngineValue> {
    match value {
        EngineValue::Dict(items) => items
            .iter_mut()
            .find(|(k, _)| k == key)
            .map(|(_, value)| value),
        _ => None,
    }
}

/// Get `parent[key]`, creating a dict entry when it is absent.
fn child<'a>(parent: &'a mut EngineValue, key: &str) -> &'a mut EngineValue {
    if !matches!(parent, EngineValue::Dict(_)) {
        *parent = EngineValue::Dict(Vec::new());
    }
    if dict_get_mut(parent, key).is_none() {
        if let EngineValue::Dict(items) = parent {
            items.push((key.to_string(), EngineValue::Dict(Vec::new())));
        }
    }
    dict_get_mut(parent, key).unwrap()
}

fn set_child(parent: &mut EngineValue, key: &str, value: EngineValue) {
    if let EngineValue::Dict(items) = parent {
        match items.iter_mut().find(|(k, _)| k == key) {
            Some((_, slot)) => *slot = value,
            None => items.push((key.to_string(), value)),
        }
    }
}

/// The first `RunArray` entry, creating the run when the array is absent.
fn first_entry(run: &mut EngineValue) -> &mut EngineValue {
    let list = child(run, "RunArray");
    if !matches!(list, EngineValue::List(_)) {
        *list = EngineValue::List(Vec::new());
    }
    let EngineValue::List(items) = list else {
        unreachable!()
    };
    if items.is_empty() {
        items.push(EngineValue::Dict(Vec::new()));
    }
    &mut items[0]
}

fn style_data_of(entry: &mut EngineValue) -> &mut EngineValue {
    child(child(entry, "StyleSheet"), "StyleSheetData")
}

fn paragraph_props_of(entry: &mut EngineValue) -> &mut EngineValue {
    child(child(entry, "ParagraphSheet"), "Properties")
}

fn first_existing<'a>(res: &'a mut EngineValue, key: &str) -> Option<&'a mut EngineValue> {
    match dict_get_mut(res, key) {
        Some(EngineValue::List(items)) => items.first_mut(),
        _ => None,
    }
}

/// The `StyleSheetData` of a `StyleSheetSet` entry, `None` when absent. The
/// entry either holds `/StyleSheetData` directly or nests it under
/// `/StyleSheet`.
fn set_style_data<'a>(res: &'a mut EngineValue, key: &str) -> Option<&'a mut EngineValue> {
    let entry = first_existing(res, key)?;
    if get(entry, "StyleSheetData").is_some() {
        return dict_get_mut(entry, "StyleSheetData");
    }
    dict_get_mut(entry, "StyleSheet").and_then(|sheet| dict_get_mut(sheet, "StyleSheetData"))
}

/// The `Properties` of a `ParagraphSheetSet` entry, `None` when absent; the
/// entry either holds `/Properties` directly or nests it under
/// `/ParagraphSheet`.
fn set_paragraph_props<'a>(res: &'a mut EngineValue, key: &str) -> Option<&'a mut EngineValue> {
    let entry = first_existing(res, key)?;
    if get(entry, "Properties").is_some() {
        return dict_get_mut(entry, "Properties");
    }
    dict_get_mut(entry, "ParagraphSheet").and_then(|sheet| dict_get_mut(sheet, "Properties"))
}

/// A family as one PostScript name: whitespace dropped, so `Times New Roman`
/// is `TimesNewRoman`. ponytail: a heuristic — a family whose real PostScript
/// name differs (`TimesNewRomanPSMT`) is substituted on reopening in Photoshop.
fn postscript_name(family: &str) -> String {
    let name: String = family.chars().filter(|c| !c.is_whitespace()).collect();
    if name.is_empty() {
        "Helvetica".to_string()
    } else {
        name
    }
}

/// Paragraph lengths in UTF-16 units, each including its closing `\r`, so they
/// add up to the whole body — the property Photoshop checks.
fn paragraph_lengths(body: &str) -> Vec<usize> {
    let mut lengths = Vec::new();
    let mut current = 0;
    for c in body.chars() {
        current += c.len_utf16();
        if c == '\r' {
            lengths.push(current);
            current = 0;
        }
    }
    if current > 0 || lengths.is_empty() {
        lengths.push(current);
    }
    lengths
}

#[cfg(test)]
#[path = "type_write/tests.rs"]
mod tests;

#[cfg(test)]
#[path = "type_write/layout_tests.rs"]
mod layout_tests;
