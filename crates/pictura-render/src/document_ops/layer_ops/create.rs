use pictura_adjust::{GradientKind, GradientStop};
use pictura_core::{
    BlendMode, Channel, ColorLabel, ColorMode, Document, Layer, LockFlags, Plane, PsdRect,
};

use super::paths::{container_of, format_segments, parse_path, resolve_path, resolve_path_mut};

fn insertion_index(len: usize, above: i32) -> usize {
    if above < 0 {
        len
    } else {
        (above as usize + 1).min(len)
    }
}

/// A raster layer with an empty rect and no pixel planes. The paint, fill and
/// filter engines grow it when an edit reaches outside it (#1208).
pub(super) fn empty_pixel_layer(name: &str) -> Layer {
    pictura_codec::layer_from_parts(pictura_core::LayerParts {
        name: name.to_string(),
        rect: PsdRect {
            top: 0,
            left: 0,
            bottom: 0,
            right: 0,
        },
        blend: BlendMode::Normal,
        opacity: 255,
        fill: 255,
        lock: LockFlags::default(),
        color: ColorLabel::None,
        clipping: false,
        visible: true,
        mask: None,
        adjustment: None,
        channels: [0i16, 1, 2, -1]
            .into_iter()
            .map(|id| Channel {
                id,
                data: Plane::default(),
            })
            .collect(),
        children: pictura_core::LayerStack::default(),
        is_group: false,
        background: false,
        ..Default::default()
    })
}

/// A sized raster layer with fully transparent pixels.
pub(super) fn transparent_layer(width: u32, height: u32, name: &str) -> Layer {
    let pixels = width as usize * height as usize;
    pictura_codec::layer_from_parts(pictura_core::LayerParts {
        name: name.to_string(),
        rect: PsdRect {
            top: 0,
            left: 0,
            bottom: height as i32,
            right: width as i32,
        },
        blend: BlendMode::Normal,
        opacity: 255,
        fill: 255,
        lock: LockFlags::default(),
        color: ColorLabel::None,
        clipping: false,
        visible: true,
        mask: None,
        adjustment: None,
        channels: vec![
            Channel {
                id: 0,
                data: vec![0; pixels].into(),
            },
            Channel {
                id: 1,
                data: vec![0; pixels].into(),
            },
            Channel {
                id: 2,
                data: vec![0; pixels].into(),
            },
            Channel {
                id: -1,
                data: vec![0; pixels].into(),
            },
        ],
        children: pictura_core::LayerStack::default(),
        is_group: false,
        background: false,
        ..Default::default()
    })
}

/// An empty group with a Normal blend and an empty bounds rectangle.
pub(crate) fn empty_group(name: &str) -> Layer {
    pictura_codec::layer_from_parts(pictura_core::LayerParts {
        name: name.to_string(),
        rect: PsdRect {
            top: 0,
            left: 0,
            bottom: 0,
            right: 0,
        },
        blend: BlendMode::Normal,
        opacity: 255,
        fill: 255,
        lock: LockFlags::default(),
        color: ColorLabel::None,
        clipping: false,
        visible: true,
        mask: None,
        adjustment: None,
        channels: Vec::new(),
        children: pictura_core::LayerStack::default(),
        is_group: true,
        background: false,
        ..Default::default()
    })
}

/// The attributes of a New Layer / New Group dialog request (design D6).
#[derive(Debug, Clone)]
pub struct NewLayerSpec {
    pub name: String,
    pub color: ColorLabel,
    pub blend: BlendMode,
    pub opacity: u8,
    pub fill: u8,
    pub clipping: bool,
    pub neutral_fill: bool,
}

impl Default for NewLayerSpec {
    fn default() -> Self {
        Self {
            name: String::new(),
            color: ColorLabel::None,
            blend: BlendMode::Normal,
            opacity: 255,
            fill: 255,
            clipping: false,
            neutral_fill: false,
        }
    }
}

/// The mode-neutral fill as straight-alpha RGBA, or `None` for the seven modes
/// that lack the `Fill With (Mode)-Neutral Color` option.
///
/// See `docs/05-layers/blend-modes.md`: white for Darken/Multiply/Color
/// Burn/Linear Burn/Darker Color/Divide, black for Lighten/Screen/Color
/// Dodge/Linear Dodge (Add)/Lighter Color/Difference/Exclusion/Subtract, and
/// 50 % gray for Overlay/Soft Light/Hard Light/Vivid Light/Linear Light/Pin
/// Light. Normal, Dissolve, Hard Mix, Hue, Saturation, Color, and Luminosity
/// are unlisted and default to transparent.
pub fn neutral_color(mode: BlendMode) -> Option<[u8; 4]> {
    use BlendMode::*;
    Some(match mode {
        Darken | Multiply | ColorBurn | LinearBurn | DarkerColor | Divide => [255, 255, 255, 255],
        Lighten | Screen | ColorDodge | LinearDodge | LighterColor | Difference | Exclusion
        | Subtract => [0, 0, 0, 255],
        Overlay | SoftLight | HardLight | VividLight | LinearLight | PinLight => {
            [128, 128, 128, 255]
        }
        Normal | Dissolve | HardMix | Hue | Saturation | Color | Luminosity | PassThrough => {
            return None;
        }
    })
}

/// Resolve a requested name, generating `Prefix N` when it is empty.
fn resolved_name(doc: &Document, name: &str, prefix: &str) -> String {
    if name.is_empty() {
        next_layer_name(doc, prefix)
    } else {
        name.to_string()
    }
}

/// Write a straight-alpha RGBA value into a full-rect layer's color channels.
fn fill_neutral(layer: &mut Layer, rgba: [u8; 4]) {
    for channel in layer.channels_mut() {
        let value = match channel.id {
            0 => rgba[0],
            1 => rgba[1],
            2 => rgba[2],
            -1 => rgba[3],
            _ => continue,
        };
        channel.data.fill(value);
    }
}

/// `Prefix N` where N is one more than the highest existing `Prefix <number>`
/// name in the whole tree, falling back to 1.
pub fn next_layer_name(doc: &Document, prefix: &str) -> String {
    let mut highest = 0u32;
    fn visit(layers: &[Layer], prefix: &str, highest: &mut u32) {
        for layer in layers {
            let suffix = layer
                .name
                .strip_prefix(prefix)
                .and_then(|rest| rest.strip_prefix(' '))
                .and_then(|n| n.parse::<u32>().ok());
            if let Some(n) = suffix {
                *highest = (*highest).max(n);
            }
            visit(layer.children(), prefix, highest);
        }
    }
    visit(&doc.layers, prefix, &mut highest);
    format!("{prefix} {}", highest + 1)
}

pub fn add_layer(doc: &mut Document, above: i32, name: &str) -> i32 {
    if doc.width == 0 || doc.height == 0 || doc.source.multichannel_plates() {
        return -1;
    }
    let index = insertion_index(doc.layers.len(), above);
    match doc.layers.insert(&[], index, empty_pixel_layer(name)) {
        Ok(()) => index as i32,
        Err(_) => -1,
    }
}

pub fn add_group(doc: &mut Document, above: i32, name: &str) -> i32 {
    if doc.source.multichannel_plates() {
        return -1;
    }
    let index = insertion_index(doc.layers.len(), above);
    match doc.layers.insert(&[], index, empty_group(name)) {
        Ok(()) => index as i32,
        Err(_) => -1,
    }
}

pub fn duplicate_layer(doc: &mut Document, index: i32) -> i32 {
    if index < 0 || index as usize >= doc.layers.len() {
        return -1;
    }
    let source = index as usize;
    let mut copy = doc.layers[source].clone();
    copy.name = format!("{} copy", copy.name);
    reset_copy_identity(&mut copy, true);
    if copy.background {
        release_background(&mut copy);
    }
    match doc.layers.insert(&[], source + 1, copy) {
        Ok(()) => (source + 1) as i32,
        Err(_) => -1,
    }
}

pub(super) fn reset_copy_identity(layer: &mut Layer, clear_psd_ids: bool) {
    layer.renew_layer_identity();
    if clear_psd_ids {
        pictura_core::layer_comp::clear_layer_id(layer);
        pictura_codec::edit_layer(layer, |parts| {
            parts.extra_blocks.retain(|block| block.key != *b"shmd")
        });
    }
    for child in layer.children_iter_mut() {
        reset_copy_identity(child, clear_psd_ids);
    }
}

pub fn group_layer(doc: &mut Document, index: i32) -> i32 {
    if index < 0 || index as usize >= doc.layers.len() {
        return -1;
    }
    let source = index as usize;
    if doc.layers[source].background {
        return -1;
    }
    let name = next_layer_name(doc, "Group");
    match doc.layers.group(&[], &[source], empty_group(&name)) {
        Ok(at) => at as i32,
        Err(_) => -1,
    }
}

pub fn ungroup_layer(doc: &mut Document, index: i32) -> bool {
    if index < 0 || index as usize >= doc.layers.len() {
        return false;
    }
    let at = index as usize;
    if !doc.layers[at].is_group() {
        return false;
    }
    let children: Vec<Layer> = doc.layers[at].children().iter().cloned().collect();
    doc.layers.replace(&[at], children).is_ok()
}

pub(crate) fn insert_node(doc: &mut Document, selection_path: &str, node: Layer) -> String {
    insert_at_anchor(doc, selection_path, node, true)
}

/// Insert a layer as a sibling immediately above an existing layer or group.
pub fn insert_layer_above(doc: &mut Document, path: &str, node: Layer) -> String {
    if resolve_path(doc, path).is_none() {
        return String::new();
    }
    insert_at_anchor(doc, path, node, false)
}

fn insert_at_anchor(
    doc: &mut Document,
    selection_path: &str,
    node: Layer,
    enter_group: bool,
) -> String {
    if doc.source.multichannel_plates() {
        return String::new();
    }
    if let Some(segments) = parse_path(selection_path) {
        if enter_group && resolve_path(doc, selection_path).is_some_and(|layer| layer.is_group()) {
            let index = resolve_path(doc, selection_path).map_or(0, |group| group.children().len());
            if doc.layers.insert(&segments, index, node).is_err() {
                return String::new();
            }
            let mut new_segments = segments;
            new_segments.push(index);
            return format_segments(&new_segments);
        }
        if let Some((&index, parent)) = segments.split_last() {
            if let Some(container) = container_of(doc, parent) {
                let at = insertion_index(container.len(), index as i32);
                if doc.layers.insert(parent, at, node).is_err() {
                    return String::new();
                }
                let mut new_segments = segments;
                if let Some(last) = new_segments.last_mut() {
                    *last = at;
                }
                return format_segments(&new_segments);
            }
        }
    }
    let at = insertion_index(doc.layers.len(), -1);
    if doc.layers.insert(&[], at, node).is_err() {
        return String::new();
    }
    format_segments(&[at])
}

/// Insert a prebuilt node with the tree-aware [`insert_node`] rule. Returns the
/// new path, or empty when the insertion was refused.
pub fn insert_layer(doc: &mut Document, selection_path: &str, node: Layer) -> String {
    insert_node(doc, selection_path, node)
}

/// Insert a transparent raster layer for `name` (generated when empty) using
/// the tree-aware [`insert_node`] rule, applying `spec`'s attributes. Returns
/// the new path, or empty for a zero-dimension document.
pub fn add_layer_full(doc: &mut Document, selection_path: &str, spec: &NewLayerSpec) -> String {
    if doc.width == 0 || doc.height == 0 {
        return String::new();
    }
    let name = resolved_name(doc, &spec.name, "Layer");
    let mut layer = if spec.neutral_fill {
        transparent_layer(doc.width, doc.height, &name)
    } else {
        empty_pixel_layer(&name)
    };
    layer.color = spec.color;
    layer.blend = spec.blend;
    layer.opacity = spec.opacity;
    layer.fill = spec.fill;
    layer.clipping = spec.clipping;
    if spec.neutral_fill {
        if let Some(rgba) = neutral_color(spec.blend) {
            fill_neutral(&mut layer, rgba);
        }
    }
    insert_node(doc, selection_path, layer)
}

/// Insert a solid-color fill-content layer at the [`insert_node`] rule.
///
/// The node is document-sized with no pixel channels; its content lives in a
/// `SoCo` block: the standard version-16 descriptor for an opaque colour, the
/// 4-byte `[r, g, b, a]` tuple when it is translucent.
/// Named `"Color Fill N"`. Returns the new path, or empty for a zero-dimension
/// document. Fill layers carry an adjustment, so the merge check refuses them.
pub fn add_solid_fill(doc: &mut Document, selection_path: &str, rgba: [u8; 4]) -> String {
    if doc.width == 0 || doc.height == 0 {
        return String::new();
    }
    let name = next_layer_name(doc, "Color Fill");
    let layer = pictura_codec::layer_from_parts(pictura_core::LayerParts {
        name,
        rect: PsdRect {
            top: 0,
            left: 0,
            bottom: doc.height as i32,
            right: doc.width as i32,
        },
        blend: BlendMode::Normal,
        opacity: 255,
        fill: 255,
        lock: LockFlags::default(),
        color: ColorLabel::None,
        clipping: false,
        visible: true,
        mask: None,
        adjustment: Some(crate::encode_fill_content(
            &pictura_core::FillContent::Solid(rgba),
        )),
        channels: Vec::new(),
        children: pictura_core::LayerStack::default(),
        is_group: false,
        background: false,
        ..Default::default()
    });
    insert_node(doc, selection_path, layer)
}

/// Append a native-size raster pixel layer at the top of `doc.layers` from
/// packed RGBA8888 bytes, returning its path via [`format_segments`].
///
/// Mirrors [`add_solid_fill`]'s construction: the layer is named `name`, sized
/// `(0, 0, width, height)` (not the document), visible, Normal, opaque, with
/// the planes [`raster_layer_from_rgba`] gives `doc.mode`. It changes no
/// existing layer and no document state, and returns an empty string for a
/// zero dimension.
pub fn add_raster_layer_from_rgba(
    doc: &mut Document,
    name: &str,
    width: u32,
    height: u32,
    rgba: &[u8],
) -> String {
    let Some(layer) = raster_layer_from_rgba(doc.mode, name, width, height, rgba) else {
        return String::new();
    };
    let index = doc.layers.len();
    if doc.layers.push(layer).is_err() {
        return String::new();
    }
    format_segments(&[index])
}

/// The native-size raster pixel layer [`add_raster_layer_from_rgba`] appends,
/// built without inserting it; `None` for a zero dimension.
///
/// The colour planes follow `mode`, the document's working mode: a Grayscale
/// document gets one gray plane `0` holding the Rec. 601 luma of each pixel
/// (the rule `Image > Mode > Grayscale` falls back to without a working Gray
/// profile; CS6 converts through that profile, so this approximates it), and
/// every other working mode gets the RGB planes `0`, `1`, `2`. CMYK and Lab
/// documents keep RGB working planes on their layers and encode them at save.
/// Alpha is plane `-1` in both.
pub(crate) fn raster_layer_from_rgba(
    mode: ColorMode,
    name: &str,
    width: u32,
    height: u32,
    rgba: &[u8],
) -> Option<Layer> {
    if width == 0 || height == 0 {
        return None;
    }
    let plane = width as usize * height as usize;
    let gray = mode == ColorMode::Grayscale;
    let ids: &[i16] = if gray { &[0, -1] } else { &[0, 1, 2, -1] };
    let mut planes: Vec<Vec<u8>> = ids.iter().map(|_| vec![0; plane]).collect();
    for (i, px) in rgba.as_chunks::<4>().0.iter().take(plane).enumerate() {
        if gray {
            planes[0][i] = crate::document_ops::mode::luma_u8(px[0], px[1], px[2]);
        } else {
            planes[0][i] = px[0];
            planes[1][i] = px[1];
            planes[2][i] = px[2];
        }
        planes[ids.len() - 1][i] = px[3];
    }
    let channels = ids
        .iter()
        .zip(planes)
        .map(|(&id, data)| Channel {
            id,
            data: data.into(),
        })
        .collect();
    Some(pictura_codec::layer_from_parts(pictura_core::LayerParts {
        name: name.to_string(),
        rect: PsdRect {
            top: 0,
            left: 0,
            bottom: height as i32,
            right: width as i32,
        },
        channels,
        ..Default::default()
    }))
}

/// Insert a gradient fill-content layer at the [`insert_node`] rule.
///
/// The node is document-sized with no pixel channels; its content lives in an
/// opaque `GdFl` block holding a black-to-white Linear gradient at angle 0.
/// Named `"Gradient Fill N"`. Returns the new path, or empty for a
/// zero-dimension document.
pub fn add_gradient_fill(doc: &mut Document, selection_path: &str) -> String {
    if doc.width == 0 || doc.height == 0 {
        return String::new();
    }
    let name = next_layer_name(doc, "Gradient Fill");
    let stops = [
        GradientStop {
            location: 0,
            color: [0, 0, 0],
        },
        GradientStop {
            location: 4096,
            color: [255, 255, 255],
        },
    ];
    let layer = pictura_codec::layer_from_parts(pictura_core::LayerParts {
        name,
        rect: PsdRect {
            top: 0,
            left: 0,
            bottom: doc.height as i32,
            right: doc.width as i32,
        },
        blend: BlendMode::Normal,
        opacity: 255,
        fill: 255,
        lock: LockFlags::default(),
        color: ColorLabel::None,
        clipping: false,
        visible: true,
        mask: None,
        adjustment: Some(crate::encode_gradient_fill(
            GradientKind::Linear,
            &stops,
            0.0,
        )),
        channels: Vec::new(),
        children: pictura_core::LayerStack::default(),
        is_group: false,
        background: false,
        ..Default::default()
    });
    insert_node(doc, selection_path, layer)
}

/// Insert an empty group for `name` (generated when empty) using the
/// tree-aware [`insert_node`] rule. Groups ignore `fill`, `clipping`, and
/// `neutral_fill`.
pub fn add_group_full(doc: &mut Document, selection_path: &str, spec: &NewLayerSpec) -> String {
    let name = resolved_name(doc, &spec.name, "Group");
    let mut group = empty_group(&name);
    group.color = spec.color;
    group.blend = spec.blend;
    group.opacity = spec.opacity;
    insert_node(doc, selection_path, group)
}

/// Insert a transparent raster layer for `name` (generated when empty) using
/// the tree-aware [`insert_node`] rule. Returns the new path, or empty for a
/// zero-dimension document.
pub fn add_layer_in(doc: &mut Document, selection_path: &str, name: &str) -> String {
    let spec = NewLayerSpec {
        name: name.to_string(),
        ..NewLayerSpec::default()
    };
    add_layer_full(doc, selection_path, &spec)
}

/// Insert an empty group for `name` (generated when empty) using the
/// tree-aware [`insert_node`] rule. Returns the new path.
pub fn add_group_in(doc: &mut Document, selection_path: &str, name: &str) -> String {
    let spec = NewLayerSpec {
        name: name.to_string(),
        ..NewLayerSpec::default()
    };
    add_group_full(doc, selection_path, &spec)
}

/// `Layer from Background…`: clear the Background flag, unlock all four locks,
/// and rename to the next free `Layer N` on the layer at `path`. Refuses a
/// non-background path (returns false, leaving the document unchanged).
pub fn layer_from_background(doc: &mut Document, path: &str) -> bool {
    let Some(layer) = resolve_path_mut(doc, path) else {
        return false;
    };
    if !layer.background {
        return false;
    }
    let name = next_layer_name(doc, "Layer");
    let Some(layer) = resolve_path_mut(doc, path) else {
        return false;
    };
    release_background(layer);
    layer.name = name;
    true
}

/// Make a Background (or a copy of one) an ordinary layer: unflagged,
/// unlocked, and given an opaque alpha channel so it can take transparency.
pub(super) fn release_background(layer: &mut Layer) {
    layer.background = false;
    layer.lock = LockFlags::default();
    if !layer.channels().iter().any(|c| c.id == -1) {
        let (w, h) = (
            layer.rect.width().max(0) as usize,
            layer.rect.height().max(0) as usize,
        );
        layer.channels_mut().push(Channel {
            id: -1,
            data: Plane::filled(w, h, 1, 255),
        });
    }
}

/// Whether `path` can become the Background: it is a raster layer that is not
/// already the Background, and the document has no Background yet.
pub fn can_background_from_layer(doc: &Document, path: &str) -> bool {
    resolve_path(doc, path).is_some_and(|layer| {
        !layer.is_group()
            && !layer.has_adjustment_content()
            && !layer.background
            && !doc.variables.protects_layer(layer)
    }) && !doc.layers.has_background()
}

pub fn background_from_layer(doc: &mut Document, path: &str) -> bool {
    if !can_background_from_layer(doc, path) {
        return false;
    }
    let Some(segments) = parse_path(path) else {
        return false;
    };
    let canvas = PsdRect {
        top: 0,
        left: 0,
        bottom: doc.height as i32,
        right: doc.width as i32,
    };
    if let Some(layer) = resolve_path_mut(doc, path) {
        // A Background is canvas-sized and opaque, so an empty or trimmed
        // layer grows to the canvas first (#1208). The conversion itself
        // outranks the layer's locks.
        let lock = layer.lock;
        layer.lock = LockFlags::default();
        let rect = if layer.rect.is_empty() {
            canvas
        } else {
            layer.rect.union(canvas)
        };
        if pictura_core::layer_bounds::grow_layer_to(layer, rect, "a Background").is_err() {
            layer.lock = lock;
            return false;
        }
        opaque_transparency(layer, [255, 255, 255]);
    }
    let promoted = doc.layers.promote_background(&segments).is_ok();
    if promoted {
        if let Some(layer) = resolve_path_mut(doc, path) {
            pictura_core::layer_comp::clear_layer_id(layer);
            pictura_codec::edit_layer(layer, |parts| {
                parts.extra_blocks.retain(|block| block.key != *b"shmd")
            });
        }
        doc.prune_variable_bindings();
    }
    promoted
}

/// Set every fully transparent pixel (`alpha == 0`) to `rgb` at full opacity,
/// leaving partially transparent pixels alone.
fn opaque_transparency(layer: &mut Layer, rgb: [u8; 3]) {
    let Some(alpha_index) = layer.channels().iter().position(|channel| channel.id == -1) else {
        return;
    };
    let transparent: Vec<usize> = layer.channels()[alpha_index]
        .data
        .iter()
        .enumerate()
        .filter_map(|(index, &alpha)| (alpha == 0).then_some(index))
        .collect();
    if transparent.is_empty() {
        return;
    }
    for channel in layer.channels_mut().iter_mut() {
        let value = match channel.id {
            0 => rgb[0],
            1 => rgb[1],
            2 => rgb[2],
            -1 => 255,
            _ => continue,
        };
        for &index in &transparent {
            if index < channel.data.len() {
                channel.data[index] = value;
            }
        }
    }
}
