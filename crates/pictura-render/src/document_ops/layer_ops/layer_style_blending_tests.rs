use super::super::paths::resolve_path;
use super::tests::{doc, set, square};
use super::*;

#[test]
fn clear_resets_blending_options() {
    let mut d = doc();
    let layer = square(&mut d);
    set(layer, "colorOverlay.on", 1.0);
    set(layer, "blending.mode", 3.0);
    set(layer, "blending.opacity", 50.0);
    set(layer, "blending.fillOpacity", 25.0);
    set(layer, "blending.knockout", 2.0);
    set(layer, "blending.blendInterior", 1.0);
    set(layer, "blending.blendClipped", 0.0);
    set(layer, "blending.transparencyShapes", 0.0);
    set(layer, "blending.layerMaskHidesEffects", 1.0);
    set(layer, "blending.vectorMaskHidesEffects", 1.0);
    set(layer, "blending.include1", 0.0);
    layer.blend_if = Some(pictura_core::BlendIf {
        composite_source: (u16::from_be_bytes([10, 20]), 65535),
        composite_dest: (0, 65535),
        channel_ranges: Vec::new(),
    });
    layer.blending_ranges = vec![1, 2, 3, 4].into();
    assert!(has_custom_blending_options(layer));
    assert_eq!(clear_layer_style(&mut d, &["1"]), 1);
    let layer = square(&mut d);
    assert!(!has_layer_style(layer));
    assert_eq!(layer.blend, BlendMode::Normal);
    assert_eq!(layer.blend_key, None);
    assert_eq!(layer.opacity, 255);
    assert_eq!(layer.fill, 255);
    assert_eq!(layer.knockout, Knockout::None);
    assert!(layer.blend_clipping);
    assert!(!layer.blend_interior);
    assert!(layer.transparency_shapes);
    assert!(!layer.layer_mask_hides_effects);
    assert!(!layer.vector_mask_hides_effects);
    assert!(layer.restricted_channels.is_empty());
    assert!(layer.blend_if.is_none());
    assert!(layer.blending_ranges.is_empty());
    assert!(!has_custom_blending_options(layer));
    assert_eq!(clear_layer_style(&mut d, &["1"]), 0);
}

#[test]
fn apply_style_blend_options_replaces_every_field() {
    let mut d = doc();
    let layer = square(&mut d);
    set(layer, "blending.mode", 3.0);
    set(layer, "blending.opacity", 10.0);
    let options = pictura_codec::preset_library::StyleBlendOptions {
        mode: BlendMode::Screen,
        opacity: 50,
        fill_opacity: 25,
        knockout: Knockout::Deep,
        blend_clipped: false,
        blend_interior: true,
        transparency_shapes: false,
        layer_mask_hides_effects: true,
        vector_mask_hides_effects: true,
        blend_if: pictura_core::BlendIf {
            composite_source: (0, u16::from_be_bytes([200, 255])),
            composite_dest: (0, 65535),
            channel_ranges: vec![((0, 65535), (0, 65535))],
        },
        restricted_channels: vec![1, 2],
    };
    assert!(apply_style_blend_options(layer, &options));
    let layer = resolve_path(&d, "1").unwrap();
    assert_eq!(layer.blend, BlendMode::Screen);
    assert_eq!(layer.opacity, 128);
    assert_eq!(layer.fill, 64);
    assert_eq!(layer.knockout, Knockout::Deep);
    assert!(!layer.blend_clipping);
    assert!(layer.blend_interior);
    assert!(!layer.transparency_shapes);
    assert!(layer.layer_mask_hides_effects);
    assert!(layer.vector_mask_hides_effects);
    assert_eq!(layer.restricted_channels, vec![1, 2]);
    assert_eq!(
        layer.blend_if.as_ref().map(|v| v.composite_source),
        Some((0, u16::from_be_bytes([200, 255])))
    );
    assert!(
        !apply_style_blend_options(square(&mut d), &options),
        "unchanged"
    );
}
