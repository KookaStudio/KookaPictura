use super::super::{
    default_effect, edit_layer_style_instances, layer_style_instance_count, layer_style_value,
    set_layer_style_value,
};
use super::*;
use pictura_core::{Channel, LayerBlock};

fn layer() -> Layer {
    let channels = [0, 1, 2, -1]
        .into_iter()
        .map(|id| Channel {
            id,
            data: vec![255; 16].into(),
        })
        .collect();
    pictura_codec::layer_from_parts(pictura_core::LayerParts {
        rect: pictura_core::PsdRect {
            top: 0,
            left: 0,
            bottom: 4,
            right: 4,
        },
        channels,
        ..Default::default()
    })
}

fn value(layer: &Layer, key: &str) -> f64 {
    layer_style_value(layer, key).unwrap()
}

#[test]
fn show_all_turns_every_instance_and_the_master_on() {
    let mut layer = layer();
    assert!(set_layer_style_value(&mut layer, "colorOverlay.on", 1.0));
    assert!(edit_layer_style_instances(
        &mut layer,
        "colorOverlay",
        0,
        "add"
    ));
    assert!(set_layer_style_value(&mut layer, "colorOverlay#1.on", 0.0));
    assert!(set_layer_style_value(&mut layer, "dropShadow.on", 1.0));
    assert!(set_layer_style_value(&mut layer, "dropShadow.on", 0.0));
    assert!(set_layer_style_value(&mut layer, "fx.visible", 0.0));
    assert!(edit_layer_style_list(&mut layer, "showAll"));
    for key in [
        "fx.visible",
        "colorOverlay.on",
        "colorOverlay#1.on",
        "dropShadow.on",
    ] {
        assert_eq!(value(&layer, key), 1.0, "{key}");
    }
    assert_eq!(value(&layer, "satin.exists"), 0.0);
    assert!(!edit_layer_style_list(&mut layer, "showAll"));
}

#[test]
fn delete_hidden_removes_off_instances_and_promotes_the_next() {
    let mut layer = layer();
    assert!(set_layer_style_value(&mut layer, "colorOverlay.on", 1.0));
    assert!(edit_layer_style_instances(
        &mut layer,
        "colorOverlay",
        0,
        "add"
    ));
    assert!(set_layer_style_value(
        &mut layer,
        "colorOverlay#1.color",
        255.0
    ));
    assert!(set_layer_style_value(&mut layer, "colorOverlay.on", 0.0));
    assert!(set_layer_style_value(&mut layer, "satin.on", 1.0));
    assert!(set_layer_style_value(&mut layer, "satin.on", 0.0));
    assert!(edit_layer_style_list(&mut layer, "deleteHidden"));
    assert_eq!(layer_style_instance_count(&layer, "colorOverlay"), 1);
    assert_eq!(value(&layer, "colorOverlay.color"), 255.0);
    assert_eq!(value(&layer, "colorOverlay.on"), 1.0);
    assert_eq!(value(&layer, "satin.exists"), 0.0);
    assert!(!edit_layer_style_list(&mut layer, "deleteHidden"));
    assert!(set_layer_style_value(&mut layer, "colorOverlay.on", 0.0));
    assert!(edit_layer_style_list(&mut layer, "deleteHidden"));
    assert!(
        read_style(&layer).is_none(),
        "the last effect takes the block"
    );
}

#[test]
fn reset_list_drops_only_off_extras() {
    let mut layer = layer();
    assert!(set_layer_style_value(&mut layer, "stroke.on", 1.0));
    assert!(edit_layer_style_instances(&mut layer, "stroke", 0, "add"));
    assert!(edit_layer_style_instances(&mut layer, "stroke", 0, "add"));
    assert!(set_layer_style_value(&mut layer, "stroke#1.on", 0.0));
    assert!(set_layer_style_value(&mut layer, "stroke#2.size", 9.0));
    assert!(set_layer_style_value(&mut layer, "stroke.on", 0.0));
    assert!(edit_layer_style_list(&mut layer, "resetList"));
    assert_eq!(layer_style_instance_count(&layer, "stroke"), 2);
    assert_eq!(value(&layer, "stroke.on"), 0.0, "the first row stays");
    assert_eq!(value(&layer, "stroke#1.size"), 9.0);
    assert!(!edit_layer_style_list(&mut layer, "resetList"));
}

#[test]
fn list_commands_leave_legacy_blocks_untouched() {
    for key in [*b"lmfx", *b"lrFX", *b"lfx2"] {
        let mut layer = layer();
        pictura_codec::edit_layer(&mut layer, |parts| {
            parts.extra_blocks.push(LayerBlock {
                key,
                data: vec![1, 2, 3].into(),
            })
        });
        for action in ["showAll", "deleteHidden", "resetList"] {
            assert!(!edit_layer_style_list(&mut layer, action));
            assert_eq!(layer.extra_block(&key).unwrap().data.as_ref(), [1, 2, 3]);
        }
    }
    let mut layer = layer();
    assert!(set_layer_style_value(&mut layer, "dropShadow.on", 1.0));
    assert!(!edit_layer_style_list(&mut layer, "sortAll"));
}

#[test]
fn field_defaults_are_the_new_effect_values() {
    assert!(layer_style_field_names("nope").is_empty());
    assert_eq!(layer_style_field_default("dropShadow", "nope"), None);
    for effect in EFFECTS {
        let names = layer_style_field_names(effect.name);
        assert!(!names.is_empty());
        let fresh = default_effect(effect);
        for name in names {
            let default = layer_style_field_default(effect.name, name).unwrap();
            let f = effect.fields.iter().find(|f| f.name == name).unwrap();
            if let Some(read) = super::super::read_field(&fresh, f) {
                assert!((read - default).abs() < 1e-6, "{}.{name}", effect.name);
            }
        }
    }
    assert_eq!(
        layer_style_field_default("colorOverlay", "opacity"),
        Some(100.0)
    );
    assert_eq!(
        layer_style_field_default("colorOverlay", "color"),
        Some(16_711_680.0)
    );
}
