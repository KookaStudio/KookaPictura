use super::{edit::Edit as DocumentEdit, qobject::PictureView, PictureViewRust};
use core::pin::Pin;
use cxx_qt::CxxQtType;
use cxx_qt_lib::QString;
use pictura_script::script_host::{self, DocumentSnapshot, Edit, LayerSnapshot, Reply};
use serde_json::json;

pub(crate) fn script_document_state(view: &PictureView) -> QString {
    let rust = view.rust();
    let active_path = rust.layer_target.single();
    let snapshot = rust.session.doc.as_ref().map(|doc| DocumentSnapshot {
        width: view.document_width() as u32,
        height: view.document_height() as u32,
        active_layer: active_path
            .and_then(|path| pictura_render::resolve_path(doc, path))
            .map(|layer| LayerSnapshot {
                name: layer.name.clone(),
                opacity: f64::from(layer.opacity) * 100.0 / 255.0,
                visible: layer.visible,
            }),
    });
    let busy = busy(rust);
    QString::from(
        json!({
            "document": snapshot,
            "target": active_path,
            "generation": rust.session.document_generation.to_string(),
            "revision": rust.session.content_revision.to_string(),
            "history": rust.session.history.current_id().map(|id| format!("{id:?}")),
            "busy": busy,
        })
        .to_string(),
    )
}

fn busy(rust: &PictureViewRust) -> bool {
    rust.session.read_only()
        || rust.has_active_session()
        || rust.session.pending_previews.any()
        || rust.display_preview.is_some()
        || rust.placement.pending().is_some()
        || rust.document_job_pending()
        || rust.transform_pending()
        || rust.move_composite_pending()
        || rust.movement.lazy_pending()
}

pub(crate) fn script_publish(
    view: Pin<&mut PictureView>,
    label: &QString,
    state: &QString,
    response: &QString,
) -> QString {
    let response = response.to_string();
    if response.len() > script_host::MAX_REPLY_BYTES {
        return QString::from("Script helper response exceeds the protocol limit");
    }
    let Ok(reply) = serde_json::from_str::<Reply>(&response) else {
        return QString::from("Invalid script helper response");
    };
    let edits = match reply {
        Reply::Error { message } => return QString::from(message),
        Reply::Success { edits } => edits,
    };
    if !script_host::validate_edits(&edits) {
        return QString::from("Invalid script edit journal");
    }
    if edits.is_empty() {
        return QString::default();
    }
    let label = label.to_string();
    let mut error = QString::from("The document is unavailable for script edits");
    if state != &script_document_state(&view) || busy(view.rust()) {
        return QString::from("The script's document or layer changed");
    }
    view.edit(&label, |rust| {
        if busy(rust) {
            return DocumentEdit::None;
        }
        let Some(path) = rust.layer_target.single() else {
            return DocumentEdit::None;
        };
        let Some(mut doc) = rust.session.doc.snapshot() else {
            return DocumentEdit::None;
        };
        let mut outcome = DocumentEdit::None;
        for edit in edits {
            let Some(layer) = pictura_render::resolve_path(&doc, path) else {
                return DocumentEdit::None;
            };
            match edit {
                Edit::Rename { name } if name != layer.name => {
                    if !pictura_render::rename_path(&mut doc, path, &name) {
                        return DocumentEdit::None;
                    }
                    if outcome == DocumentEdit::None {
                        outcome = DocumentEdit::Meta;
                    }
                }
                Edit::Opacity { percent } => {
                    let opacity = (percent * 255.0 / 100.0).round() as u8;
                    if opacity != layer.opacity {
                        if pictura_render::set_opacity_paths(&mut doc, &[path], opacity) == 0 {
                            return DocumentEdit::None;
                        }
                        outcome = DocumentEdit::layer(path, true);
                    }
                }
                Edit::Visible { visible } => {
                    if pictura_render::set_visible_paths(&mut doc, &[path], visible) != 0 {
                        outcome = DocumentEdit::layer(path, true);
                    }
                }
                Edit::Action { .. } => {
                    if pictura_render::set_visible_paths(&mut doc, &[path], false) != 0 {
                        outcome = DocumentEdit::layer(path, true);
                    }
                }
                Edit::Rename { .. } => {}
            }
        }
        if outcome != DocumentEdit::None {
            rust.session.doc.set(Some(doc));
        }
        error = QString::default();
        outcome
    });
    error
}
