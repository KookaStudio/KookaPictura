//! Pictura Raw bridge commands.
//!
//! `apply_pictura_raw_filter` dispatches on the target: an embedded smart object
//! gets the camera-raw smart filter (settings retained), a plain raster pixel
//! layer is filtered destructively (no smart object, no settings), recording one
//! "Pictura Raw" history state. A refusal records nothing.
//! `layer_pictura_raw_settings` reads the stored settings back as bridge text so
//! the dialog can prefill, `layer_can_apply_pictura_raw` gates the menu, and
//! `pictura_raw_preview` renders a downscaled copy for the dialog's live preview.
//! `start_pictura_raw_job` runs the same apply as a document job (#1204), which
//! the menu command uses so a large layer does not freeze the window.

use super::image_view::buffer_to_image;
use super::impl_core::Outcome;
use super::qobject;
use crate::cxxqt_object::edit::{structural, Edit};
use core::pin::Pin;
use cxx_qt::CxxQtType;
use cxx_qt_lib::{QImage, QString};
use pictura_core::{Document, FilterMask, PicturaRawSettings};

/// The retained smart filter on an embedded smart object, else the destructive
/// filter; false when the engine refuses `path`.
fn apply_raw(
    doc: &mut Document,
    path: &str,
    settings: &PicturaRawSettings,
    selection: Option<FilterMask>,
) -> bool {
    if pictura_render::can_replace_smart_object_contents(doc, path) {
        pictura_render::apply_pictura_raw(doc, path, settings, selection)
    } else {
        pictura_render::apply_pictura_raw_destructive(doc, path, settings)
    }
}

/// Whether the edit at `path` appends a smart filter, whose mask takes the
/// selection; redeveloping an embedded raw file does not (#1466).
fn takes_selection(doc: &Document, path: &str) -> bool {
    pictura_render::can_replace_smart_object_contents(doc, path)
        && !pictura_render::resolve_path(doc, path)
            .and_then(|layer| layer.smart_object())
            .is_some_and(pictura_codec::is_raw_smart_object)
}

/// Start `Filter > Pictura Raw…` on `path` as a busy-bar document job: the
/// filter runs on a worker over a snapshot and lands as one "Pictura Raw"
/// state, damaging the layer's reach before and after. False (nothing started)
/// on a read-only view, a blocking transform, an ineligible target, or a
/// pending job.
pub(in crate::cxxqt_object) fn start_pictura_raw_job(
    view: Pin<&mut qobject::PictureView>,
    path: &QString,
    settings_text: &QString,
) -> bool {
    let rust = view.rust();
    if rust.session.read_only()
        || rust.modal_transform_blocks_edit()
        || !view.layer_can_apply_pictura_raw(path)
    {
        return false;
    }
    let settings = pictura_codec::pictura_raw_from_text(&settings_text.to_string());
    let path = path.to_string();
    let smart = rust
        .session
        .doc
        .as_ref()
        .is_some_and(|doc| takes_selection(doc, &path));
    let landed_path = path.clone();
    let selection = super::filter_tools::smart_apply::selection_mask(rust);
    // ponytail: the engine has no cancel checkpoints; a cancelled job's worker
    // runs to the end and its result is dropped.
    view.start_job(
        "Pictura Raw",
        move |doc| {
            let before = pictura_render::damage::influence(doc, &path);
            apply_raw(doc, &path, &settings, selection).then_some(Outcome {
                rect: before,
                ..Outcome::default()
            })
        },
        move |rust, outcome| {
            if smart {
                super::filter_tools::smart_apply::clear_selection_after_smart_filter(rust);
            }
            let after = rust
                .session
                .doc
                .as_ref()
                .and_then(|doc| pictura_render::damage::influence(doc, &landed_path));
            structural(outcome.rect, after)
        },
    )
}

impl qobject::PictureView {
    /// The full Pictura Raw settings attached to `path` in the bridge text form,
    /// or empty when the layer has no Pictura Raw smart filter. Read-only.
    pub fn layer_pictura_raw_settings(&self, path: &QString) -> QString {
        let settings = self
            .rust()
            .session
            .doc
            .as_ref()
            .and_then(|doc| pictura_render::resolve_path(doc, &path.to_string()))
            .and_then(|layer| layer.smart_object())
            .and_then(|so| {
                so.smart_filters
                    .iter()
                    .find(|filter| filter.filter_id == pictura_codec::CAMERA_RAW_FILTER_ID)
            })
            .map(|filter| pictura_codec::decode_pictura_raw_settings(&filter.options));
        match settings {
            Some(mut settings) => {
                settings.tools.clear_geometry();
                QString::from(pictura_codec::pictura_raw_to_text(&settings))
            }
            None => QString::default(),
        }
    }

    /// Whether `Filter > Pictura Raw…` can act on `path`: an embedded smart
    /// object with a payload, or a layer the destructive op accepts. Read-only,
    /// and independent of the conversion predicate.
    pub fn layer_can_apply_pictura_raw(&self, path: &QString) -> bool {
        let path = path.to_string();
        let rust = self.rust();
        let Some(doc) = rust.session.doc.as_ref() else {
            return false;
        };
        if path.is_empty() {
            return false;
        }
        pictura_render::can_replace_smart_object_contents(doc, &path)
            || pictura_render::can_apply_pictura_raw_destructive(doc, &path)
    }

    /// `Filter > Pictura Raw…`: apply `settings_text` to `path`. An embedded
    /// smart object gets the camera-raw smart filter (settings retained); a
    /// plain raster pixel layer is filtered destructively (no smart object, no
    /// settings). Records one "Pictura Raw" state on success; false (no state)
    /// without a document or target, or when the engine refuses.
    pub fn apply_pictura_raw_filter(
        mut self: Pin<&mut Self>,
        path: &QString,
        settings_text: &QString,
    ) -> bool {
        if self.rust().modal_transform_blocks_edit() {
            return false;
        }
        let settings = pictura_codec::pictura_raw_from_text(&settings_text.to_string());
        let path = path.to_string();
        let smart = self
            .rust()
            .session
            .doc
            .as_ref()
            .is_some_and(|doc| takes_selection(doc, &path));
        let applied = {
            let mut rust = self.as_mut().rust_mut();
            let mask = super::filter_tools::smart_apply::selection_mask(&rust);
            let Some(doc) = rust.session.doc.as_mut() else {
                return false;
            };
            apply_raw(doc, &path, &settings, mask)
        };
        if applied {
            if smart {
                let mut rust = self.as_mut().rust_mut();
                super::filter_tools::smart_apply::clear_selection_after_smart_filter(&mut rust);
            }
            self.as_mut()
                .edit("Pictura Raw", |_| Edit::Structural { damage: None });
        }
        applied
    }

    /// A downscaled preview of the layer at `path` rendered with `settings_text`,
    /// for the dialog's live preview. Read-only: the layer is never converted.
    /// A null image when there is no document or the target is ineligible.
    pub fn pictura_raw_preview(
        &self,
        path: &QString,
        settings_text: &QString,
        max_dim: i32,
    ) -> QImage {
        let settings = pictura_codec::pictura_raw_from_text(&settings_text.to_string());
        let rust = self.rust();
        let Some(doc) = rust.session.doc.as_ref() else {
            return QImage::default();
        };
        let Some(buffer) =
            pictura_render::preview_pictura_raw(doc, &path.to_string(), &settings, max_dim)
        else {
            return QImage::default();
        };
        // The layer is in the document working space; convert to sRGB for display.
        buffer_to_image(&pictura_codec::buffer_to_srgb(doc, &buffer))
    }
}
