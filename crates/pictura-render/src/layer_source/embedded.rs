//! Embedded Smart Object source caching, editor warmup and thumbnail sampling.

use super::*;

/// The decoded embedded source of `so` at its own resolution, or `None` when
/// it is not an embedded object, has an empty payload, does not decode, or is
/// nested deeper than [`MAX_EMBED_NESTING`].
pub(crate) fn embedded_source(so: &SmartObject, doc: &Document) -> Option<Arc<PixelBuffer>> {
    if so.kind != pictura_core::SmartObjectKind::Embedded || so.nesting >= MAX_EMBED_NESTING {
        return None;
    }
    so.payload().filter(|p| !p.is_empty())?;
    cached_buffer(Kind::Embedded, key::embedded_key(so, doc), || {
        let src = stack::stack_or_merged(so)?;
        Some(crate::document_ops::source_in_document_mode(doc, src))
    })
}

/// The cached embedded source. A miss or in-flight build never starts work.
pub(crate) fn embedded_source_if_ready(
    so: &SmartObject,
    doc: &Document,
) -> Option<Arc<PixelBuffer>> {
    if !ready_source_key_allowed(so) {
        return None;
    }
    ready_buffer(Key::new(Kind::Embedded, key::embedded_key(so, doc)))
}

pub(super) fn ready_source_key_allowed(so: &SmartObject) -> bool {
    // Hashing an unstamped tiled payload would materialize it on the caller's thread.
    so.payload_digest != 0
        || !so
            .payload_plane()
            .is_some_and(pictura_core::Plane::is_tiled)
}

/// The embedded source as decoded, before any host-document mapping: what
/// Place records CMYK encodings from. Not cached.
pub(crate) fn decoded_embedded_source(so: &SmartObject) -> Option<PixelBuffer> {
    if so.kind != pictura_core::SmartObjectKind::Embedded || so.nesting >= MAX_EMBED_NESTING {
        return None;
    }
    so.payload().filter(|p| !p.is_empty())?;
    stack::stack_or_merged(so)
}

/// Unfiltered pixels for sampling a channel-less Smart Object. Prefer the
/// worker's exact placement when the native source exceeds the cache budget.
pub(crate) fn unfiltered_smart_source(layer: &Layer, doc: &Document) -> Option<Arc<PixelBuffer>> {
    let source = layer.smart_object()?;
    ready_edited_placement(source, doc, layer.rect).or_else(|| embedded_source(source, doc))
}

/// Sample the unfiltered source for the Layers panel. On a cold miss retain
/// only a preview, so a thumbnail cannot displace a large Camera Raw result
/// by admitting another full-resolution image.
pub fn smart_object_thumbnail_source(
    layer: &Layer,
    width: i32,
    height: i32,
) -> Option<Arc<PixelBuffer>> {
    let source = layer.smart_object()?;
    if source.kind != pictura_core::SmartObjectKind::Embedded || source.nesting >= MAX_EMBED_NESTING
    {
        return None;
    }
    if let Some(buffer) = ready_buffer(Key::new(
        Kind::EditedPlacement,
        edited_placement_key(source, None, layer.rect),
    ))
    .or_else(|| {
        ready_buffer(Key::new(
            Kind::Embedded,
            key::embedded_key_for_host(source, None),
        ))
    }) {
        return Some(buffer);
    }
    let rect = PsdRect {
        left: 0,
        top: 0,
        right: width,
        bottom: height,
    };
    cached_buffer(
        Kind::Thumbnail,
        edited_placement_key(source, None, rect),
        || {
            let pixels = stack::stack_or_merged(source)?;
            crate::smart_source::scale_smart_source(&pixels, rect, rect)
        },
    )
}

pub(crate) fn warm_edited_filters(layer: &Layer, doc: &Document) {
    let Some(source) = layer.smart_object() else {
        return;
    };
    if !source.smart_filters_enabled || !crate::composite_route::smart_filters_apply(layer) {
        return;
    }
    let Some((_, working, _)) = filtered_source_key(layer, doc) else {
        return;
    };
    let bytes = working.width() as u64 * working.height() as u64 * 4;
    if bytes <= budget() as u64
        && (embedded_source_if_ready(source, doc).is_some()
            || ready_edited_placement(source, doc, layer.rect).is_some())
    {
        let _ = filtered_source(layer, doc);
    }
}

/// Admit a raw Smart Object's developed `pixels` as its source, unless the
/// byte-budgeted cache cannot keep them.
pub(crate) fn warm_raw_source(source: &SmartObject, doc: &Document, pixels: PixelBuffer) {
    if pixels.data.len() > budget() {
        return;
    }
    let _ = cached_buffer(Kind::Embedded, key::embedded_key(source, doc), || {
        Some(crate::document_ops::source_in_document_mode(doc, pixels))
    });
}

/// Prepare the pixels for a validated editor revision without decoding it
/// twice. Do not build an artifact the byte-budgeted cache cannot keep.
pub(crate) fn warm_edited_source(
    source: &SmartObject,
    doc: &Document,
    placement: PsdRect,
    mut embedded: Document,
) {
    remember_valid_source(source, &embedded);
    let bytes = u64::from(embedded.width) * u64::from(embedded.height) * 4;
    if source.nesting >= MAX_EMBED_NESTING {
        return;
    }
    let key = if bytes <= budget() as u64 {
        (Kind::Embedded, key::embedded_key(source, doc))
    } else {
        let placed_bytes = u64::from(placement.width().max(0) as u32)
            * u64::from(placement.height().max(0) as u32)
            * 4;
        if placed_bytes == 0 || placed_bytes > budget() as u64 {
            return;
        }
        (
            Kind::EditedPlacement,
            edited_placement_key(source, key::host_key(doc), placement),
        )
    };
    let _ = cached_buffer(key.0, key.1, || {
        set_embedded_nesting(&mut embedded, source.nesting);
        let buffer = stack::stack_or_merged_document(&embedded, source.stack_mode)?;
        let buffer = crate::document_ops::source_in_document_mode(doc, buffer);
        match key.0 {
            Kind::EditedPlacement => {
                crate::smart_source::scale_smart_source(&buffer, placement, placement)
            }
            _ => Some(buffer),
        }
    });
}

fn edited_placement_key(source: &SmartObject, host: Option<u64>, placement: PsdRect) -> u64 {
    let mut hasher = DefaultHasher::new();
    key::embedded_key_for_host(source, host).hash(&mut hasher);
    placement.width().hash(&mut hasher);
    placement.height().hash(&mut hasher);
    hasher.finish()
}

pub(crate) fn ready_edited_placement(
    source: &SmartObject,
    doc: &Document,
    rect: PsdRect,
) -> Option<Arc<PixelBuffer>> {
    if source.kind != pictura_core::SmartObjectKind::Embedded || source.nesting >= MAX_EMBED_NESTING
    {
        return None;
    }
    ready_buffer(Key::new(
        Kind::EditedPlacement,
        edited_placement_key(source, key::host_key(doc), rect),
    ))
}
