//! Stack-mode frame composition and reduction for embedded smart objects.

use std::collections::HashMap;
use std::sync::{Mutex, OnceLock};

use pictura_core::{Document, Layer, PixelBuffer, SmartObject, StackMode};

use super::{decode_payload, merged_source, MAX_EMBED_NESTING};

/// The per-band frame memory budget: `frames × rows × width × 4` bytes.
const FRAME_BUDGET: usize = 32 * 1024 * 1024;
/// The band never exceeds this many rows.
const MAX_BAND_ROWS: u32 = 256;
/// Keep source facts in their own small cache, independent of pixel pressure.
const MAX_SOURCE_INFO_ENTRIES: usize = 256;

#[derive(Clone, Copy)]
pub(crate) struct EmbeddedSourceInfo {
    pub(crate) width: u32,
    pub(crate) height: u32,
    visible_frames: usize,
}

impl EmbeddedSourceInfo {
    fn from_document(doc: &Document) -> Self {
        Self {
            width: doc.width,
            height: doc.height,
            visible_frames: doc.layers.iter().filter(|layer| layer.visible).count(),
        }
    }
}

fn source_infos() -> &'static Mutex<HashMap<u64, Option<EmbeddedSourceInfo>>> {
    static INFO: OnceLock<Mutex<HashMap<u64, Option<EmbeddedSourceInfo>>>> = OnceLock::new();
    INFO.get_or_init(|| Mutex::new(HashMap::new()))
}

pub(super) fn purge_source_infos() {
    source_infos()
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .clear();
}

fn remember_source_info(key: u64, info: Option<EmbeddedSourceInfo>) {
    let mut infos = source_infos().lock().unwrap_or_else(|e| e.into_inner());
    if infos.len() >= MAX_SOURCE_INFO_ENTRIES && !infos.contains_key(&key) {
        infos.clear();
    }
    infos.insert(key, info);
}

pub(crate) fn remember_valid_source(so: &SmartObject, doc: &Document) {
    if let Some(key) = so.payload_identity() {
        remember_source_info(key, Some(EmbeddedSourceInfo::from_document(doc)));
    }
}

#[cfg(test)]
thread_local! {
    static SOURCE_INFO_DECODES: std::cell::Cell<usize> = const { std::cell::Cell::new(0) };
}

#[cfg(test)]
pub(crate) fn source_info_decodes() -> usize {
    SOURCE_INFO_DECODES.with(std::cell::Cell::get)
}

/// Validate the payload once for the command providers and retain dimensions
/// and visible frame count. Only the compact result survives each decode.
pub(crate) fn embedded_source_info(so: &SmartObject) -> Option<EmbeddedSourceInfo> {
    let key = so.payload_identity()?;
    let cached = source_infos()
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .get(&key)
        .copied();
    if let Some(info) = cached {
        return info;
    }
    let bytes = so.payload().filter(|payload| !payload.is_empty())?;
    let _span = crate::metrics::phase("embedded_source_info", true);
    #[cfg(test)]
    SOURCE_INFO_DECODES.with(|count| count.set(count.get() + 1));
    let info = pictura_codec::read_psd(bytes)
        .ok()
        .as_ref()
        .map(EmbeddedSourceInfo::from_document);
    let insert = || remember_source_info(key, info);
    if let Some(job) = pictura_core::job::current() {
        job.commit_if_active(insert).ok()?;
    } else {
        insert();
    }
    info
}

pub(crate) fn stack_frame_count(so: &SmartObject) -> Option<usize> {
    if so.kind != pictura_core::SmartObjectKind::Embedded || so.nesting >= MAX_EMBED_NESTING {
        return None;
    }
    embedded_source_info(so).map(|info| info.visible_frames)
}

/// The reduced stack source when the object carries a mode and has at least two
/// visible frames; otherwise the ordinary merged source. The caller caches the
/// result under a key that includes the active mode.
pub(super) fn stack_or_merged(so: &SmartObject, host: Option<&Document>) -> Option<PixelBuffer> {
    if pictura_codec::is_raw_smart_object(so) {
        let pixels = crate::raw_object::develop_source(so)?;
        return Some(match host {
            Some(doc) => crate::document_ops::source_in_document_mode(doc, pixels),
            None => pixels,
        });
    }
    let embedded = decode_payload(so, host)?;
    let pixels = stack_or_merged_document(&embedded, so.stack_mode)?;
    Some(match host {
        Some(doc) => super::in_host_mode(doc, embedded, pixels),
        None => pixels,
    })
}

pub(super) fn stack_or_merged_document(
    embedded: &Document,
    mode: Option<StackMode>,
) -> Option<PixelBuffer> {
    if let Some(mode) = mode {
        if let Some(buffer) = reduce_document(embedded, mode) {
            return Some(buffer);
        }
    }
    if pictura_core::job::current().is_some_and(|job| job.cancelled()) {
        return None;
    }
    merged_source(embedded)
}

fn reduce_document(doc: &Document, mode: StackMode) -> Option<PixelBuffer> {
    let job = pictura_core::job::current();
    let stopped = || job.as_ref().is_some_and(|job| job.cancelled());
    let mut frames = Vec::<&Layer>::new();
    for layer in &doc.layers {
        if stopped() {
            return None;
        }
        if layer.visible {
            frames.push(layer);
        }
    }
    if frames.len() < 2 || doc.width == 0 || doc.height == 0 {
        return None;
    }
    let band_rows = band_rows(doc.width, frames.len(), doc.height);
    let out_width = doc.width as usize;
    let out_plane = out_width * doc.height as usize;
    let mut out = super::allocate_source_buffer(doc.width, doc.height, 4)?;
    let mut y0 = 0;
    while y0 < doc.height {
        let rows = band_rows.min(doc.height - y0);
        let mut bands = Vec::with_capacity(frames.len());
        for layer in &frames {
            if stopped() {
                return None;
            }
            bands.push(crate::composite_region::composite_layer_region(
                layer, doc, 0, y0, doc.width, rows,
            ));
        }
        let reduced = pictura_core::reduce_stack_cancellable(&bands, mode)?;
        let band_plane = out_width * rows as usize;
        let out_data = out.data.as_mut_slice();
        let band_data = reduced.data.as_slice();
        for channel in 0..4 {
            for row in 0..rows as usize {
                if stopped() {
                    return None;
                }
                let src = channel * band_plane + row * out_width;
                let dst = channel * out_plane + (y0 as usize + row) * out_width;
                out_data[dst..dst + out_width].copy_from_slice(&band_data[src..src + out_width]);
            }
        }
        y0 += rows;
    }
    (!stopped()).then_some(out)
}

fn band_rows(width: u32, frames: usize, height: u32) -> u32 {
    let per_row = width as usize * frames.max(1) * 4;
    let rows = (FRAME_BUDGET / per_row.max(1)).clamp(1, MAX_BAND_ROWS as usize);
    (rows as u32).min(height.max(1))
}
