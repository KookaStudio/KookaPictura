//! Image Processor's non-persisting Raw decode and develop stage.

use super::imp::{decode_pending, decode_pending_from_bytes, develop_document, PendingRaw};
use super::store::{RawStores, StoreKind};
use super::PictureView;
use core::pin::Pin;
use cxx_qt::{CxxQtType, Threading};
use cxx_qt_lib::{QString, QStringList};
use pictura_codec::ImageBudget;
use pictura_core::{
    memory::{self, Governor, Reservation},
    Document, PicturaRawSettings,
};

/// Develop one source with its own supported settings or a prior accepted set.
/// The caller controls sequencing, cancellation and job-level memory admission.
#[allow(dead_code)]
pub(in crate::cxxqt_object) fn decode_for_processor(
    path: &str,
    budget: &ImageBudget,
    stores: &RawStores,
    reuse: Option<&PicturaRawSettings>,
) -> Result<(Document, PicturaRawSettings), String> {
    let pending = decode_pending(path, budget, stores, &|_, _| {})?;
    if let Some(record) = pending.record.as_deref() {
        pictura_codec::validate_raw_settings_xmp(record)?;
    }
    let settings = reuse.cloned().unwrap_or_else(|| pending.seed.clone());
    pictura_codec::validate_raw_settings(&settings)?;
    let opened = develop_document(pending, &settings, false, &|_, _| {})?;
    Ok((opened.doc, settings))
}

/// A bounded Raw input and the reservations retained while it is processed.
pub(in crate::cxxqt_object) struct BoundedRawSource {
    pub document: Document,
    #[cfg(test)]
    pub settings: Box<PicturaRawSettings>,
    _input: pictura_core::memory::Reservation<'static>,
    _decode: pictura_core::memory::Reservation<'static>,
    _develop: pictura_core::memory::Reservation<'static>,
}

pub(in crate::cxxqt_object) fn load_bounded_processor_raw(
    path: &str,
    store: i32,
    reuse: Option<&PicturaRawSettings>,
) -> Result<BoundedRawSource, String> {
    let governor = memory::governor();
    let (pending, input, decode) = admit_and_decode(governor, path, store, &|_, _| {})?;
    if let Some(record) = pending.record.as_deref() {
        pictura_codec::validate_raw_settings_xmp(record)?;
    }
    let settings = reuse.cloned().unwrap_or_else(|| pending.seed.clone());
    pictura_codec::validate_raw_settings(&settings)?;
    let estimate = u64::try_from(pending.source.camera.width)
        .ok()
        .and_then(|width| {
            u64::try_from(pending.source.camera.height)
                .ok()
                .and_then(|height| width.checked_mul(height))
        })
        .and_then(|pixels| pixels.checked_mul(64))
        .and_then(|bytes| bytes.checked_add(64 * 1024 * 1024))
        .ok_or("Raw develop memory estimate overflow.")?;
    let develop = governor
        .reserve(estimate, "Image Processor Raw develop")
        .map_err(|error| error.to_string())?;
    let opened = develop_document(pending, &settings, false, &|_, _| {})?;
    Ok(BoundedRawSource {
        document: opened.doc,
        #[cfg(test)]
        settings: Box::new(settings),
        _input: input,
        _decode: decode,
        _develop: develop,
    })
}

fn admit_and_decode<'a>(
    governor: &'a Governor,
    path: &str,
    store: i32,
    progress: &dyn Fn(u8, &str),
) -> Result<(PendingRaw, Reservation<'a>, Reservation<'a>), String> {
    const FILE_LIMIT: u64 = 32 * 1024 * 1024;
    const DECODE: u64 = 320 * 1024 * 1024;
    let input = governor
        .reserve(FILE_LIMIT, "Image Processor Raw input")
        .map_err(|error| error.to_string())?;
    let bytes = crate::cxxqt_object::helpers::safe_io::read_regular_capped(
        std::path::Path::new(path),
        FILE_LIMIT,
    )
    .map_err(|error| error.to_string())?;
    let decode = governor.reserve_if_room(DECODE).ok_or_else(|| {
        memory::MemoryError::Insufficient {
            purpose: "Image Processor Raw decode",
            bytes: DECODE,
        }
        .to_string()
    })?;
    let budget = ImageBudget {
        max_dimension: 8192,
        max_alloc_bytes: 64 * 1024 * 1024,
        max_document_bytes: 128 * 1024 * 1024,
        max_tiled_bytes: 128 * 1024 * 1024,
    };
    let stores = RawStores::for_user(StoreKind::from_index(store), false);
    let pending = decode_pending_from_bytes(path, &bytes, &budget, &stores, progress)?;
    Ok((pending, input, decode))
}

fn bounded_preview(path: &str, store: i32) -> Result<PendingRaw, String> {
    let (mut pending, input, decode) =
        admit_and_decode(memory::governor(), path, store, &|_, _| {})?;
    if let Some(record) = pending.record.as_deref() {
        pictura_codec::validate_raw_settings_xmp(record)?;
    }
    pictura_codec::validate_raw_settings(&pending.seed)?;
    pending.processor_reservations = Some((input, decode));
    Ok(pending)
}

/// Begin an isolated preview without writing a Raw settings record.
pub fn image_processor_raw_preview_start(
    mut view: Pin<&mut PictureView>,
    path: &QString,
    store: i32,
) {
    let path = path.to_string();
    view.as_mut().rust_mut().opening.set_raw(None);
    let request = view.as_mut().rust_mut().begin_open_request();
    let qt_thread = view.as_ref().get_ref().qt_thread();
    std::thread::spawn(move || {
        let decoded = bounded_preview(&path, store);
        qt_thread
            .queue(move |mut view| {
                let status = {
                    let mut rust = view.as_mut().rust_mut();
                    if rust.opening.cancelled() || request != rust.opening.request() {
                        return;
                    }
                    match decoded {
                        Ok(pending) => {
                            rust.opening.set_raw(Some(Box::new(pending)));
                            "raw".to_string()
                        }
                        Err(error) => format!("error:{error}"),
                    }
                };
                view.open_finished(
                    QString::from(status.as_str()),
                    QStringList::default(),
                    0,
                    false,
                );
            })
            .ok();
    });
}

/// Validate exactly the settings accepted from the preview dialog.
pub fn image_processor_raw_validate(view: &PictureView, settings: &QString) -> QString {
    if view.rust().opening.raw().is_none() {
        return QString::from("The Raw preview is no longer available.");
    }
    match pictura_codec::pictura_raw_from_text_checked(&settings.to_string()) {
        Ok(_) => QString::default(),
        Err(error) => QString::from(error.as_str()),
    }
}

#[cfg(test)]
#[path = "processor_tests.rs"]
mod tests;
