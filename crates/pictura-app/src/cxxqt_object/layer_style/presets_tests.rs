use super::*;
use pictura_codec::action_descriptor::{ActionClass, ActionValue};
use pictura_codec::preset_library::{decode, encode_asl, Format, Style, StyleBlendOptions};

fn builtin(name: &str) -> StylePreset {
    let index = BUILTIN_STYLES
        .iter()
        .position(|(n, _)| *n == name)
        .expect("a default style");
    StylePreset::decode(&style_builtin_preset(index as i32)).expect("a style preset")
}

fn on(doc: &Document, effect: &str) -> bool {
    let layer = pictura_render::resolve_path(doc, "1").unwrap();
    pictura_render::layer_style_value(layer, &format!("{effect}.on")) == Some(1.0)
}

fn stroked() -> Document {
    let mut doc = thumbnail_document(32);
    let layer = pictura_render::resolve_path_mut(&mut doc, "1").unwrap();
    assert!(pictura_render::set_layer_style_value(
        layer,
        "stroke.on",
        1.0
    ));
    doc
}

#[test]
fn builtin_styles_each_carry_an_effect() {
    assert!(style_builtin_count() >= 8);
    for index in 0..style_builtin_count() {
        let name = style_builtin_name(index).to_string();
        let (_, values) = BUILTIN_STYLES[index as usize];
        let effect = values[0].0.trim_end_matches(".on");
        let mut doc = thumbnail_document(32);
        let preset = StylePreset::decode(&style_builtin_preset(index)).expect(&name);
        assert!(preset.apply(&mut doc, "1", false), "{name}");
        assert!(on(&doc, effect), "{name} turns {effect} on");
    }
    assert!(style_builtin_preset(style_builtin_count()).is_empty());
}

#[test]
fn style_replace_drops_other_effects() {
    let mut doc = stroked();
    assert!(builtin("Soft Shadow").apply(&mut doc, "1", false));
    assert!(on(&doc, "dropShadow"));
    assert!(!on(&doc, "stroke"));
}

#[test]
fn style_append_keeps_other_effects() {
    let mut doc = stroked();
    assert!(builtin("Soft Shadow").apply(&mut doc, "1", true));
    assert!(on(&doc, "dropShadow"));
    assert!(on(&doc, "stroke"));
    let layer = pictura_render::resolve_path(&doc, "1").unwrap();
    assert_eq!(
        pictura_render::layer_style_value(layer, "dropShadow.opacity"),
        Some(50.0)
    );
    // An effect the preset carries replaces the layer's own.
    assert!(builtin("Thin Black Stroke").apply(&mut doc, "1", true));
    let layer = pictura_render::resolve_path(&doc, "1").unwrap();
    assert_eq!(
        pictura_render::layer_style_instance_count(layer, "stroke"),
        1
    );
    assert_eq!(
        pictura_render::layer_style_value(layer, "stroke.size"),
        Some(1.0)
    );
}

#[test]
fn style_apply_refuses_background() {
    let mut doc = thumbnail_document(32);
    pictura_render::resolve_path_mut(&mut doc, "0")
        .unwrap()
        .background = true;
    let before = doc.clone();
    assert!(!builtin("Soft Shadow").apply(&mut doc, "0", false));
    assert!(!builtin("Soft Shadow").apply(&mut doc, "7", false));
    assert!(doc == before);
}

fn code(key: &[u8; 4]) -> ActionKey {
    ActionKey::Code(*key)
}

fn object(class: ActionKey, items: Vec<(ActionKey, ActionValue)>) -> ActionDescriptor {
    ActionDescriptor {
        name: String::new(),
        class: ActionClass {
            name: String::new(),
            id: class,
        },
        items,
    }
}

#[test]
fn style_apply_embeds_carried_patterns() {
    let tile = [9, 99, 199, 255, 50, 60, 70, 255];
    let record = pictura_codec::encode_rgba_pattern("Tile", "tile-id", 2, 1, &tile).unwrap();
    let mut opaque = (record.len() as u32).to_be_bytes().to_vec();
    opaque.extend(record);
    opaque.resize(opaque.len().next_multiple_of(4), 0);
    let pattern = object(
        code(b"Ptrn"),
        vec![(code(b"Idnt"), ActionValue::Text("tile-id".into()))],
    );
    let overlay = object(
        ActionKey::String(b"patternFill".to_vec()),
        vec![
            (code(b"enab"), ActionValue::Boolean(true)),
            (code(b"Ptrn"), ActionValue::Descriptor(Box::new(pattern))),
        ],
    );
    let lefx = object(
        code(b"Lefx"),
        vec![(
            ActionKey::String(b"patternFill".to_vec()),
            ActionValue::Descriptor(Box::new(overlay)),
        )],
    );
    let bytes = encode_native(&Library {
        kind: Kind::Styles,
        entries: vec![Preset {
            name: "Tiled".into(),
            payload: Payload::Style(Style {
                effects: Some(lefx),
                blend_options: None,
            }),
            opaque,
        }],
    })
    .unwrap();
    let mut doc = thumbnail_document(32);
    let preset = StylePreset::decode(&bytes).unwrap();
    assert!(preset.apply(&mut doc, "1", false));
    let embedded = pictura_codec::decode_patterns(&doc);
    let stored = embedded
        .iter()
        .find(|p| p.rgba == tile)
        .expect("the pattern is embedded");
    let layer = pictura_render::resolve_path(&doc, "1").unwrap();
    let mut style = layer_style_descriptor(layer).unwrap();
    assert!(rewrite_pattern_reference(
        &mut style,
        &stored.pattern_id,
        None
    ));
    let embedded_count = embedded.len();
    assert!(!preset.apply(&mut doc, "1", false));
    assert_eq!(pictura_codec::decode_patterns(&doc).len(), embedded_count);
}

#[test]
fn style_thumbnail_shows_the_effects() {
    let size = 64;
    let tint = style_preset_thumbnail(&style_builtin_preset(7), size);
    assert_eq!(style_builtin_name(7).to_string(), "Blue Tint");
    assert_eq!(tint.len(), (size * size * 4) as usize);
    let at = |x: i32, y: i32| {
        let i = ((y * size + x) * 4) as usize;
        [tint[i], tint[i + 1], tint[i + 2]]
    };
    assert_eq!(at(size / 2, size / 2), [0x30, 0x70, 0xD0]);
    assert_eq!(at(1, 1), [255, 255, 255]);
    assert!(style_preset_thumbnail(b"not a preset", size).is_empty());
}

fn blended_options() -> StyleBlendOptions {
    StyleBlendOptions {
        mode: pictura_core::BlendMode::Multiply,
        opacity: 50,
        fill_opacity: 25,
        knockout: pictura_core::Knockout::Deep,
        blend_clipped: false,
        blend_interior: true,
        transparency_shapes: false,
        layer_mask_hides_effects: true,
        vector_mask_hides_effects: true,
        blend_if: pictura_core::BlendIf {
            composite_source: (0, u16::from_be_bytes([200, 255])),
            composite_dest: (0, 65535),
            channel_ranges: Vec::new(),
        },
        restricted_channels: vec![1],
    }
}

fn blended_preset() -> Vec<u8> {
    let shadow = object(
        code(b"DrSh"),
        vec![
            (code(b"enab"), ActionValue::Boolean(true)),
            (
                ActionKey::String(b"present".to_vec()),
                ActionValue::Boolean(true),
            ),
        ],
    );
    let lefx = object(
        code(b"Lefx"),
        vec![(code(b"DrSh"), ActionValue::Descriptor(Box::new(shadow)))],
    );
    encode_native(&Library {
        kind: Kind::Styles,
        entries: vec![Preset {
            name: "Blended".into(),
            payload: Payload::Style(Style {
                effects: Some(lefx),
                blend_options: Some(blended_options().to_descriptor()),
            }),
            opaque: Vec::new(),
        }],
    })
    .unwrap()
}

#[test]
fn style_apply_replaces_blending_options() {
    let mut doc = stroked();
    let preset = StylePreset::decode(&blended_preset()).unwrap();
    assert!(preset.apply(&mut doc, "1", false));
    let layer = pictura_render::resolve_path(&doc, "1").unwrap();
    assert!(on(&doc, "dropShadow"));
    assert!(!on(&doc, "stroke"));
    assert_eq!(
        pictura_render::layer_style_value(layer, "blending.mode"),
        Some(3.0)
    );
    assert_eq!(
        pictura_render::layer_style_value(layer, "blending.opacity"),
        Some(50.0)
    );
    assert_eq!(
        pictura_render::layer_style_value(layer, "blending.fillOpacity"),
        Some(25.0)
    );
    assert_eq!(
        pictura_render::layer_style_value(layer, "blending.knockout"),
        Some(2.0)
    );
    assert_eq!(
        pictura_render::layer_style_value(layer, "blending.include1"),
        Some(0.0)
    );
    assert!(layer.blend_if.is_some());
    assert!(!preset.apply(&mut doc, "1", false), "already applied");
}

#[test]
fn style_append_keeps_blending_options() {
    let mut doc = stroked();
    let layer = pictura_render::resolve_path_mut(&mut doc, "1").unwrap();
    assert!(pictura_render::set_layer_style_value(
        layer,
        "blending.opacity",
        40.0
    ));
    let preset = StylePreset::decode(&blended_preset()).unwrap();
    assert!(preset.apply(&mut doc, "1", true));
    let layer = pictura_render::resolve_path(&doc, "1").unwrap();
    assert!(on(&doc, "dropShadow"));
    assert!(on(&doc, "stroke"));
    assert_eq!(
        pictura_render::layer_style_value(layer, "blending.opacity"),
        Some(40.0)
    );
    assert_eq!(
        pictura_render::layer_style_value(layer, "blending.mode"),
        Some(0.0)
    );
}

#[test]
fn style_apply_effects_only_keeps_blending() {
    let mut doc = stroked();
    let layer = pictura_render::resolve_path_mut(&mut doc, "1").unwrap();
    assert!(pictura_render::set_layer_style_value(
        layer,
        "blending.mode",
        3.0
    ));
    assert!(pictura_render::set_layer_style_value(
        layer,
        "blending.opacity",
        50.0
    ));
    assert!(builtin("Soft Shadow").apply(&mut doc, "1", false));
    let layer = pictura_render::resolve_path(&doc, "1").unwrap();
    assert!(on(&doc, "dropShadow"));
    assert_eq!(
        pictura_render::layer_style_value(layer, "blending.mode"),
        Some(3.0)
    );
    assert_eq!(
        pictura_render::layer_style_value(layer, "blending.opacity"),
        Some(50.0)
    );
}

#[test]
fn author_preset_respects_include_flags() {
    let mut doc = stroked();
    let layer = pictura_render::resolve_path_mut(&mut doc, "1").unwrap();
    assert!(pictura_render::set_layer_style_value(
        layer,
        "blending.mode",
        3.0
    ));
    let path = QString::from("1");
    let name = QString::from("Mine");
    let effects_only = super::super::imp::author_preset_from_doc(&doc, &path, &name, true, false)
        .expect("effects only");
    let preset = StylePreset::decode(&effects_only).unwrap();
    assert!(preset.blend_options.is_none());
    assert!(preset.style.is_some());

    let blend_only = super::super::imp::author_preset_from_doc(&doc, &path, &name, false, true)
        .expect("blend only");
    let preset = StylePreset::decode(&blend_only).unwrap();
    assert!(preset.style.is_none());
    assert!(preset.blend_options.is_some());

    let both =
        super::super::imp::author_preset_from_doc(&doc, &path, &name, true, true).expect("both");
    let preset = StylePreset::decode(&both).unwrap();
    assert!(preset.style.is_some());
    assert!(preset.blend_options.is_some());

    assert!(super::super::imp::author_preset_from_doc(&doc, &path, &name, false, false).is_none());
}

#[test]
fn style_blending_only_round_trips() {
    let mut doc = stroked();
    let layer = pictura_render::resolve_path_mut(&mut doc, "1").unwrap();
    assert!(pictura_render::set_layer_style_value(
        layer,
        "blending.mode",
        3.0
    ));
    let path = QString::from("1");
    let name = QString::from("Blend Only");
    let bytes = super::super::imp::author_preset_from_doc(&doc, &path, &name, false, true)
        .expect("blend only");
    let entry = decode(Kind::Styles, Format::Native, &bytes)
        .unwrap()
        .library
        .entries
        .remove(0);
    let file = encode_asl(&Library {
        kind: Kind::Styles,
        entries: vec![entry],
    })
    .unwrap();
    let decoded = decode(Kind::Styles, Format::Asl, &file).unwrap();
    assert!(decoded.diagnostics.is_empty(), "{:?}", decoded.diagnostics);
    let entry = decoded.library.entries[0].clone();
    let native = encode_native(&Library {
        kind: Kind::Styles,
        entries: vec![entry],
    })
    .unwrap();
    let mut target = thumbnail_document(32);
    let preset = StylePreset::decode(&native).unwrap();
    assert!(preset.apply(&mut target, "1", false));
    let layer = pictura_render::resolve_path(&target, "1").unwrap();
    assert!(!on(&target, "stroke"), "replace clears effects");
    assert_eq!(
        pictura_render::layer_style_value(layer, "blending.mode"),
        Some(3.0)
    );
}

#[test]
fn styles_set_round_trips_through_asl() {
    let entries: Vec<Preset> = (0..style_builtin_count())
        .map(|i| {
            decode(Kind::Styles, Format::Native, &style_builtin_preset(i))
                .unwrap()
                .library
                .entries
                .remove(0)
        })
        .collect();
    let file = encode_asl(&Library {
        kind: Kind::Styles,
        entries: entries.clone(),
    })
    .unwrap();
    let decoded = decode(Kind::Styles, Format::Asl, &file).unwrap();
    assert!(decoded.diagnostics.is_empty(), "{:?}", decoded.diagnostics);
    assert_eq!(decoded.library.entries.len(), entries.len());
    for (got, want) in decoded.library.entries.iter().zip(&entries) {
        assert_eq!(got.name, want.name);
        assert_eq!(got.payload, want.payload);
    }
}
