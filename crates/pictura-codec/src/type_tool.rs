//! Decode a layer's preserved `TySh` block into the derived
//! [`pictura_core::TypeTool`] view.
//!
//! The raw block stays in `Layer.extra_blocks()` and is the source of truth for
//! re-emission; this module only parses the framing. The text and warp
//! descriptors are kept as their full version-16 bytes so an edited view can
//! re-encode framing-only (EngineData stays opaque inside those bytes). A
//! malformed block leaves the view unset rather than failing the document.

use pictura_core::warp::{TextWarp, WarpStyle};
use pictura_core::{
    AntiAlias, DynamicBlock, DynamicPosition, DynamicShape, DynamicText, LayerStack, TextStyle,
    TypeTool,
};

use crate::common::Reader;
use crate::descriptor::{self, get_object_item, DescValue};
use crate::engine_data::{extract_fonts, extract_style, parse_engine_data};

/// Resolve `TySh` for `layers` (and their children). Never fails: an absent or
/// unparseable block leaves `type_tool` unset.
#[cfg(test)]
pub(crate) fn resolve_type_tools(layers: &mut LayerStack) {
    resolve_type_tools_within(layers, &mut crate::budget::DecodeBudget::default())
        .expect("text views fit the default budget");
}

pub(crate) fn resolve_type_tools_within(
    layers: &mut LayerStack,
    budget: &mut crate::budget::DecodeBudget,
) -> Result<(), crate::PsdError> {
    for layer in layers.iter_mut() {
        crate::read::cancel::check()?;
        crate::stage_content::edit_layer_staged(layer, budget, |parts| {
            parts.type_tool = parts
                .extra_block(b"TySh")
                .and_then(|block| decode_type_tool(&block.data));
            Ok(())
        })?;
        if let Some(children) = layer.children_mut() {
            resolve_type_tools_within(children, budget)?;
        }
    }
    Ok(())
}

/// Parse the `TySh` payload: version-1 framing, transform, text and warp
/// descriptors, then four bounds. `ponytail:` bounds are `i32` per psd-tools;
/// The reference's table says "4 * 8" — switch if a real CS6 file disagrees.
pub(crate) fn decode_type_tool(data: &[u8]) -> Option<TypeTool> {
    let mut r = Reader::new(data);
    if r.u16().ok()? != 1 {
        return None;
    }
    let mut transform = [0f64; 6];
    for slot in &mut transform {
        *slot = f64::from_bits(r.u64().ok()?);
    }
    if r.u16().ok()? != 50 {
        return None;
    }
    let text_start = r.pos;
    let text_value = descriptor::read_descriptor(&mut r).ok()?;
    let text_desc = data.get(text_start..r.pos)?.to_vec();
    if r.u16().ok()? != 1 {
        return None;
    }
    let warp_start = r.pos;
    descriptor::read_descriptor(&mut r).ok()?;
    let warp_desc = data.get(warp_start..r.pos)?.to_vec();
    let bounds = [r.i32().ok()?, r.i32().ok()?, r.i32().ok()?, r.i32().ok()?];
    let (fonts, style, box_bounds) = engine_data_view(&text_value);
    Some(TypeTool {
        transform,
        text: extract_text(&text_value),
        bounds,
        text_desc: text_desc.into(),
        warp_desc: warp_desc.into(),
        fonts,
        style,
        vertical: is_vertical(&text_value),
        box_bounds,
        path: None,
    })
}

/// The items of a `TySh` text descriptor's private `picturaDynamicText`
/// object.
fn dynamic_items(text_desc: &[u8]) -> Option<Vec<(Vec<u8>, DescValue)>> {
    let Ok(DescValue::Object { items, .. }) =
        descriptor::read_descriptor(&mut Reader::new(text_desc))
    else {
        return None;
    };
    match get_object_item(&items, crate::type_write::DYNAMIC_TEXT_KEY.as_bytes()) {
        Some(DescValue::Object { items, .. }) => Some(items.clone()),
        _ => None,
    }
}

/// Pictura's Dynamic Text settings from a `TySh` text descriptor's private
/// `picturaDynamicText` object; `None` without one or with an unknown shape
/// (Block included: see [`decode_dynamic_block`]).
pub fn decode_dynamic_text(text_desc: &[u8]) -> Option<DynamicText> {
    let items = &dynamic_items(text_desc)?;
    let long = |name: &[u8]| match get_object_item(items, name) {
        Some(DescValue::Long(v)) => *v,
        _ => 0,
    };
    Some(DynamicText {
        shape: DynamicShape::from_id(long(b"shape"))?,
        position: DynamicPosition::from_id(long(b"position")),
        reverse: matches!(
            get_object_item(items, b"reverse"),
            Some(DescValue::Bool(true))
        ),
    })
}

/// Pictura's Dynamic Text Block gaps from the private `picturaDynamicText`
/// object; `None` without one or for another shape.
pub fn decode_dynamic_block(text_desc: &[u8]) -> Option<DynamicBlock> {
    let items = &dynamic_items(text_desc)?;
    if !matches!(
        get_object_item(items, b"shape"),
        Some(DescValue::Long(DynamicBlock::ID))
    ) {
        return None;
    }
    let double = |name: &[u8], default: f64| match get_object_item(items, name) {
        Some(DescValue::Double(v)) => *v,
        _ => default,
    };
    let defaults = DynamicBlock::default();
    Some(DynamicBlock::new(
        double(b"wordGap", defaults.word_gap),
        double(b"lineGap", defaults.line_gap),
    ))
}

/// `Type > Warp Text`'s settings from a `TySh` warp descriptor. A style type
/// cannot render (`warpCustom`, an unknown one) or a missing or malformed
/// descriptor reads as no warp; the bytes themselves stay on the tool.
pub fn decode_type_warp(warp_desc: &[u8]) -> TextWarp {
    let Ok(DescValue::Object { items, .. }) =
        descriptor::read_descriptor(&mut Reader::new(warp_desc))
    else {
        return TextWarp::default();
    };
    let style = match get_object_item(&items, b"warpStyle") {
        Some(DescValue::Enum { value, .. }) => std::str::from_utf8(value)
            .ok()
            .and_then(WarpStyle::parse)
            .filter(|style| style.is_preset()),
        _ => None,
    };
    let Some(style) = style else {
        return TextWarp::default();
    };
    // CS6 keeps every value within ±100 %; a file outside that range or not
    // finite is clamped (non-finite reads as 0) before it reaches geometry.
    let number = |key: &[u8]| {
        let v = match get_object_item(&items, key) {
            Some(DescValue::Double(v)) => *v,
            Some(DescValue::UnitFloat { value, .. }) => *value,
            Some(DescValue::Long(v)) => f64::from(*v),
            _ => 0.0,
        };
        if v.is_finite() {
            v.clamp(-100.0, 100.0)
        } else {
            0.0
        }
    };
    TextWarp {
        style,
        bend: number(b"warpValue"),
        h_distort: number(b"warpPerspective"),
        v_distort: number(b"warpPerspectiveOther"),
        vertical: matches!(
            get_object_item(&items, b"warpRotate"),
            Some(DescValue::Enum { value, .. }) if value == b"Vrtc"
        ),
    }
}

/// The text descriptor's `Ornt` enum is `Vrtc` for vertical type.
fn is_vertical(value: &DescValue) -> bool {
    let DescValue::Object { items, .. } = value else {
        return false;
    };
    matches!(get_object_item(items, b"Ornt"), Some(DescValue::Enum { value, .. }) if value == b"Vrtc")
}

/// Best-effort view of the `Txt ` descriptor's opaque `EngineData` blob; a
/// missing or malformed blob leaves the style unset rather than failing. The
/// anti-aliasing method comes from the descriptor's `AntA` enum when present,
/// overriding the EngineData `/AntiAlias` flag. The third value is paragraph
/// type's box, `None` for point type.
fn engine_data_view(text: &DescValue) -> (Vec<String>, Option<TextStyle>, Option<[f64; 4]>) {
    let DescValue::Object { items, .. } = text else {
        return (Vec::new(), None, None);
    };
    let Some(DescValue::Raw(raw)) = get_object_item(items, b"EngineData") else {
        return (Vec::new(), None, None);
    };
    let Ok(root) = parse_engine_data(engine_data_payload(raw)) else {
        return (Vec::new(), None, None);
    };
    let fonts = extract_fonts(&root);
    let mut style = extract_style(&root, &fonts);
    if let Some(anti_alias) = descriptor_ant_alias(items) {
        style.character.anti_alias = anti_alias;
    }
    if let Some(object) = get_object_item(items, crate::type_write::TYPE_STYLE_KEY.as_bytes()) {
        apply_type_style(object, style.font.as_deref(), &mut style.character);
    }
    if let Some(DescValue::List(objects)) =
        get_object_item(items, crate::type_write::TYPE_RUNS_KEY.as_bytes())
    {
        if objects.len() == style.runs.len() {
            for (object, run) in objects.iter().zip(&mut style.runs) {
                apply_type_style(object, run.font.as_deref(), &mut run.character);
            }
        }
    }
    for run in &mut style.runs {
        run.character.anti_alias = style.character.anti_alias;
    }
    style.runs = pictura_core::merge_runs(style.runs);
    (fonts, Some(style), crate::type_shape::extract_box(&root))
}

/// Overlay a private `picturaTypeStyle` object on the style EngineData gave: it holds what Photoshop's layout has no
/// key for. Without it (Photoshop files, earlier Pictura files) the EngineData
/// values stand. The object is stale, and ignored, when its `fontName` no
/// longer names `face`, the font EngineData's run uses: another tool
/// rewrote the font and kept the unknown key.
fn apply_type_style(object: &DescValue, face: Option<&str>, c: &mut pictura_core::CharacterAttrs) {
    let DescValue::Object { items, .. } = object else {
        return;
    };
    let text = |name: &[u8]| match get_object_item(items, name) {
        Some(DescValue::Text(value)) => Some(value.trim_end_matches('\0').to_string()),
        _ => None,
    };
    if text(b"fontName").as_deref() != Some(face.unwrap_or_default()) {
        return;
    }
    if let Some(family) = text(b"fontFamily").filter(|v| !v.is_empty()) {
        c.font_family = family;
    }
    if let Some(style) = text(b"fontStyle") {
        c.font_style = style;
    }
    if let Some(language) = text(b"language").filter(|v| !v.is_empty()) {
        c.language = language;
    }
    for (name, slot) in [
        (&b"contextualAlternates"[..], &mut c.contextual_alternates),
        (b"swash", &mut c.swash),
        (b"oldstyle", &mut c.oldstyle),
        (b"stylisticAlternates", &mut c.stylistic_alternates),
        (b"titlingAlternates", &mut c.titling_alternates),
        (b"ornaments", &mut c.ornaments),
        (b"ordinals", &mut c.ordinals),
        (b"fractions", &mut c.fractions),
    ] {
        if let Some(DescValue::Bool(value)) = get_object_item(items, name) {
            *slot = *value;
        }
    }
}

/// The `AntA` enum value as an [`AntiAlias`], if the descriptor carries one.
fn descriptor_ant_alias(items: &[(Vec<u8>, DescValue)]) -> Option<AntiAlias> {
    match get_object_item(items, b"AntA") {
        Some(DescValue::Enum { value, .. }) => ant_alias_value(value),
        _ => None,
    }
}

/// The CS6 `AntA` spelling of an anti-aliasing method.
pub(crate) fn ant_alias_spelling(method: AntiAlias) -> &'static str {
    match method {
        AntiAlias::None => "antiAliasNone",
        AntiAlias::Sharp => "antiAliasSharp",
        AntiAlias::Crisp => "antiAliasCrisp",
        AntiAlias::Strong => "antiAliasStrong",
        AntiAlias::Smooth => "antiAliasSmooth",
    }
}

/// The method an `AntA` enum value names, `None` for an unknown spelling.
pub(crate) fn ant_alias_value(value: &[u8]) -> Option<AntiAlias> {
    // ponytail: Crisp/Strong/Smooth spellings are inferred; validated against a
    // CS6-authored PSD in the type-style-model follow-up.
    match value {
        b"antiAliasNone" => Some(AntiAlias::None),
        b"antiAliasSharp" => Some(AntiAlias::Sharp),
        b"antiAliasCrisp" => Some(AntiAlias::Crisp),
        b"antiAliasStrong" => Some(AntiAlias::Strong),
        b"antiAliasSmooth" => Some(AntiAlias::Smooth),
        _ => None,
    }
}

/// `tdta` raw values are `ostype + u32 length + bytes`; other shapes pass
/// through so the parser can reject them.
pub(crate) fn engine_data_payload(raw: &[u8]) -> &[u8] {
    if raw.len() >= 8 && &raw[..4] == b"tdta" {
        let len = u32::from_be_bytes(raw[4..8].try_into().unwrap()) as usize;
        let end = (8 + len).min(raw.len());
        &raw[8..end]
    } else {
        raw
    }
}

/// Rebuild the `TySh` payload from a view: framing plus the preserved
/// descriptor bytes. Block padding is the tagged-block writer's job.
pub fn encode_type_tool(tool: &TypeTool) -> Vec<u8> {
    let mut out = Vec::new();
    out.extend_from_slice(&1u16.to_be_bytes());
    for value in tool.transform {
        out.extend_from_slice(&value.to_bits().to_be_bytes());
    }
    out.extend_from_slice(&50u16.to_be_bytes());
    out.extend_from_slice(&tool.text_desc);
    out.extend_from_slice(&1u16.to_be_bytes());
    out.extend_from_slice(&tool.warp_desc);
    for value in tool.bounds {
        out.extend_from_slice(&value.to_be_bytes());
    }
    out
}

fn extract_text(value: &DescValue) -> String {
    let DescValue::Object { items, .. } = value else {
        return String::new();
    };
    match get_object_item(items, b"Txt ") {
        // Photoshop null-terminates `Txt `.
        Some(DescValue::Text(text)) => text.trim_end_matches('\0').to_string(),
        _ => String::new(),
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::descriptor::write_descriptor;

    const TEXT: &str = "Hi\rThere";

    fn text_desc() -> Vec<u8> {
        write_descriptor(&DescValue::Object {
            name: String::new(),
            class_id: b"TxtX".to_vec(),
            items: vec![(b"Txt ".to_vec(), DescValue::Text(TEXT.into()))],
        })
    }

    fn empty_desc() -> Vec<u8> {
        write_descriptor(&DescValue::Object {
            name: String::new(),
            class_id: b"null".to_vec(),
            items: Vec::new(),
        })
    }

    fn tysh_from(text_desc: Vec<u8>) -> Vec<u8> {
        let mut data = Vec::new();
        data.extend_from_slice(&1u16.to_be_bytes());
        for value in [1.0f64, 0.0, 0.0, 1.0, 10.0, 20.0] {
            data.extend_from_slice(&value.to_bits().to_be_bytes());
        }
        data.extend_from_slice(&50u16.to_be_bytes());
        data.extend_from_slice(&text_desc);
        data.extend_from_slice(&1u16.to_be_bytes());
        data.extend_from_slice(&empty_desc());
        for value in [0i32, 0, 100, 50] {
            data.extend_from_slice(&value.to_be_bytes());
        }
        data
    }

    fn synthetic_tysh() -> Vec<u8> {
        tysh_from(text_desc())
    }

    /// A `Txt ` descriptor whose `EngineData` is a `tdta` raw blob with a
    /// first run that omits `Font`, so the default font index 1 resolves.
    fn engine_data_desc() -> Vec<u8> {
        let payload = b"<< /EngineDict << /StyleRun << /RunArray [ << /StyleSheet << \
            /StyleSheetData << /FontSize 150.0 /FillColor << /Values [ 1.0 1.0 1.0 1.0 ] >> \
            >> >> >> ] >> /ParagraphRun << /RunArray [ << /ParagraphSheet << /Properties << \
            /Justification 0 >> >> >> ] >> >> /ResourceDict << \
            /FontSet [ << /Name (AdobeInvisFont) >> << /Name (MyriadPro-Regular) >> ] \
            /StyleSheetSet [ << /StyleSheetData << /Font 1 /FontSize 12.0 >> >> ] >> >>";
        let mut raw = b"tdta".to_vec();
        raw.extend_from_slice(&(payload.len() as u32).to_be_bytes());
        raw.extend_from_slice(payload);
        write_descriptor(&DescValue::Object {
            name: String::new(),
            class_id: b"TxtX".to_vec(),
            items: vec![
                (b"Txt ".to_vec(), DescValue::Text(TEXT.into())),
                (b"EngineData".to_vec(), DescValue::Raw(raw)),
            ],
        })
    }

    /// A `Txt ` descriptor carrying `engine` as a `tdta` EngineData blob and an
    /// optional `AntA` enum value.
    fn text_desc_with(ant: Option<&str>, engine: &[u8]) -> Vec<u8> {
        let mut raw = b"tdta".to_vec();
        raw.extend_from_slice(&(engine.len() as u32).to_be_bytes());
        raw.extend_from_slice(engine);
        let mut items = vec![(b"Txt ".to_vec(), DescValue::Text(TEXT.into()))];
        if let Some(ant) = ant {
            items.push((
                b"AntA".to_vec(),
                DescValue::Enum {
                    kind: b"Annt".to_vec(),
                    value: ant.as_bytes().to_vec(),
                },
            ));
        }
        items.push((b"EngineData".to_vec(), DescValue::Raw(raw)));
        write_descriptor(&DescValue::Object {
            name: String::new(),
            class_id: b"TxtX".to_vec(),
            items,
        })
    }

    const ENGINE: &[u8] = b"<< /EngineDict << /Editor << /Text (\xFE\xFF\x00a\x00\r) >> \
        /StyleRun << /RunArray [ << /StyleSheet << /StyleSheetData << /FontSize 12.0 >> >> >> ] >> \
        /AntiAlias 0 >> /ResourceDict << /FontSet [] >> >>";

    #[test]
    fn descriptor_ant_alias_is_reported_over_the_flag() {
        let desc = text_desc_with(Some("antiAliasCrisp"), ENGINE);
        let tool = decode_type_tool(&tysh_from(desc)).expect("decodes");
        assert_eq!(
            tool.style.expect("style").character.anti_alias,
            AntiAlias::Crisp
        );
    }

    #[test]
    fn engine_data_flag_is_the_anti_alias_fallback() {
        let desc = text_desc_with(None, ENGINE);
        let tool = decode_type_tool(&tysh_from(desc)).expect("decodes");
        assert_eq!(
            tool.style.expect("style").character.anti_alias,
            AntiAlias::None
        );
    }

    #[test]
    fn malformed_engine_data_leaves_the_style_unset() {
        let desc = text_desc_with(None, b"<< /EngineDict /unterminated");
        let tool = decode_type_tool(&tysh_from(desc)).expect("decodes");
        assert_eq!(tool.text, TEXT);
        assert!(tool.style.is_none());
    }

    #[test]
    fn type_tool_decodes_transform_text_bounds() {
        let tool = decode_type_tool(&synthetic_tysh()).expect("decodes");
        assert_eq!(tool.transform, [1.0, 0.0, 0.0, 1.0, 10.0, 20.0]);
        assert_eq!(tool.text, TEXT);
        assert_eq!(tool.bounds, [0, 0, 100, 50]);
        assert_eq!(tool.text_desc, text_desc());
        assert_eq!(tool.warp_desc, empty_desc());
        assert!(tool.fonts.is_empty());
        assert!(tool.style.is_none(), "no EngineData leaves the style unset");
    }

    #[test]
    fn type_tool_reads_engine_data_style() {
        let tool = decode_type_tool(&tysh_from(engine_data_desc())).expect("decodes");
        assert_eq!(tool.fonts, ["AdobeInvisFont", "MyriadPro-Regular"]);
        let style = tool.style.expect("style decodes");
        assert_eq!(style.font.as_deref(), Some("MyriadPro-Regular"));
        assert_eq!(style.character.size, 150.0);
        assert_eq!(style.character.fill_color, [1.0, 1.0, 1.0, 1.0]);
        assert_eq!(style.paragraph.justify, pictura_core::Justify::Left);
    }

    #[test]
    fn type_tool_encode_decode_roundtrip() {
        let original = decode_type_tool(&synthetic_tysh()).expect("decodes");
        let reencoded = encode_type_tool(&original);
        assert_eq!(&reencoded[..2], &1u16.to_be_bytes(), "version 1");
        let text_version = u16::from_be_bytes(reencoded[50..52].try_into().unwrap());
        assert_eq!(text_version, 50, "u16 after the transform is 50");
        let back = decode_type_tool(&reencoded).expect("re-decodes");
        assert_eq!(back.transform, original.transform);
        assert_eq!(back.text, original.text);
        assert_eq!(back.bounds, original.bounds);
        assert_eq!(back.text_desc, original.text_desc);
        assert_eq!(back.warp_desc, original.warp_desc);
    }

    #[test]
    fn type_tool_missing_txt_yields_empty_text() {
        let mut data = Vec::new();
        data.extend_from_slice(&1u16.to_be_bytes());
        for value in [1.0f64, 0.0, 0.0, 1.0, 0.0, 0.0] {
            data.extend_from_slice(&value.to_bits().to_be_bytes());
        }
        data.extend_from_slice(&50u16.to_be_bytes());
        data.extend_from_slice(&empty_desc());
        data.extend_from_slice(&1u16.to_be_bytes());
        data.extend_from_slice(&empty_desc());
        for value in [1i32, 2, 3, 4] {
            data.extend_from_slice(&value.to_be_bytes());
        }
        let tool = decode_type_tool(&data).expect("decodes");
        assert_eq!(tool.text, "");
        assert_eq!(tool.bounds, [1, 2, 3, 4]);
    }

    #[test]
    fn type_tool_malformed_is_none() {
        assert!(decode_type_tool(&[]).is_none(), "empty");
        assert!(
            decode_type_tool(&synthetic_tysh()[..20]).is_none(),
            "truncated"
        );

        let mut bad_version = synthetic_tysh();
        bad_version[..2].copy_from_slice(&2u16.to_be_bytes());
        assert!(decode_type_tool(&bad_version).is_none(), "version != 1");

        let mut bytes = synthetic_tysh();
        let text_version_at = 2 + 6 * 8;
        bytes[text_version_at..text_version_at + 2].copy_from_slice(&49u16.to_be_bytes());
        assert!(decode_type_tool(&bytes).is_none(), "text version != 50");

        let mut layers =
            LayerStack::from_layers(vec![crate::layer_from_parts(pictura_core::LayerParts {
                extra_blocks: vec![pictura_core::LayerBlock {
                    key: *b"TySh",
                    data: bad_version.into(),
                }],
                ..Default::default()
            })]);
        resolve_type_tools(&mut layers);
        assert!(layers[0].type_tool().is_none(), "view stays unset");
        assert!(layers[0].is_type(), "kind detection stays presence-only");
    }

    fn warp_desc(style: &str, bend: f64, rotate: &str) -> Vec<u8> {
        let enumerated = |kind: &[u8], value: &str| DescValue::Enum {
            kind: kind.to_vec(),
            value: value.as_bytes().to_vec(),
        };
        write_descriptor(&DescValue::Object {
            name: String::new(),
            class_id: b"warp".to_vec(),
            items: vec![
                (b"warpStyle".to_vec(), enumerated(b"warpStyle", style)),
                (b"warpValue".to_vec(), DescValue::Double(bend)),
                (b"warpPerspective".to_vec(), DescValue::Double(0.0)),
                (b"warpPerspectiveOther".to_vec(), DescValue::Double(0.0)),
                (b"warpRotate".to_vec(), enumerated(b"Ornt", rotate)),
            ],
        })
    }

    #[test]
    fn decodes_the_warp_descriptor() {
        assert_eq!(
            decode_type_warp(&warp_desc("warpArc", 50.0, "Hrzn")),
            TextWarp {
                style: WarpStyle::Arc,
                bend: 50.0,
                ..TextWarp::default()
            }
        );
        assert_eq!(
            decode_type_warp(&warp_desc("warpCustom", 50.0, "Vrtc")),
            TextWarp::default()
        );
        assert_eq!(decode_type_warp(&empty_desc()), TextWarp::default());
        let wild = decode_type_warp(&warp_desc("warpArc", 1e308, "Hrzn"));
        assert_eq!(wild.bend, 100.0, "clamped to CS6's range");
        assert_eq!(
            decode_type_warp(&warp_desc("warpArc", f64::NAN, "Hrzn")).bend,
            0.0
        );
        assert_eq!(decode_type_warp(&[]), TextWarp::default());
    }
}
