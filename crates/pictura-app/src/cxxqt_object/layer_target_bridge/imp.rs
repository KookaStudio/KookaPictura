use super::*;

use crate::cxxqt_object::document_session::SessionKind;
use core::pin::Pin;
use cxx_qt::CxxQtType;
use cxx_qt_lib::{QString, QStringList};

pub(super) fn set_layer_target(view: Pin<&mut PictureView>, paths: &QStringList, anchor: &QString) {
    let owned = paths.iter().map(ToString::to_string).collect();
    let anchor = (!anchor.is_empty()).then(|| anchor.to_string());
    update_layer_selection(view, owned, anchor);
}

pub(in crate::cxxqt_object) fn update_layer_selection(
    mut view: Pin<&mut PictureView>,
    paths: Vec<String>,
    anchor: Option<String>,
) -> bool {
    let mut target = view.rust().layer_target.clone();
    target.select(paths, anchor, view.rust().session.doc.as_ref());
    if target == view.rust().layer_target {
        return false;
    }
    let changes_anchor = view.rust().layer_target.anchor() != target.anchor();
    if changes_anchor {
        let live = &view.rust().session.live;
        let path_gesture = live.kind() == Some(SessionKind::Path);
        let path_transform = live.transform().is_some_and(|s| s.path_transform.is_some());
        if path_gesture || path_transform {
            view.as_mut().cancel_active_session();
        }
    }
    let rust = &mut *view.as_mut().rust_mut();
    if changes_anchor {
        rust.paths
            .set_active(crate::cxxqt_object::paths::ActivePath::None);
        rust.paths.set_editing(None);
    }
    rust.set_layer_target(target.clone());
    rust.session.history.set_current_target(&target);
    true
}

pub(super) fn selected_layer_paths(view: &PictureView) -> QStringList {
    view.rust()
        .layer_target
        .selected()
        .iter()
        .map(|path| QString::from(path.as_str()))
        .collect()
}

pub(super) fn layer_selection_anchor(view: &PictureView) -> QString {
    view.rust()
        .layer_target
        .anchor()
        .map(QString::from)
        .unwrap_or_default()
}

pub(super) fn select_layer_path(mut view: Pin<&mut PictureView>, path: &QString) {
    let path = path.to_string();
    update_layer_selection(view.as_mut(), vec![path.clone()], Some(path));
    view.as_mut().changed();
}

pub(super) fn clear_layer_target(mut view: Pin<&mut PictureView>) {
    update_layer_selection(view.as_mut(), Vec::new(), None);
    view.as_mut().changed();
}

pub(super) fn solo_set(mut view: Pin<&mut PictureView>, path: &QString) {
    let path = path.to_string();
    let (snapshot, paths) = {
        let rust = view.rust();
        let Some(doc) = rust.session.doc.as_ref() else {
            return;
        };
        if pictura_render::resolve_path(doc, &path).is_none() {
            return;
        }
        let snapshot: std::collections::HashMap<String, bool> = pictura_render::flatten_rows(doc)
            .into_iter()
            .map(|(candidate, _)| {
                let visible = pictura_render::resolve_path(doc, &candidate)
                    .is_some_and(|layer| layer.visible);
                (candidate, visible)
            })
            .collect();
        if snapshot.is_empty() {
            return;
        }
        let paths = solo_paths(doc, &path, &snapshot);
        (snapshot, paths)
    };
    {
        let rust = &mut *view.as_mut().rust_mut();
        rust.session.solo_snapshot = Some(snapshot);
    }
    let paths: QStringList = paths.into_iter().map(QString::from).collect();
    view.as_mut()
        .apply_visibility(&paths, &QString::from("Solo Visibility"));
}

pub(super) fn solo_restore(mut view: Pin<&mut PictureView>) {
    let visible: Option<Vec<String>> = {
        let rust = view.rust();
        rust.session.solo_snapshot.as_ref().map(|snapshot| {
            snapshot
                .iter()
                .filter(|(_, visible)| **visible)
                .map(|(path, _)| path.clone())
                .collect()
        })
    };
    let Some(visible) = visible else {
        return;
    };
    {
        let rust = &mut *view.as_mut().rust_mut();
        rust.session.solo_snapshot = None;
    }
    let visible: QStringList = visible.into_iter().map(QString::from).collect();
    view.as_mut()
        .apply_visibility(&visible, &QString::from("Restore Visibility"));
}

pub(super) fn solo_clear(mut view: Pin<&mut PictureView>) {
    let rust = &mut *view.as_mut().rust_mut();
    rust.session.solo_snapshot = None;
}

pub(super) fn solo_active(view: &PictureView) -> bool {
    view.rust().session.solo_snapshot.is_some()
}

pub(super) fn expansion_set(mut view: Pin<&mut PictureView>, paths: &QStringList) {
    let mut seen = std::collections::HashSet::new();
    let paths: Vec<String> = paths
        .iter()
        .map(ToString::to_string)
        .filter(|path| seen.insert(path.clone()))
        .collect();
    let rust = &mut *view.as_mut().rust_mut();
    rust.layers.set_expanded(paths);
}

pub(super) fn expansion_paths(view: &PictureView) -> QStringList {
    view.rust()
        .layers
        .expanded()
        .iter()
        .map(|path| QString::from(path.as_str()))
        .collect()
}

/// The layer, its ancestors, and a group's descendants that were visible in
/// the snapshot.
pub(super) fn solo_paths(
    doc: &pictura_core::Document,
    path: &str,
    snapshot: &std::collections::HashMap<String, bool>,
) -> Vec<String> {
    let mut result = vec![path.to_string()];
    let mut current = path;
    while let Some(parent) = pictura_render::parent_path(current) {
        result.push(parent.to_string());
        current = parent;
    }
    if pictura_render::resolve_path(doc, path).is_some_and(|layer| layer.is_group()) {
        let prefix = format!("{path}/");
        for (candidate, _) in pictura_render::flatten_rows(doc) {
            if candidate.starts_with(&prefix) && snapshot.get(&candidate).copied().unwrap_or(false)
            {
                result.push(candidate);
            }
        }
    }
    result.dedup();
    result
}
