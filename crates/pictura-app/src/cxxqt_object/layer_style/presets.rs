//! Layer style presets outside the Layer Style dialog: the Styles panel's
//! apply (replace or append, on many layers as one history state), its
//! thumbnails, and the default style set.

use super::imp::{can_apply_preset, native_preset, rewrite_pattern_reference};
use super::PictureView;
use core::pin::Pin;
use cxx_qt::CxxQtType;
use cxx_qt_lib::{QString, QStringList};
use pictura_codec::action_descriptor::{
    read_action_descriptor, write_action_descriptor, ActionDescriptor, ActionKey,
};
use pictura_codec::preset_library::{self, encode_native, Kind, Library, Payload, Preset};
use pictura_codec::PatternPixels;
use pictura_core::{BitDepth, Channel, ColorMode, Document, Layer, PsdRect};

/// A decoded style preset: its effects, Blending Options and carried patterns.
pub(super) struct StylePreset {
    style: Option<ActionDescriptor>,
    blend_options: Option<preset_library::StyleBlendOptions>,
    patterns: Vec<(String, PatternPixels)>,
}

impl StylePreset {
    /// The preset in native `data`, or `None` when it is not one usable style.
    pub(super) fn decode(data: &[u8]) -> Option<Self> {
        let Some(Preset {
            payload: Payload::Style(style),
            opaque,
            ..
        }) = native_preset(Kind::Styles, data)
        else {
            return None;
        };
        let patterns = preset_library::style_patterns(&opaque).ok()?;
        let blend_options = style
            .blend_options
            .as_ref()
            .map(preset_library::StyleBlendOptions::from_descriptor);
        Some(Self {
            style: style.effects.filter(has_effects),
            blend_options,
            patterns,
        })
    }

    /// Give the layer at `path` this style, embedding the patterns it uses.
    /// `append` adds its effects to the layer's style: each effect it carries
    /// replaces the same effect on the layer, and the layer's others stay.
    /// Replacing also applies the preset's Blending Options when it carries
    /// them; append keeps the layer's Blending Options.
    /// False, with `doc` unchanged, when the layer cannot carry a style or
    /// nothing changed.
    pub(super) fn apply(&self, doc: &mut Document, path: &str, append: bool) -> bool {
        if !can_apply_preset(doc, path) {
            return false;
        }
        let mut style = self.style.clone();
        let before = doc.layer_section_extra.clone();
        if let Some(style) = style.as_mut() {
            for (name, pattern) in &self.patterns {
                if !rewrite_pattern_reference(style, &pattern.pattern_id, None) {
                    continue;
                }
                let Some(id) = preset_library::embed_document_pattern(doc, name, pattern) else {
                    doc.layer_section_extra = before.clone();
                    return false;
                };
                rewrite_pattern_reference(style, &pattern.pattern_id, Some(&id));
            }
        }
        let Some(layer) = pictura_render::resolve_path_mut(doc, path) else {
            doc.layer_section_extra = before;
            return false;
        };
        let layer_before = layer.clone();
        match (&style, append) {
            (Some(style), true) => {
                let merged = layer_style_descriptor(layer)
                    .map_or_else(|| style.clone(), |current| merge_effects(current, style));
                write_layer_style(layer, &merged);
            }
            (Some(style), false) => write_layer_style(layer, style),
            (None, false) => clear_effects_blocks(layer),
            (None, true) => {}
        }
        if !append {
            if let Some(options) = &self.blend_options {
                pictura_render::apply_style_blend_options(layer, options);
            }
        }
        let changed = *layer != layer_before;
        if !changed {
            // Embedding patterns mutates the document; drop new blocks when the
            // layer itself did not change.
            doc.layer_section_extra = before;
        }
        changed
    }
}

fn has_effects(style: &ActionDescriptor) -> bool {
    style
        .items
        .iter()
        .any(|(key, _)| effect_family(key).is_some())
}

fn clear_effects_blocks(layer: &mut Layer) {
    pictura_codec::edit_layer(layer, |parts| {
        parts
            .extra_blocks
            .retain(|block| !matches!(&block.key, b"lfx2" | b"lrFX" | b"lmfx"));
    });
}

/// The effects descriptor a layer carries (`lmfx` before `lfx2`).
fn layer_style_descriptor(layer: &Layer) -> Option<ActionDescriptor> {
    let block = layer
        .extra_block(b"lmfx")
        .or_else(|| layer.extra_block(b"lfx2"))?;
    read_action_descriptor(block.data.get(8..)?, false).ok()
}

fn write_layer_style(layer: &mut Layer, style: &ActionDescriptor) {
    // A style with repeated effects carries Photoshop CC's `*Multi` lists,
    // which only `lmfx` holds.
    let key = if style
        .items
        .iter()
        .any(|(key, _)| matches!(key, ActionKey::String(name) if name.ends_with(b"Multi")))
    {
        *b"lmfx"
    } else {
        *b"lfx2"
    };
    let mut bytes = vec![0, 0, 0, 0, 0, 0, 0, 16];
    bytes.extend(write_action_descriptor(style, true));
    pictura_codec::edit_layer(layer, |parts| {
        parts
            .extra_blocks
            .retain(|block| !matches!(&block.key, b"lfx2" | b"lrFX" | b"lmfx"));
        parts.extra_blocks.push(pictura_core::LayerBlock {
            key,
            data: bytes.into(),
        });
    });
}

/// Every key an effect type can be stored under: its own key, Pictura's
/// repeat list and Photoshop CC's `*Multi` list.
const EFFECT_FAMILIES: &[(&[u8], &[&[u8]])] = &[
    (
        b"DrSh",
        &[b"picturaDropShadowInstances", b"dropShadowMulti"],
    ),
    (
        b"IrSh",
        &[b"picturaInnerShadowInstances", b"innerShadowMulti"],
    ),
    (b"FrFX", &[b"picturaStrokeInstances", b"frameFXMulti"]),
    (
        b"SoFi",
        &[b"picturaColorOverlayInstances", b"solidFillMulti"],
    ),
    (
        b"GrFl",
        &[b"picturaGradientOverlayInstances", b"gradientFillMulti"],
    ),
    (b"OrGl", &[]),
    (b"IrGl", &[]),
    (b"ebbl", &[]),
    (b"ChFX", &[]),
    (b"patternFill", &[]),
];

fn key_bytes(key: &ActionKey) -> &[u8] {
    match key {
        ActionKey::Code(code) => code,
        ActionKey::String(name) => name,
    }
}

fn effect_family(key: &ActionKey) -> Option<&'static [u8]> {
    let key = key_bytes(key);
    EFFECT_FAMILIES
        .iter()
        .find(|(own, lists)| *own == key || lists.contains(&key))
        .map(|(own, _)| *own)
}

/// `current` with each effect type `added` carries replaced by `added`'s.
/// The layer's scale, master switch and other effect types stay.
fn merge_effects(mut current: ActionDescriptor, added: &ActionDescriptor) -> ActionDescriptor {
    let families: Vec<&[u8]> = added
        .items
        .iter()
        .filter_map(|(key, _)| effect_family(key))
        .collect();
    current
        .items
        .retain(|(key, _)| effect_family(key).is_none_or(|family| !families.contains(&family)));
    current.items.extend(
        added
            .items
            .iter()
            .filter(|(key, _)| effect_family(key).is_some())
            .cloned(),
    );
    current
}

/// Apply the style preset in `data` to the layer at `path` without recording
/// history; false when the preset or layer cannot take it.
pub(crate) fn apply_style_preset_to_layer(
    doc: &mut Document,
    path: &str,
    data: &[u8],
    append: bool,
) -> bool {
    let Some(preset) = StylePreset::decode(data) else {
        return false;
    };
    preset.apply(doc, path, append)
}

/// Apply the style preset in `data` to every layer in `paths` that can carry
/// a style, as one "Apply Style" history state. Returns how many changed.
pub(super) fn style_preset_apply(
    view: Pin<&mut PictureView>,
    paths: &QStringList,
    data: &[u8],
    append: bool,
) -> i32 {
    let Some(preset) = StylePreset::decode(data) else {
        return 0;
    };
    view.batch_changed(paths, "Apply Style", |doc, paths| {
        paths
            .iter()
            .filter(|path| preset.apply(doc, path, append))
            .count()
    })
}

/// Whether the layer at `path` can take a style from the Styles panel.
pub(super) fn style_preset_can_apply(view: &PictureView, path: &QString) -> bool {
    view.rust()
        .session
        .doc
        .as_ref()
        .is_some_and(|doc| can_apply_preset(doc, &path.to_string()))
}

const THUMB_SHAPE: [u8; 3] = [204, 204, 204];

/// A `size`-square document: white backdrop (path `"0"`) under a light-grey
/// rounded square inset by a fifth of the side (path `"1"`).
fn thumbnail_document(size: u32) -> Document {
    let layer = |name: &str, rect: PsdRect, rgb: [u8; 3], radius: i32| {
        let (w, h) = (rect.width(), rect.height());
        let n = (w * h) as usize;
        let mut channels: Vec<Channel> = (0..3)
            .map(|i| Channel {
                id: i,
                data: vec![rgb[i as usize]; n].into(),
            })
            .collect();
        let alpha: Vec<u8> = (0..n)
            .map(|i| {
                let (x, y) = (i as i32 % w, i as i32 / w);
                let dx = (radius - 1 - x).max(x - (w - radius)).max(0);
                let dy = (radius - 1 - y).max(y - (h - radius)).max(0);
                if dx * dx + dy * dy > radius * radius {
                    0
                } else {
                    255
                }
            })
            .collect();
        channels.push(Channel {
            id: -1,
            data: alpha.into(),
        });
        pictura_codec::layer_from_parts(pictura_core::LayerParts {
            name: name.into(),
            rect,
            opacity: 255,
            fill: 255,
            visible: true,
            channels,
            ..Default::default()
        })
    };
    let side = size as i32;
    let inset = side / 5;
    let mut doc = Document::new(size, size, ColorMode::Rgb, BitDepth::Eight);
    doc.layers = pictura_core::LayerStack::from_layers(vec![
        layer(
            "Backdrop",
            PsdRect {
                top: 0,
                left: 0,
                bottom: side,
                right: side,
            },
            [255; 3],
            0,
        ),
        layer(
            "Sample",
            PsdRect {
                top: inset,
                left: inset,
                bottom: side - inset,
                right: side - inset,
            },
            THUMB_SHAPE,
            (side / 10).max(1),
        ),
    ]);
    doc
}

/// Interleaved RGBA8 of `doc`'s composite.
fn composite_rgba8(doc: &Document) -> Vec<u8> {
    let out = pictura_render::composite_rgba(doc);
    let plane = (out.width * out.height) as usize;
    let channels = usize::from(out.channels);
    let mut rgba = Vec::with_capacity(plane * 4);
    for i in 0..plane {
        for c in 0..3 {
            rgba.push(out.data[c.min(channels - 1) * plane + i]);
        }
        rgba.push(255);
    }
    rgba
}

/// A `size`-square RGBA8 thumbnail of the style preset in `data`: the style
/// on a rounded light-grey square over white. Empty when `data` is not a
/// style preset.
///
/// ponytail: the sample shape and colours are Pictura's; CS6's swatch artwork
/// is not reproduced.
pub(super) fn style_preset_thumbnail(data: &[u8], size: i32) -> Vec<u8> {
    let (Some(preset), Ok(size @ 8..=256)) = (StylePreset::decode(data), u32::try_from(size))
    else {
        return Vec::new();
    };
    let mut doc = thumbnail_document(size);
    if !preset.apply(&mut doc, "1", false) {
        return Vec::new();
    }
    composite_rgba8(&doc)
}

/// The default style set: original Pictura styles, not CS6's library. Each is
/// `(name, [(style key, value)])` as the Layer Style dialog writes them.
const BUILTIN_STYLES: &[(&str, &[(&str, f64)])] = &[
    (
        "Soft Shadow",
        &[
            ("dropShadow.on", 1.0),
            ("dropShadow.opacity", 50.0),
            ("dropShadow.distance", 4.0),
            ("dropShadow.size", 8.0),
        ],
    ),
    (
        "Hard Shadow",
        &[
            ("dropShadow.on", 1.0),
            ("dropShadow.opacity", 90.0),
            ("dropShadow.distance", 6.0),
            ("dropShadow.size", 0.0),
        ],
    ),
    (
        "Thin Black Stroke",
        &[("stroke.on", 1.0), ("stroke.size", 1.0)],
    ),
    (
        "White Outline",
        &[
            ("stroke.on", 1.0),
            ("stroke.size", 3.0),
            ("stroke.color", 0xFF_FFFF as f64),
            ("dropShadow.on", 1.0),
            ("dropShadow.opacity", 45.0),
            ("dropShadow.distance", 2.0),
        ],
    ),
    (
        "Raised Bevel",
        &[
            ("bevel.on", 1.0),
            ("bevel.depth", 150.0),
            ("bevel.size", 6.0),
        ],
    ),
    (
        "Inner Shade",
        &[
            ("innerShadow.on", 1.0),
            ("innerShadow.opacity", 60.0),
            ("innerShadow.distance", 3.0),
            ("innerShadow.size", 6.0),
        ],
    ),
    (
        "Warm Glow",
        &[
            ("outerGlow.on", 1.0),
            // Normal, not the default Screen, so the glow shows on light backdrops.
            ("outerGlow.mode", 0.0),
            ("outerGlow.color", 0xFF_B040 as f64),
            ("outerGlow.opacity", 85.0),
            ("outerGlow.size", 10.0),
        ],
    ),
    (
        "Blue Tint",
        &[
            ("colorOverlay.on", 1.0),
            ("colorOverlay.color", 0x30_70D0 as f64),
        ],
    ),
    (
        "Sunset Gradient",
        &[
            ("gradientOverlay.on", 1.0),
            ("gradientOverlay.from", 0xFF_6020 as f64),
            ("gradientOverlay.to", 0xFF_D040 as f64),
        ],
    ),
    ("Satin Sheen", &[("satin.on", 1.0), ("satin.opacity", 40.0)]),
];

pub(super) fn style_builtin_count() -> i32 {
    BUILTIN_STYLES.len() as i32
}

pub(super) fn style_builtin_name(index: i32) -> QString {
    usize::try_from(index)
        .ok()
        .and_then(|i| BUILTIN_STYLES.get(i))
        .map_or_else(QString::default, |(name, _)| QString::from(*name))
}

/// The effects descriptor of default style `index`, authored on the
/// thumbnail's sample layer through the dialog's own setters.
fn builtin_style(index: usize) -> Option<(&'static str, ActionDescriptor)> {
    let (name, values) = BUILTIN_STYLES.get(index)?;
    let mut doc = thumbnail_document(16);
    let layer = pictura_render::resolve_path_mut(&mut doc, "1")?;
    for (key, value) in *values {
        pictura_render::set_layer_style_value(layer, key, *value);
    }
    Some((name, layer_style_descriptor(layer)?))
}

/// Default style `index` as a native preset, or empty when out of range.
pub(super) fn style_builtin_preset(index: i32) -> Vec<u8> {
    let Some((name, style)) = usize::try_from(index).ok().and_then(builtin_style) else {
        return Vec::new();
    };
    encode_native(&Library {
        kind: Kind::Styles,
        entries: vec![Preset {
            name: name.into(),
            payload: Payload::Style(preset_library::Style {
                effects: Some(style),
                blend_options: None,
            }),
            opaque: Vec::new(),
        }],
    })
    .unwrap_or_default()
}

#[cfg(test)]
#[path = "presets_tests.rs"]
mod tests;
