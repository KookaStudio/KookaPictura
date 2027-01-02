//! Raw files as Smart Objects (#1466): the open that embeds the kept source's
//! file, and the decode that reopens an embedded one for the dialog.

use super::super::compatibility::NativeCompatibility;
use super::super::imp::{
    history_for, open_budget, start, store_opened_composite, OpenedDocument, OpenedPath,
};
use super::imp::{decode_with_record, document_name, with_as_shot, PendingRaw};
use super::PictureView;
use crate::cxxqt_object::helpers::safe_io;
use crate::layer_target::LayerTarget;
use core::pin::Pin;
use cxx_qt::{CxxQtType, Threading};
use cxx_qt_lib::{QString, QStringList};
use pictura_codec::{ImageBudget, RawFormat};
use pictura_core::{PicturaRawSettings, SmartObject};
use std::path::Path;
use std::sync::Arc;

pub(super) fn smart_object_document(
    pending: PendingRaw,
    settings: &PicturaRawSettings,
    gpu: bool,
    progress: &dyn Fn(u8, &str),
) -> Result<OpenedDocument, String> {
    if pending.info.rendered || !pending.workflow.object_compatible() {
        return Err("Raw Smart Objects require raw input at original size in sRGB without output sharpening or enhancement".into());
    }
    progress(5, "Reading file");
    let path = Path::new(&pending.path);
    let bytes = safe_io::read_regular_capped(path, safe_io::import_file_limit())
        .map_err(|error| format!("the file could not be read: {error}"))?;
    if pictura_codec::raw_settings_key(&bytes) != pending.key {
        return Err("the file changed after it was opened".to_string());
    }
    progress(20, "Developing");
    let mut doc = pictura_render::open_raw_smart_object(
        &document_name(&pending.path),
        &pending.info.name,
        bytes,
        Arc::unwrap_or_clone(pending.source),
        settings,
    )?;
    progress(85, "Preparing layers");
    pending.workflow.set_resolution(&mut doc, pending.info.ppi);
    store_opened_composite(&mut doc, gpu);
    let target = LayerTarget::for_opened(&doc, Some("0".to_string()));
    let history = history_for(&mut doc, &target, "Open");
    Ok(OpenedDocument {
        preview: None,
        doc,
        history,
        target,
        path: OpenedPath::Set(None),
        source_format: "psd".to_string(),
        pdf_password: None,
        compatibility: NativeCompatibility::default(),
        exr_source: None,
    })
}

pub fn open_raw_smart_object_start(mut view: Pin<&mut PictureView>, settings: &QString) {
    let settings = pictura_codec::pictura_raw_from_text(&settings.to_string());
    let pending = view.as_mut().rust_mut().opening.take_raw();
    let gpu = view.rust().gpu_compute;
    start(&mut view, move |progress| {
        let opened = pending
            .ok_or_else(|| "the raw file is no longer loaded".to_string())
            .and_then(|pending| smart_object_document(*pending, &settings, gpu, progress));
        match opened {
            Ok(opened) => (Some(opened), "ok".to_string(), Vec::new()),
            Err(reason) => (None, format!("error:{reason}"), Vec::new()),
        }
    });
}

/// The raw file `object` embeds, seeded from its develop settings, shown or
/// hidden. No settings store is read: the object holds its own.
pub(super) fn decode_embedded(
    object: &SmartObject,
    budget: &ImageBudget,
) -> Result<PendingRaw, String> {
    let bytes = object
        .payload()
        .ok_or_else(|| "the raw file is not embedded".to_string())?;
    let mut pending = decode_with_record(&object.filename, bytes, budget, &|_, _| {}, |_, _| None)?;
    if let Some(filter) = object
        .smart_filters
        .iter()
        .find(|filter| pictura_codec::is_raw_develop_filter(filter))
    {
        pending.seed = with_as_shot(
            pictura_codec::decode_pictura_raw_settings(&filter.options),
            pending.source.as_shot,
        );
    }
    Ok(pending)
}

/// The raw file at `path` to reopen in the dialog; refused when the layer keeps
/// pixels another application developed, whose settings are not readable here.
fn editable_object(view: &PictureView, path: &QString) -> Result<SmartObject, String> {
    let doc = view.rust().session.doc.as_ref();
    let baked = doc
        .and_then(|doc| pictura_render::resolve_path(doc, &path.to_string()))
        .is_some_and(pictura_render::keeps_baked_pixels);
    if baked {
        return Err(
            "this raw file was developed in another application, and editing it here would lose that look"
                .to_string(),
        );
    }
    raw_object(view, path)
        .cloned()
        .ok_or_else(|| "the layer does not embed a raw file".to_string())
}

fn raw_object<'a>(view: &'a PictureView, path: &QString) -> Option<&'a SmartObject> {
    let doc = view.rust().session.doc.as_ref()?;
    pictura_render::resolve_path(doc, &path.to_string())
        .and_then(|layer| layer.smart_object())
        .filter(|object| pictura_codec::is_raw_smart_object(object))
}

pub fn raw_smart_object_preview_start(
    mut view: Pin<&mut PictureView>,
    origin: &PictureView,
    path: &QString,
) {
    let object = editable_object(origin, path);
    view.as_mut().rust_mut().opening.set_raw(None);
    let (budget, _) = open_budget();
    let request = view.as_mut().rust_mut().begin_open_request();
    let qt_thread = view.as_ref().get_ref().qt_thread();
    std::thread::spawn(move || {
        let decoded = object.and_then(|object| decode_embedded(&object, &budget));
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
                        Err(reason) => format!("error:{reason}"),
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

pub fn raw_smart_object_suffix(view: &PictureView, path: &QString) -> QString {
    QString::from(
        raw_object(view, path)
            .map_or_else(String::new, suffix)
            .as_str(),
    )
}

/// The embedded file's own extension, else its container's usual one.
fn suffix(object: &SmartObject) -> String {
    let own = Path::new(&object.filename)
        .extension()
        .map(|extension| extension.to_string_lossy().to_lowercase())
        .filter(|extension| extension.chars().all(|c| c.is_ascii_alphanumeric()));
    own.unwrap_or_else(|| {
        match object.payload().and_then(pictura_codec::sniff_raw) {
            Some(RawFormat::Dng) => "dng",
            _ => "raw",
        }
        .to_string()
    })
}

#[cfg(test)]
mod tests {
    use super::super::store::{RawStores, StoreKind};
    use super::super::tests::{fixture_dng, temp_dir};
    use super::*;

    #[test]
    fn raw_object_refuses_a_changed_file() {
        let path = temp_dir().join("shot.dng");
        std::fs::write(&path, fixture_dng(16, 12, true, None)).unwrap();
        let stores = RawStores::for_user(StoreKind::from_index(1), false);
        let decode = || {
            super::super::imp::decode_pending(
                path.to_str().unwrap(),
                &ImageBudget::default(),
                &stores,
                &|_, _| {},
            )
            .unwrap()
        };
        let mut settings = decode().seed;
        settings.basic.exposure = Some(1.0);
        let opened = smart_object_document(decode(), &settings, false, &|_, _| {}).unwrap();
        let object = opened.doc.layers[0].smart_object().unwrap();
        assert_eq!(suffix(object), "dng");
        let again = decode_embedded(object, &ImageBudget::default()).unwrap();
        assert_eq!(again.seed.basic.exposure, Some(1.0));

        let pending = decode();
        std::fs::write(&path, fixture_dng(18, 12, true, None)).unwrap();
        let error = smart_object_document(pending, &settings, false, &|_, _| {})
            .err()
            .unwrap();
        assert!(error.contains("changed"), "{error}");
    }
}
