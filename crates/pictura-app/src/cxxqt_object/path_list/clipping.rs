//! The clipping path designation (Paths panel menu ▸ Clipping Path…): which
//! saved path, by name, and its flatness. Rename and Delete Path keep it in
//! step (see `imp`).

use super::imp::{commit, saved_index};
use super::PictureView;
use core::pin::Pin;
use cxx_qt::CxxQtType;
use pictura_core::path::ClippingPath;

/// CS6's Flatness range in device pixels.
const FLATNESS_MIN: f64 = 0.2;
const FLATNESS_MAX: f64 = 100.0;

fn designation(view: &PictureView) -> Option<&ClippingPath> {
    view.rust().session.doc.as_ref()?.clipping_path.as_ref()
}

pub(super) fn paths_clipping_index(view: &PictureView) -> i32 {
    let Some(doc) = view.rust().session.doc.as_ref() else {
        return -1;
    };
    doc.clipping_path
        .as_ref()
        .and_then(|clip| doc.saved_paths.iter().position(|p| p.name == clip.name))
        .map_or(-1, |i| i as i32)
}

pub(super) fn paths_clipping_flatness(view: &PictureView) -> f64 {
    designation(view)
        .and_then(|clip| clip.flatness)
        .unwrap_or(0.0)
}

pub(super) fn paths_set_clipping(mut view: Pin<&mut PictureView>, i: i32, flatness: f64) -> bool {
    if view.rust().session.read_only() {
        return false;
    }
    let next = if i < 0 {
        None
    } else {
        let Some(i) = saved_index(&view, i) else {
            return false;
        };
        let Some(doc) = view.rust().session.doc.as_ref() else {
            return false;
        };
        Some(ClippingPath {
            name: doc.saved_paths[i].name.clone(),
            flatness: (flatness > 0.0).then(|| flatness.clamp(FLATNESS_MIN, FLATNESS_MAX)),
        })
    };
    {
        let mut rust = view.as_mut().rust_mut();
        let Some(doc) = rust.session.doc.as_mut() else {
            return false;
        };
        if doc.clipping_path == next {
            return false;
        }
        doc.clipping_path = next;
    }
    commit(view, "Clipping Path");
    true
}
