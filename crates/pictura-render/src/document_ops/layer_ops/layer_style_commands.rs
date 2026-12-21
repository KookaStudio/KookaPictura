//! Copy, paste and clear a Layer Style: the effect blocks plus the Blending
//! Options, which CS6's Copy Layer Style carries with it.

use super::*;

/// A copied layer style: the effect blocks plus the Blending Options, which
/// CS6's Copy Layer Style carries with it.
#[derive(Clone, Debug, PartialEq)]
pub struct LayerStyle {
    blocks: Vec<LayerBlock>,
    blend: BlendMode,
    opacity: u8,
    fill: u8,
    knockout: Knockout,
    blend_interior: bool,
    blend_clipping: bool,
    transparency_shapes: bool,
    layer_mask_hides_effects: bool,
    vector_mask_hides_effects: bool,
    restricted_channels: Vec<u32>,
}

/// Copy `layer`'s style, or `None` when it cannot carry one.
pub fn copy_layer_style(layer: &Layer) -> Option<LayerStyle> {
    styleable(layer).then(|| LayerStyle {
        blocks: layer
            .extra_blocks()
            .iter()
            .filter(|b| matches!(&b.key, b"lfx2" | b"lmfx" | b"lrFX"))
            .cloned()
            .collect(),
        blend: layer.blend,
        opacity: layer.opacity,
        fill: layer.fill,
        knockout: layer.knockout,
        blend_interior: layer.blend_interior,
        blend_clipping: layer.blend_clipping,
        transparency_shapes: layer.transparency_shapes,
        layer_mask_hides_effects: layer.layer_mask_hides_effects,
        vector_mask_hides_effects: layer.vector_mask_hides_effects,
        restricted_channels: layer.restricted_channels.clone(),
    })
}

/// Replace the style on every styleable layer at `paths` with `style`.
/// Returns how many layers changed.
pub fn paste_layer_style(doc: &mut Document, paths: &[&str], style: &LayerStyle) -> usize {
    edit_styles(doc, paths, |layer| {
        let before = layer.clone();
        pictura_codec::edit_layer(layer, |parts| {
            parts
                .extra_blocks
                .retain(|b| !matches!(&b.key, b"lfx2" | b"lmfx" | b"lrFX"));
        });
        pictura_codec::edit_layer(layer, |parts| {
            parts.extra_blocks.extend(style.blocks.iter().cloned());
        });
        layer.blend = style.blend;
        layer.opacity = style.opacity;
        layer.fill = style.fill;
        layer.knockout = style.knockout;
        layer.blend_interior = style.blend_interior;
        layer.blend_clipping = style.blend_clipping;
        layer.transparency_shapes = style.transparency_shapes;
        layer.layer_mask_hides_effects = style.layer_mask_hides_effects;
        layer.vector_mask_hides_effects = style.vector_mask_hides_effects;
        layer.restricted_channels = style.restricted_channels.clone();
        *layer != before
    })
}

fn reset_blending_options(layer: &mut Layer) {
    layer.blend = BlendMode::Normal;
    layer.blend_key = None;
    layer.opacity = 255;
    layer.fill = 255;
    layer.knockout = Knockout::None;
    layer.blend_clipping = true;
    layer.blend_interior = false;
    layer.transparency_shapes = true;
    layer.layer_mask_hides_effects = false;
    layer.vector_mask_hides_effects = false;
    layer.restricted_channels.clear();
    layer.blend_if = None;
    layer.blending_ranges.clear();
}

/// Apply a style preset's typed Blending Options to `layer`, replacing every
/// Blending Options field. Returns whether the layer changed.
pub fn apply_style_blend_options(
    layer: &mut Layer,
    options: &pictura_codec::preset_library::StyleBlendOptions,
) -> bool {
    let before = layer.clone();
    reset_blending_options(layer);
    layer.blend = if options.mode == BlendMode::PassThrough {
        BlendMode::Normal
    } else {
        options.mode
    };
    let byte = |pct: u8| (f64::from(pct.min(100)) * 255.0 / 100.0).round() as u8;
    layer.opacity = byte(options.opacity);
    layer.fill = byte(options.fill_opacity);
    layer.knockout = options.knockout;
    layer.blend_clipping = options.blend_clipped;
    layer.blend_interior = options.blend_interior;
    layer.transparency_shapes = options.transparency_shapes;
    layer.layer_mask_hides_effects = options.layer_mask_hides_effects;
    layer.vector_mask_hides_effects = options.vector_mask_hides_effects;
    layer.blend_if = (!options.blend_if.is_default()).then(|| options.blend_if.clone());
    layer.restricted_channels = options
        .restricted_channels
        .iter()
        .copied()
        .filter(|channel| *channel <= 2)
        .collect();
    layer.restricted_channels.sort_unstable();
    layer.restricted_channels.dedup();
    *layer != before
}

/// Whether `layer` has any Blending Options field away from its CS6 default.
pub fn has_custom_blending_options(layer: &Layer) -> bool {
    layer.blend != BlendMode::Normal
        || layer.blend_key.is_some()
        || layer.opacity != 255
        || layer.fill != 255
        || layer.knockout != Knockout::None
        || !layer.blend_clipping
        || layer.blend_interior
        || !layer.transparency_shapes
        || layer.layer_mask_hides_effects
        || layer.vector_mask_hides_effects
        || !layer.restricted_channels.is_empty()
        || layer
            .blend_if
            .as_ref()
            .is_some_and(|view| !view.is_default())
        || !layer.blending_ranges.is_empty()
}

/// Remove every effect from the layers at `paths` and reset their Blending
/// Options to defaults. Returns how many changed.
pub fn clear_layer_style(doc: &mut Document, paths: &[&str]) -> usize {
    edit_styles(doc, paths, |layer| {
        let before = layer.clone();
        pictura_codec::edit_layer(layer, |parts| {
            parts
                .extra_blocks
                .retain(|b| !matches!(&b.key, b"lfx2" | b"lmfx" | b"lrFX"));
        });
        reset_blending_options(layer);
        *layer != before
    })
}
