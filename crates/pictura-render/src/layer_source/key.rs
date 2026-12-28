//! Content keys for the layer-source cache.

use std::collections::hash_map::DefaultHasher;
use std::hash::{Hash, Hasher};

use pictura_core::{Document, Layer, Plane, PsdRect, SmartObject, TypeTool, TILE};

use super::rect_key;

pub(crate) fn content_key(layer: &Layer, doc: &Document) -> u64 {
    content_key_by(layer, doc, None, |plane, _, _| Some(plane.ident())).unwrap_or(0)
}

/// [`content_key`] with every rectangle hashed relative to the layer's
/// origin, so a moved layer keeps the key (#1956). Only for plain pixel
/// layers: other content reads its position elsewhere.
pub(super) fn relative_content_key(layer: &Layer, doc: &Document) -> u64 {
    content_key_by(layer, doc, Some(origin(layer)), |plane, _, _| {
        Some(plane.ident())
    })
    .unwrap_or(0)
}

/// [`footprint_key`] with every rectangle hashed relative to the layer's
/// origin (#1956).
pub(super) fn relative_footprint_key(
    layer: &Layer,
    doc: &Document,
    footprint: PsdRect,
) -> Option<u64> {
    footprint_key_by(layer, doc, footprint, Some(origin(layer)))
}

pub(super) fn origin(layer: &Layer) -> [i32; 2] {
    [layer.rect.left, layer.rect.top]
}

/// [`content_key`] with each pixel plane keyed only by the generations of its
/// tiles that meet `footprint` (document space), so an edit outside the
/// footprint keeps the key (#1952). A feathered raster mask's footprint grows
/// by the feather's reach, since a build samples the feathered plane. `None`
/// when the layer's content is not plain pixels or a plane is not a tiled
/// single-channel plane of its rect.
pub(crate) fn footprint_key(layer: &Layer, doc: &Document, footprint: PsdRect) -> Option<u64> {
    footprint_key_by(layer, doc, footprint, None)
}

/// Whether `layer`'s content is plain pixels, the content the footprint key
/// covers.
pub(crate) fn plain_pixels(layer: &Layer) -> bool {
    !(layer.is_group()
        || layer.has_adjustment_content()
        || layer.adjustment().is_some()
        || layer.smart_object().is_some()
        || layer
            .type_tool()
            .or_else(|| layer.fallback_type_tool())
            .is_some())
}

fn footprint_key_by(
    layer: &Layer,
    doc: &Document,
    footprint: PsdRect,
    relative: Option<[i32; 2]>,
) -> Option<u64> {
    if !plain_pixels(layer) {
        return None;
    }
    content_key_by(layer, doc, relative, |plane, origin, pad| {
        tile_footprint(plane, origin, footprint.grow(pad))
    })
}

/// The generations of `plane`'s tiles that meet `footprint`; `plane` covers
/// `origin` in document space.
fn tile_footprint(plane: &Plane<u8>, origin: PsdRect, footprint: PsdRect) -> Option<u64> {
    let (w, h, channels) = plane.geometry()?;
    if channels != 1 || w != origin.width().max(0) as usize || h != origin.height().max(0) as usize
    {
        return None;
    }
    let mut hasher = DefaultHasher::new();
    (w, h).hash(&mut hasher);
    if let Some(part) = footprint.intersect(origin) {
        let cols = w.div_ceil(TILE);
        let local = |v: i32, o: i32| (v - o) as usize;
        let (x0, x1) = (
            local(part.left, origin.left) / TILE,
            (local(part.right, origin.left) - 1) / TILE,
        );
        let (y0, y1) = (
            local(part.top, origin.top) / TILE,
            (local(part.bottom, origin.top) - 1) / TILE,
        );
        for ty in y0..=y1 {
            for tx in x0..=x1 {
                let i = ty * cols + tx;
                (i, plane.tile_generation(i)).hash(&mut hasher);
            }
        }
    }
    Some(hasher.finish())
}

/// `relative`: hash rectangles relative to this origin instead of absolutely.
fn content_key_by(
    layer: &Layer,
    doc: &Document,
    relative: Option<[i32; 2]>,
    plane_key: impl Fn(&Plane<u8>, PsdRect, i32) -> Option<u64>,
) -> Option<u64> {
    let placed = |rect: PsdRect| match relative {
        Some([x, y]) => rect_key(super::moved::shift(rect, -x, -y)),
        None => rect_key(rect),
    };
    let mut hasher = DefaultHasher::new();
    layer.content_identity().hash(&mut hasher);
    relative.is_some().hash(&mut hasher);
    placed(layer.rect).hash(&mut hasher);
    doc.width.hash(&mut hasher);
    doc.height.hash(&mut hasher);
    doc.mode.hash(&mut hasher);
    for channel in layer.channels() {
        channel.id.hash(&mut hasher);
        plane_key(&channel.data, layer.rect, 0)?.hash(&mut hasher);
    }
    if let Some(mask) = layer.mask.as_ref() {
        placed(mask.rect).hash(&mut hasher);
        mask.default_color.hash(&mut hasher);
        mask.disabled.hash(&mut hasher);
        mask.density.hash(&mut hasher);
        mask.feather_bits.hash(&mut hasher);
        match mask.data.as_ref() {
            Some(data) => Some(plane_key(
                data,
                mask.rect,
                crate::mask_refine::mask_feather_reach(mask),
            )?),
            None => None,
        }
        .hash(&mut hasher);
    }
    if let Some(mask) = layer.vector_mask.as_ref().filter(|mask| mask.has_fill()) {
        mask.ident().hash(&mut hasher);
        mask.invert.hash(&mut hasher);
        mask.disabled.hash(&mut hasher);
        mask.density.hash(&mut hasher);
        mask.feather_bits.hash(&mut hasher);
    }
    if let Some(adjustment) = layer.adjustment() {
        adjustment.key.hash(&mut hasher);
        adjustment.data.ident().hash(&mut hasher);
    }
    for block in layer.extra_blocks() {
        block.key.hash(&mut hasher);
        block.data.ident().hash(&mut hasher);
    }
    if let Some(so) = layer.smart_object() {
        so.payload_digest().hash(&mut hasher);
        chain_hash(so).hash(&mut hasher);
    }
    if let Some(type_tool) = layer.type_tool().or_else(|| layer.fallback_type_tool()) {
        text_key(type_tool, layer.rect).hash(&mut hasher);
    }
    text_state_hash().hash(&mut hasher);
    Some(hasher.finish())
}

/// Global text rendering state that a composite of an embedded document can
/// read: the gamma curve, the font registry, and missing-glyph protection.
pub(super) fn text_state_hash() -> u64 {
    let mut hasher = DefaultHasher::new();
    crate::text_gamma::text_gamma()
        .map(f32::to_bits)
        .hash(&mut hasher);
    crate::fonts::generation().hash(&mut hasher);
    crate::fonts::missing_glyph_protection().hash(&mut hasher);
    hasher.finish()
}

pub(super) fn embedded_key(so: &SmartObject, doc: &Document) -> u64 {
    embedded_key_for_host(so, host_key(doc))
}

pub(super) fn embedded_key_for_host(so: &SmartObject, host: Option<u64>) -> u64 {
    let mut hasher = DefaultHasher::new();
    so.payload_digest().hash(&mut hasher);
    host.hash(&mut hasher);
    so.nesting.hash(&mut hasher);
    so.stack_mode.hash(&mut hasher);
    if let Some(filter) = crate::raw_object::develop_filter(so) {
        filter.options.ident().hash(&mut hasher);
        crate::raw_object::develop_enabled(so, filter).hash(&mut hasher);
    }
    text_state_hash().hash(&mut hasher);
    hasher.finish()
}

/// What of the host document an embedded source's render depends on: in a
/// CMYK source document, its image resources, which carry the CMYK profile the
/// source is mapped through (#1964).
pub(crate) fn host_key(doc: &Document) -> Option<u64> {
    (doc.source.mode() == Some(pictura_core::ColorMode::Cmyk)).then(|| doc.image_resources.ident())
}

pub(super) fn chain_hash(so: &SmartObject) -> u64 {
    chain_hash_prefix(so, so.smart_filters.len())
}

pub(super) fn chain_hash_prefix(so: &SmartObject, count: usize) -> u64 {
    let mut hasher = DefaultHasher::new();
    so.smart_filters_enabled.hash(&mut hasher);
    so.stack_mode.hash(&mut hasher);
    for filter in so.smart_filters.iter().take(count) {
        filter.enabled.hash(&mut hasher);
        filter.filter_id.hash(&mut hasher);
        filter.options.ident().hash(&mut hasher);
        filter.blend_mode.to_psd_key().hash(&mut hasher);
        filter.opacity.hash(&mut hasher);
    }
    hasher.finish()
}

pub(super) fn text_key(type_tool: &TypeTool, rect: PsdRect) -> u64 {
    let mut hasher = DefaultHasher::new();
    // ponytail: Debug allocates the whole type model on every key; a structural
    // hash is the upgrade if text-heavy documents show up in a profile.
    format!("{type_tool:?}").hash(&mut hasher);
    rect_key(rect).hash(&mut hasher);
    crate::fonts::generation().hash(&mut hasher);
    crate::fonts::missing_glyph_protection().hash(&mut hasher);
    hasher.finish()
}

pub(super) fn effect_digest(layer: &Layer) -> u64 {
    let mut hasher = DefaultHasher::new();
    layer.transparency_shapes.hash(&mut hasher);
    layer.layer_mask_hides_effects.hash(&mut hasher);
    layer.vector_mask_hides_effects.hash(&mut hasher);
    if let Some(block) = crate::layer_effects::block::effects_block(layer) {
        2u8.hash(&mut hasher);
        block.key.hash(&mut hasher);
        block.data.ident().hash(&mut hasher);
    } else if let Some(block) = layer.extra_block(b"lrFX") {
        1u8.hash(&mut hasher);
        block.data.ident().hash(&mut hasher);
    }
    hasher.finish()
}
