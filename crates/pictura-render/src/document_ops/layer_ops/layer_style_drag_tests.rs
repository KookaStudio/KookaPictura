use super::*;
use pictura_core::{BitDepth, Channel, ColorMode, LockFlags, PsdRect};

fn pixel_layer(name: &str) -> Layer {
    let rect = PsdRect {
        top: 0,
        left: 0,
        bottom: 4,
        right: 4,
    };
    let channels = [0, 1, 2, -1]
        .into_iter()
        .map(|id| Channel {
            id,
            data: vec![200; 16].into(),
        })
        .collect();
    pictura_codec::layer_from_parts(pictura_core::LayerParts {
        name: name.into(),
        rect,
        opacity: 255,
        fill: 255,
        visible: true,
        channels,
        ..Default::default()
    })
}

/// `"0"` Backdrop, `"1"` A (Drop Shadow distance 6 + Stroke), `"2"` B, `"3"` C.
fn doc() -> Document {
    let mut d = Document::new(8, 8, ColorMode::Rgb, BitDepth::Eight);
    d.layers = pictura_core::LayerStack::from_layers(vec![
        pixel_layer("Backdrop"),
        pixel_layer("A"),
        pixel_layer("B"),
        pixel_layer("C"),
    ]);
    let a = layer_mut(&mut d, "1");
    set(a, "dropShadow.on", 1.0);
    set(a, "dropShadow.distance", 6.0);
    set(a, "stroke.on", 1.0);
    d
}

fn layer_mut<'a>(d: &'a mut Document, path: &str) -> &'a mut Layer {
    resolve_path_mut(d, path).unwrap()
}

fn layer<'a>(d: &'a Document, path: &str) -> &'a Layer {
    resolve_path(d, path).unwrap()
}

fn set(layer: &mut Layer, key: &str, value: f64) {
    assert!(set_layer_style_value(layer, key, value), "{key} = {value}");
}

fn has(d: &Document, path: &str, effect: &str) -> bool {
    layer_style_value(layer(d, path), &format!("{effect}.exists")) == Some(1.0)
}

fn value(d: &Document, path: &str, key: &str) -> f64 {
    layer_style_value(layer(d, path), key).unwrap()
}

#[test]
fn move_single_effect_between_layers() {
    let mut d = doc();
    assert!(move_layer_effects(&mut d, "1", "dropShadow", "2", false));
    assert!(has(&d, "2", "dropShadow"));
    assert_eq!(value(&d, "2", "dropShadow.distance"), 6.0);
    assert!(!has(&d, "2", "stroke"));
    assert!(!has(&d, "1", "dropShadow"));
    assert!(has(&d, "1", "stroke"));
}

#[test]
fn copy_single_effect_keeps_source() {
    let mut d = doc();
    let source = layer(&d, "1").clone();
    assert!(move_layer_effects(&mut d, "1", "dropShadow", "2", true));
    assert!(has(&d, "2", "dropShadow"));
    assert_eq!(layer(&d, "1"), &source);
    assert!(
        move_layer_effects(&mut d, "1", "dropShadow", "2", true),
        "copying again adds a second instance"
    );
    assert_eq!(layer_style_instance_count(layer(&d, "2"), "dropShadow"), 2);
}

#[test]
fn dragged_effect_replaces_same_type() {
    let mut d = doc();
    set(layer_mut(&mut d, "1"), "outerGlow.on", 1.0);
    set(layer_mut(&mut d, "1"), "outerGlow.size", 12.0);
    let b = layer_mut(&mut d, "2");
    set(b, "outerGlow.on", 1.0);
    set(b, "outerGlow.size", 30.0);
    set(b, "stroke.on", 1.0);
    assert!(move_layer_effects(&mut d, "1", "outerGlow", "2", false));
    assert_eq!(value(&d, "2", "outerGlow.size"), 12.0);
    assert!(has(&d, "2", "stroke"));
    assert_eq!(layer_style_instance_count(layer(&d, "2"), "stroke"), 1);
}

#[test]
fn dragged_repeatable_effect_adds_an_instance() {
    let mut d = doc();
    let b = layer_mut(&mut d, "2");
    set(b, "dropShadow.on", 1.0);
    set(b, "dropShadow.distance", 20.0);
    assert!(move_layer_effects(&mut d, "1", "dropShadow", "2", true));
    assert_eq!(layer_style_instance_count(layer(&d, "2"), "dropShadow"), 2);
    assert_eq!(value(&d, "2", "dropShadow.distance"), 20.0);
    assert_eq!(value(&d, "2", "dropShadow#1.distance"), 6.0);
    assert!(move_layer_effects(&mut d, "1", "dropShadow", "2", true));
    assert_eq!(layer_style_instance_count(layer(&d, "2"), "dropShadow"), 3);
    assert_eq!(value(&d, "2", "dropShadow#2.distance"), 6.0);
    assert!(has(&d, "1", "dropShadow"), "copies leave the source");
}

#[test]
fn dragged_repeat_instance_joins_target_instances() {
    let mut d = doc();
    let a = layer_mut(&mut d, "1");
    assert!(edit_layer_style_instances(a, "dropShadow", 0, "add"));
    set(a, "dropShadow#1.distance", 9.0);
    let b = layer_mut(&mut d, "2");
    set(b, "dropShadow.on", 1.0);
    set(b, "dropShadow.distance", 20.0);
    assert!(move_layer_effects(&mut d, "1", "dropShadow#1", "2", false));
    assert_eq!(layer_style_instance_count(layer(&d, "2"), "dropShadow"), 2);
    assert_eq!(value(&d, "2", "dropShadow.distance"), 20.0);
    assert_eq!(value(&d, "2", "dropShadow#1.distance"), 9.0);
    assert_eq!(layer_style_instance_count(layer(&d, "1"), "dropShadow"), 1);
    assert_eq!(value(&d, "1", "dropShadow.distance"), 6.0);
}

#[test]
fn a_full_repeatable_type_refuses_another_instance() {
    let mut d = doc();
    let b = layer_mut(&mut d, "2");
    set(b, "dropShadow.on", 1.0);
    while layer_style_instance_count(b, "dropShadow") < 10 {
        assert!(edit_layer_style_instances(b, "dropShadow", 0, "add"));
    }
    let before = layer(&d, "2").clone();
    assert!(!can_move_layer_effects(&d, "1", "dropShadow", "2", true));
    assert!(!move_layer_effects(&mut d, "1", "dropShadow", "2", false));
    assert_eq!(layer(&d, "2"), &before);
    assert!(has(&d, "1", "dropShadow"));
}

#[test]
fn a_copy_that_changes_nothing_is_refused_on_hover_too() {
    let mut d = doc();
    set(layer_mut(&mut d, "1"), "outerGlow.on", 1.0);
    for effect in ["outerGlow", ""] {
        assert!(can_move_layer_effects(&d, "1", effect, "2", true));
        assert!(move_layer_effects(&mut d, "1", effect, "2", true));
        let before = layer(&d, "2").clone();
        assert!(
            !can_move_layer_effects(&d, "1", effect, "2", true),
            "{effect:?}"
        );
        assert!(!move_layer_effects(&mut d, "1", effect, "2", true));
        assert_eq!(layer(&d, "2"), &before);
    }
    assert!(can_move_layer_effects(&d, "1", "outerGlow", "2", false));
    assert!(move_layer_effects(&mut d, "1", "outerGlow", "2", false));
    assert!(
        !has(&d, "1", "outerGlow"),
        "a move still empties the source"
    );
}

#[test]
fn effects_bar_move_replaces_style_not_blending() {
    let mut d = doc();
    let b = layer_mut(&mut d, "2");
    set(b, "outerGlow.on", 1.0);
    set(b, "blending.fillOpacity", 50.0);
    assert!(move_layer_effects(&mut d, "1", "", "2", false));
    assert!(has(&d, "2", "dropShadow"));
    assert!(has(&d, "2", "stroke"));
    assert!(!has(&d, "2", "outerGlow"));
    assert_eq!(value(&d, "2", "blending.fillOpacity"), 50.0);
    assert!(!has_layer_style(layer(&d, "1")));
}

#[test]
fn effects_bar_copy_keeps_source() {
    let mut d = doc();
    let source = layer(&d, "1").clone();
    assert!(move_layer_effects(&mut d, "1", "", "2", true));
    assert!(has(&d, "2", "dropShadow"));
    assert!(has(&d, "2", "stroke"));
    assert_eq!(layer(&d, "1"), &source);
}

#[test]
fn effect_drag_refuses_ineligible_targets() {
    let mut d = doc();
    assert_eq!(crate::group_layer(&mut d, 3), 3);
    layer_mut(&mut d, "0").background = true;
    layer_mut(&mut d, "2").lock = LockFlags::all();
    let snapshot =
        |d: &Document| -> Vec<Layer> { (0..4).map(|i| layer(d, &i.to_string()).clone()).collect() };
    let before = snapshot(&d);
    for target in ["0", "1", "2", "3", "9"] {
        assert!(
            !move_layer_effects(&mut d, "1", "dropShadow", target, false),
            "{target}"
        );
        assert!(
            !move_layer_effects(&mut d, "1", "", target, true),
            "{target}"
        );
    }
    assert!(
        !move_layer_effects(&mut d, "1", "satin", "3/0", false),
        "absent effect"
    );
    assert!(
        !move_layer_effects(&mut d, "3/0", "", "1", false),
        "no effects to drag"
    );
    assert!(
        !move_layer_effects(&mut d, "2", "", "1", true),
        "nothing to copy"
    );
    assert!(snapshot(&d) == before, "a refused drop changes nothing");
}
