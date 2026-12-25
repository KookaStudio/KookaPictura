use super::*;

mod picking;
mod selection_ops;
mod shape_layer_operations;
pub(in crate::cxxqt_object) use picking::editable_shape_layer;
pub(super) use picking::{
    path_editable_shape_layer, path_focus_shape_layer, path_pick_shape_layer,
    path_selected_shape_outlines, path_selection_hit, path_selection_target_editable,
};
pub(in crate::cxxqt_object) use selection_ops::snap_subpath_edges;
pub(super) use selection_ops::{path_align_edges, path_arrange_components, path_drag_segment};
pub(super) use shape_layer_operations::{
    path_apply_selected_shape_layer_operation, path_selected_shape_layer_operation_state,
};

mod merge_components;
pub(super) use merge_components::{path_apply_component_operation, path_merge_shape_components};

use super::super::PictureViewRust;
use crate::cxxqt_object::edit::Edit;
use core::pin::Pin;
use cxx_qt::CxxQtType;
use cxx_qt_lib::QString;
use pictura_core::path::{HandleSide, NamedPath, PathPoint, VectorPath};
use pictura_core::{Document, Ruler};

use super::mirror::{apply_mirror, forget_started, mirror_newest, note_started, owed_mirror};

/// The Paths panel row the path calls edit (CS6 shows and edits only the
/// selected path).
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub(in crate::cxxqt_object) enum ActivePath {
    /// No row is selected: no path is shown.
    None,
    Work,
    /// `Document::saved_paths[i]`.
    Saved(usize),
    /// The selected layer's vector mask (`<layer> Vector Mask`); reads as no
    /// path while the selected layer has none (see [`layer_target`]).
    VectorMask,
}

/// `active` resolved against `doc`: a saved index an undo removed reads as no
/// active path.
pub(in crate::cxxqt_object) fn active_in(doc: &Document, active: ActivePath) -> ActivePath {
    match active {
        ActivePath::Saved(i) if i >= doc.saved_paths.len() => ActivePath::None,
        other => other,
    }
}

pub(super) fn active_path_mut(doc: &mut Document, active: ActivePath) -> Option<&mut VectorPath> {
    match active_in(doc, active) {
        ActivePath::None | ActivePath::VectorMask => None,
        ActivePath::Work => Some(&mut doc.work_path),
        ActivePath::Saved(i) => Some(&mut doc.saved_paths[i].path),
    }
}

/// Make sure a drawing tool has a path to draw on: with no active path, a new
/// (empty) Work Path replaces the old one, as CS6's Pen does when no row is
/// selected. No history: the drawing edit records it.
pub(in crate::cxxqt_object) fn begin_drawing(mut view: Pin<&mut PictureView>) {
    if layer_target(view.rust()).is_some() {
        return;
    }
    let mut rust = view.as_mut().rust_mut();
    let active = rust.paths.active();
    let Some(doc) = rust.session.doc.as_mut() else {
        return;
    };
    if matches!(
        active_in(doc, active),
        ActivePath::None | ActivePath::VectorMask
    ) {
        doc.work_path = VectorPath::default();
        rust.paths.set_active(ActivePath::Work);
    }
}

/// The layer whose outline the tools edit: the selected layer's vector mask
/// while its Paths row is active (every path tool, the Pen included), or the
/// active shape layer's outline or path-type layer's Type Path while the layer
/// target is on (Path Selection, Direct Selection, the shape tools). `None`
/// edits the active Paths row.
pub(in crate::cxxqt_object) fn layer_target(rust: &PictureViewRust) -> Option<String> {
    let path = if rust.paths.on_layer() && rust.paths.selection_focus() {
        rust.layer_target.anchor()?
    } else {
        rust.layer_target.single()?
    };
    let layer = pictura_render::resolve_path(rust.session.doc.as_ref()?, path)?;
    let shape = pictura_render::is_shape_layer(layer) || layer_type_path(layer).is_some();
    let target = if shape {
        rust.paths.on_layer()
    } else {
        rust.paths.active() == ActivePath::VectorMask && layer.vector_mask.is_some()
    };
    target.then(|| path.to_string())
}

/// The selected non-shape layer with a vector mask: the layer the Paths
/// panel's vector-mask row stands for.
pub(in crate::cxxqt_object) fn vector_mask_layer(rust: &PictureViewRust) -> Option<String> {
    let path = rust.layer_target.single()?;
    let layer = pictura_render::resolve_path(rust.session.doc.as_ref()?, path)?;
    (!pictura_render::is_shape_layer(layer) && layer.vector_mask.is_some())
        .then(|| path.to_string())
}

pub(in crate::cxxqt_object) fn path(view: &PictureView) -> Option<VectorPath> {
    let rust = view.rust();
    let doc = rust.session.doc.as_ref()?;
    let Some(target) = layer_target(rust) else {
        return Some(match active_in(doc, rust.paths.active()) {
            ActivePath::None | ActivePath::VectorMask => VectorPath::default(),
            ActivePath::Work => doc.work_path.clone(),
            ActivePath::Saved(i) => doc.saved_paths[i].path.clone(),
        });
    };
    let layer = pictura_render::resolve_path(doc, &target)?;
    let mut path = VectorPath::default();
    if let Some(subpath) = layer_type_path(layer) {
        path.add_subpath(subpath.clone());
        return Some(path);
    }
    if let Some(mask) = &layer.vector_mask {
        path.fill_rule = if mask
            .subpaths
            .iter()
            .any(|sp| sp.fill_rule == pictura_core::VectorFillRule::NonZero)
        {
            pictura_core::VectorFillRule::NonZero
        } else {
            pictura_core::VectorFillRule::EvenOdd
        };
    }
    for subpath in pictura_render::vector_mask_paths(layer, doc.width, doc.height)? {
        path.add_subpath(subpath);
    }
    // The outline is rebuilt from the mask bytes, which keep no Pen session.
    if let Some((layer, sp)) = rust.paths.editing() {
        if *layer == target {
            path.set_editing_subpath(Some(*sp));
        }
    }
    Some(path)
}

/// Apply `edit` to the active path; `None` without a document or active path.
pub(in crate::cxxqt_object) fn edit<T>(
    view: Pin<&mut PictureView>,
    edit: impl FnOnce(&mut VectorPath) -> T,
) -> Option<T> {
    edit_target(view, None, edit)
}

/// Apply `edit` to the target path. On a shape layer a change rewrites its
/// outline and recomposites; it keeps the shape live only when `moved_by`
/// says the edit moved it whole (the live box moves with it), and otherwise
/// turns it into a regular path.
pub(super) fn edit_target<T>(
    view: Pin<&mut PictureView>,
    moved_by: Option<(f64, f64)>,
    edit: impl FnOnce(&mut VectorPath) -> T,
) -> Option<T> {
    edit_target_with(view, moved_by, false, edit)
}

/// [`edit_target`] for one step of a live drag: a shape layer's composite is
/// put off until [`flush_path_drag`] (the release), while the overlay shows
/// the moving outline, so a step costs no composite of the shape (#1185).
pub(super) fn drag_target<T>(
    view: Pin<&mut PictureView>,
    moved_by: Option<(f64, f64)>,
    edit: impl FnOnce(&mut VectorPath) -> T,
) -> Option<T> {
    edit_target_with(view, moved_by, true, edit)
}

/// Composite what a live drag put off, if anything.
pub(super) fn flush_path_drag(mut view: Pin<&mut PictureView>) {
    match view.as_mut().rust_mut().paths.take_drag_damage() {
        Some(Some(rect)) => {
            view.as_mut().refresh_regions(&[rect]);
            view.as_mut().changed();
        }
        Some(None) => view.as_mut().recomposite(),
        None => {}
    }
}

fn edit_target_with<T>(
    mut view: Pin<&mut PictureView>,
    moved_by: Option<(f64, f64)>,
    defer: bool,
    edit: impl FnOnce(&mut VectorPath) -> T,
) -> Option<T> {
    let Some(target) = layer_target(view.rust()) else {
        let mut rust = view.rust_mut();
        let active = rust.paths.active();
        return rust
            .session
            .doc
            .as_mut()
            .and_then(|doc| active_path_mut(doc, active))
            .map(edit);
    };
    let before = path(&view)?;
    let mut after = before.clone();
    let out = edit(&mut after);
    view.as_mut()
        .rust_mut()
        .paths
        .set_editing(after.editing_subpath().map(|sp| (target.clone(), sp)));
    if after != before && is_type_target(view.rust(), &target) {
        if !set_type_path(view.as_mut(), &target, &after.subpaths) {
            return None;
        }
        if !defer {
            flush_path_drag(view.as_mut());
        }
    } else if after != before {
        // The outline moves in place, so only the layer's reach before and
        // after the edit is recomposited; a drag no longer composites the
        // whole document on every pointer move (#1185).
        let damage = {
            let mut rust = view.as_mut().rust_mut();
            let doc = rust.session.doc.as_mut()?;
            let (width, height) = (doc.width, doc.height);
            let reach_before = pictura_render::damage::content_influence(doc, &target);
            let layer = pictura_render::resolve_path_mut(doc, &target)?;
            pictura_render::set_layer_shape_paths(layer, &after.subpaths, width, height);
            let live = pictura_render::layer_live_shape(layer)
                .zip(moved_by)
                .map(|(live, (dx, dy))| live.translated(dx, dy));
            pictura_render::set_layer_live_shape(layer, live.as_ref());
            let reach_after = pictura_render::damage::content_influence(doc, &target);
            let damage = pictura_render::damage::union(reach_before, reach_after);
            // A step joins whatever an earlier step of the drag put off.
            match rust.paths.take_drag_damage() {
                None => damage,
                Some(pending) => pictura_render::damage::union(pending, damage),
            }
        };
        view.as_mut().rust_mut().paths.set_drag_damage(Some(damage));
        if !defer {
            flush_path_drag(view.as_mut());
        }
    }
    Some(out)
}

pub(super) fn path_selection_target_key(view: &PictureView) -> QString {
    let rust = view.rust();
    QString::from(format!(
        "{}:{:?}:{:?}",
        rust.session.document_generation,
        rust.paths.active(),
        layer_target(rust)
    ))
}

pub(super) fn path_set_selection_focus(mut view: Pin<&mut PictureView>, on: bool) {
    view.as_mut().rust_mut().paths.set_selection_focus(on);
}

pub(super) fn path_set_layer_target(mut view: Pin<&mut PictureView>, on: bool) {
    view.as_mut().rust_mut().paths.set_on_layer(on);
}

pub(super) fn path_target_is_live_shape(view: &PictureView) -> bool {
    let rust = view.rust();
    layer_target(rust)
        .and_then(|target| pictura_render::resolve_path(rust.session.doc.as_ref()?, &target))
        .and_then(pictura_render::layer_live_shape)
        .is_some()
}

pub(super) fn path_layer_target(view: &PictureView) -> bool {
    view.rust().paths.on_layer()
}

pub(super) fn path_target_name(view: &PictureView) -> String {
    let rust = view.rust();
    layer_target(rust)
        .and_then(|target| pictura_render::resolve_path(rust.session.doc.as_ref()?, &target))
        .map_or_else(String::new, |layer| layer.name.clone())
}

pub(super) fn path_target_is_layer(view: &PictureView) -> bool {
    layer_target(view.rust()).is_some()
}

pub(super) fn path_convert_live_shape(mut view: Pin<&mut PictureView>) -> bool {
    if !path_target_is_live_shape(&view) {
        return false;
    }
    let mut rust = view.as_mut().rust_mut();
    let target = layer_target(&rust);
    target
        .and_then(|target| pictura_render::resolve_path_mut(rust.session.doc.as_mut()?, &target))
        .map(|layer| pictura_render::set_layer_live_shape(layer, None))
        .is_some()
}

pub(super) fn commit(mut view: Pin<&mut PictureView>, label: &str) {
    flush_path_drag(view.as_mut());
    view.as_mut().edit(label, |_| Edit::Meta);
}

pub(super) fn index(i: i32) -> Option<usize> {
    usize::try_from(i).ok()
}

pub(super) fn snap(from: (f64, f64), to: (f64, f64), constrain: bool) -> (f64, f64) {
    if constrain {
        Ruler::constrained(from, to).b
    } else {
        to
    }
}

pub(super) fn path_subpath_count(view: &PictureView) -> i32 {
    path(view).map_or(0, |p| p.subpaths.len() as i32)
}

pub(super) fn path_point_count(view: &PictureView, sp: i32) -> i32 {
    index(sp)
        .and_then(|sp| Some(path(view)?.subpaths.get(sp)?.points.len() as i32))
        .unwrap_or(0)
}

pub(super) fn path_subpath_closed(view: &PictureView, sp: i32) -> bool {
    index(sp)
        .and_then(|sp| Some(path(view)?.subpaths.get(sp)?.closed))
        .unwrap_or(false)
}

pub(super) fn path_point(view: &PictureView, sp: i32, pt: i32) -> Vec<f64> {
    let point = index(sp)
        .zip(index(pt))
        .and_then(|(sp, pt)| path(view)?.subpaths.get(sp)?.points.get(pt).copied());
    point.map_or_else(Vec::new, |p| point_fields(&p).to_vec())
}

pub(super) fn path_overlay_points(view: &PictureView) -> Vec<f64> {
    let Some(path) = super::super::impl_transform::mapped_path(view).or_else(|| path(view)) else {
        return Vec::new();
    };
    let mut fields = Vec::new();
    for subpath in &path.subpaths {
        fields.extend([
            subpath.points.len() as f64,
            f64::from(u8::from(subpath.closed)),
        ]);
        fields.extend(subpath.points.iter().flat_map(point_fields));
    }
    fields
}

pub(super) fn path_target_outline(view: &PictureView) -> Vec<f64> {
    path(view)
        .map(|path| super::super::shape_coords::encode(&path.subpaths))
        .unwrap_or_default()
}

pub(super) fn path_replace_target_outline(mut view: Pin<&mut PictureView>, coords: &[f64]) -> bool {
    if coords.is_empty() {
        let edit = view.as_mut().edit("Path Operation", |rust| {
            if layer_target(rust).is_some() {
                return Edit::None;
            }
            let active = rust.paths.active();
            let Some(path) = rust
                .session
                .doc
                .as_mut()
                .and_then(|doc| active_path_mut(doc, active))
            else {
                return Edit::None;
            };
            if path.subpaths.is_empty() {
                return Edit::None;
            }
            *path = VectorPath::default();
            Edit::Meta
        });
        return !matches!(edit, Edit::None);
    }
    let Some(subpaths) = super::super::shape_coords::decode(coords) else {
        return false;
    };
    // ponytail: path operations on a Type Path wait for #542.
    if layer_target(view.rust()).is_some_and(|target| is_type_target(view.rust(), &target)) {
        return false;
    }
    begin_drawing(view.as_mut());
    let Some(before) = path(&view) else {
        return false;
    };
    let mut after = before.clone();
    after.subpaths = subpaths;
    after.finish_editing();
    if after == before {
        return false;
    }
    if edit(view.as_mut(), |path| *path = after).is_none() {
        return false;
    }
    view.as_mut().edit("Path Operation", |_| Edit::Meta);
    true
}

fn point_fields(p: &PathPoint) -> [f64; 9] {
    let flag = |b: bool| if b { 1.0 } else { 0.0 };
    let (ix, iy) = p.in_handle.unwrap_or(p.anchor);
    let (ox, oy) = p.out_handle.unwrap_or(p.anchor);
    [
        p.anchor.0,
        p.anchor.1,
        flag(p.in_handle.is_some()),
        ix,
        iy,
        flag(p.out_handle.is_some()),
        ox,
        oy,
        flag(p.smooth),
    ]
}

pub(super) fn path_editing_subpath(view: &PictureView) -> i32 {
    path(view)
        .and_then(|p| p.editing_subpath())
        .map_or(-1, |s| s as i32)
}

pub(super) fn path_append_corner(
    mut view: Pin<&mut PictureView>,
    x: f64,
    y: f64,
    constrain: bool,
) -> bool {
    begin_drawing(view.as_mut());
    let placed = edit(view.as_mut(), |p| {
        let (x, y) = match p.last_anchor() {
            Some(from) => snap(from, (x, y), constrain),
            None => (x, y),
        };
        p.append_corner(x, y)
    });
    if let Some((sp, 0)) = placed {
        note_started(view, sp);
    }
    placed.is_some()
}

pub(super) fn path_update_last_handle(
    view: Pin<&mut PictureView>,
    x: f64,
    y: f64,
    independent: bool,
    constrain: bool,
) -> bool {
    edit(view, |p| {
        let Some(anchor) = p.last_anchor() else {
            return false;
        };
        let (x, y) = snap(anchor, (x, y), constrain);
        p.update_last_handle(x, y, independent)
    }) == Some(true)
}

pub(super) fn path_commit_anchor(view: Pin<&mut PictureView>) {
    let only =
        path(&view).is_some_and(|p| p.subpaths.iter().map(|s| s.points.len()).sum::<usize>() == 1);
    commit(
        view,
        if only {
            "New Work Path"
        } else {
            "Add Anchor Point"
        },
    );
}

/// Copy the Work Path into `doc.saved_paths` under `name`, leaving the Work
/// Path in place. Returns the saved index, or `None` with no Work Path.
fn save_work_copy(rust: &mut PictureViewRust, name: &str) -> Option<usize> {
    let doc = rust.session.doc.as_mut()?;
    if doc.work_path.is_empty() {
        return None;
    }
    let mut copy = doc.work_path.clone();
    copy.finish_editing();
    let name = match name.trim() {
        "" => format!("Path {}", doc.saved_paths.len() + 1),
        name => name.to_string(),
    };
    doc.saved_paths.push(NamedPath { name, path: copy });
    Some(doc.saved_paths.len() - 1)
}

pub(super) fn path_close(mut view: Pin<&mut PictureView>) -> bool {
    let mirror = owed_mirror(&view);
    let closed = edit(view.as_mut(), VectorPath::close_active_subpath) == Some(true);
    if closed {
        apply_mirror(view.as_mut(), mirror);
        commit(view, "Close Path");
    }
    closed
}

pub(super) fn path_close_and_save(mut view: Pin<&mut PictureView>, name: &QString) -> bool {
    let mirror = owed_mirror(&view);
    let closed = edit(view.as_mut(), VectorPath::close_active_subpath) == Some(true);
    if !closed {
        return false;
    }
    apply_mirror(view.as_mut(), mirror);
    {
        let mut rust = view.as_mut().rust_mut();
        if rust.paths.active() == ActivePath::Work {
            save_work_copy(&mut rust, &name.to_string());
        }
    }
    commit(view, "Close Path");
    true
}

pub(super) fn path_finish(mut view: Pin<&mut PictureView>) {
    let mirror = owed_mirror(&view);
    edit(view.as_mut(), VectorPath::finish_editing);
    if apply_mirror(view.as_mut(), mirror) {
        commit(view, "Mirror Path");
    }
}

pub(super) fn path_finish_and_save(mut view: Pin<&mut PictureView>, name: &QString) -> i32 {
    let editing = path(&view).is_some_and(|p| p.editing_subpath().is_some());
    if !editing {
        return -1;
    }
    let mirror = owed_mirror(&view);
    apply_mirror(view.as_mut(), mirror);
    let saved = {
        let mut rust = view.as_mut().rust_mut();
        if rust.paths.active() == ActivePath::Work {
            save_work_copy(&mut rust, &name.to_string()).map_or(-1, |i| i as i32)
        } else {
            -1
        }
    };
    edit(view.as_mut(), VectorPath::finish_editing);
    if saved >= 0 {
        commit(view, "Save Path");
    }
    saved
}

pub(super) fn path_gesture_begin(mut view: Pin<&mut PictureView>) {
    view.as_mut().rust_mut().begin_path_gesture();
}

impl PictureViewRust {
    /// Back up the path a gesture is about to edit, so an abort can restore it.
    /// The `None` row backs up the Work Path slot: `begin_drawing` replaces it
    /// when a drawing press finds no active path. A shape layer's outline lives
    /// in the layer, so it is backed up there.
    pub(in crate::cxxqt_object) fn begin_path_gesture(&mut self) {
        if !self.slot_allows(super::super::document_session::SessionKind::Path) {
            return;
        }
        if let Some(target) = layer_target(self) {
            if is_type_target(self, &target) {
                let backup = self
                    .session
                    .doc
                    .as_ref()
                    .and_then(|doc| pictura_render::resolve_path(doc, &target))
                    .map(
                        |layer| super::super::document_session::PathRestore::TypeLayer {
                            target,
                            layer: Box::new(layer.clone()),
                        },
                    );
                match backup {
                    Some(backup) => self.session.live.set_path(backup),
                    None => self.session.live.clear_path(),
                }
                return;
            }
            let backup = self.session.doc.as_ref().and_then(|doc| {
                pictura_render::resolve_path(doc, &target)
                    .cloned()
                    .map(|layer| super::super::document_session::PathRestore::Layer {
                        target,
                        layer: Box::new(layer),
                    })
            });
            match backup {
                Some(backup) => self.session.live.set_path(backup),
                None => self.session.live.clear_path(),
            }
            return;
        }
        let active = self.paths.active();
        let backup = self.session.doc.as_ref().map(|doc| {
            let path = match active_in(doc, active) {
                ActivePath::None | ActivePath::Work | ActivePath::VectorMask => {
                    doc.work_path.clone()
                }
                ActivePath::Saved(i) => doc.saved_paths[i].path.clone(),
            };
            super::super::document_session::PathRestore::WorkOrSaved { active, path }
        });
        match backup {
            Some(backup) => self.session.live.set_path(backup),
            None => self.session.live.clear_path(),
        }
    }
}

pub(super) fn path_gesture_abort(mut view: Pin<&mut PictureView>) -> bool {
    let presentation = view.as_mut().rust_mut().cancel_path_gesture();
    if !presentation.has_display_change() {
        return false;
    }
    view.as_mut().present(presentation);
    true
}

pub(super) fn path_gesture_end(mut view: Pin<&mut PictureView>) {
    flush_path_drag(view.as_mut());
    view.as_mut().rust_mut().session.live.clear_path();
}

pub(super) fn path_resume(mut view: Pin<&mut PictureView>, sp: i32, pt: i32) -> bool {
    let Some((sp, pt)) = index(sp).zip(index(pt)) else {
        return false;
    };
    let resumed = edit(view.as_mut(), |p| p.resume_at(sp, pt)) == Some(true);
    if resumed {
        forget_started(view);
    }
    resumed
}

pub(super) fn path_hit_anchor(view: &PictureView, x: f64, y: f64, radius: f64) -> Vec<i32> {
    path(view)
        .and_then(|p| p.hit_anchor(x, y, radius.max(0.0)))
        .map_or_else(Vec::new, |(s, p)| vec![s as i32, p as i32])
}

pub(super) fn path_hit_handle(view: &PictureView, x: f64, y: f64, radius: f64) -> Vec<i32> {
    path(view)
        .and_then(|p| p.hit_handle(x, y, radius.max(0.0)))
        .map_or_else(Vec::new, |(s, p, side)| {
            vec![s as i32, p as i32, i32::from(side == HandleSide::Out)]
        })
}

pub(super) fn path_hit_segment(view: &PictureView, x: f64, y: f64, radius: f64) -> Vec<f64> {
    path(view)
        .and_then(|p| p.hit_segment(x, y, radius.max(0.0)))
        .map_or_else(Vec::new, |(s, seg, t)| vec![s as f64, seg as f64, t])
}

pub(super) fn path_insert_anchor(
    mut view: Pin<&mut PictureView>,
    sp: i32,
    seg: i32,
    t: f64,
) -> bool {
    let Some((sp, seg)) = index(sp).zip(index(seg)) else {
        return false;
    };
    let inserted = edit(view.as_mut(), |p| p.insert_anchor(sp, seg, t)) == Some(true);
    if inserted {
        commit(view, "Add Anchor Point");
    }
    inserted
}

pub(super) fn path_delete_anchor(mut view: Pin<&mut PictureView>, sp: i32, pt: i32) -> bool {
    let Some((sp, pt)) = index(sp).zip(index(pt)) else {
        return false;
    };
    let deleted = edit(view.as_mut(), |p| p.delete_anchor(sp, pt)) == Some(true);
    if deleted {
        commit(view, "Delete Anchor Point");
    }
    deleted
}

pub(super) fn path_set_corner(mut view: Pin<&mut PictureView>, sp: i32, pt: i32) -> bool {
    let Some((sp, pt)) = index(sp).zip(index(pt)) else {
        return false;
    };
    let converted = edit(view.as_mut(), |p| p.set_corner(sp, pt)) == Some(true);
    if converted {
        commit(view, "Convert Point");
    }
    converted
}

pub(super) fn path_drag_new_handles(
    view: Pin<&mut PictureView>,
    sp: i32,
    pt: i32,
    x: f64,
    y: f64,
) -> bool {
    let Some((sp, pt)) = index(sp).zip(index(pt)) else {
        return false;
    };
    edit(view, |p| p.drag_new_handles(sp, pt, x, y)) == Some(true)
}

pub(super) fn path_move_handle(
    view: Pin<&mut PictureView>,
    sp: i32,
    pt: i32,
    side: i32,
    x: f64,
    y: f64,
    independent: bool,
) -> bool {
    let Some((sp, pt)) = index(sp).zip(index(pt)) else {
        return false;
    };
    let side = if side == 0 {
        HandleSide::In
    } else {
        HandleSide::Out
    };
    drag_target(view, None, |p| {
        p.move_handle(sp, pt, side, x, y, independent)
    }) == Some(true)
}

pub(super) fn path_commit_convert(view: Pin<&mut PictureView>) {
    commit(view, "Convert Point");
}

pub(super) fn path_stage_freeform(
    view: Pin<&mut PictureView>,
    points: &[f64],
    tolerance: f64,
    close: bool,
) -> bool {
    let points: Vec<(f64, f64)> = points
        .as_chunks::<2>()
        .0
        .iter()
        .map(|&[x, y]| (x, y))
        .collect();
    let mut view = view;
    begin_drawing(view.as_mut());
    let added = edit(view.as_mut(), |p| {
        p.add_freeform(&points, tolerance.clamp(0.5, 10.0), close)
    }) == Some(true);
    if added {
        mirror_newest(view);
    }
    added
}

pub(super) fn path_add_freeform(
    mut view: Pin<&mut PictureView>,
    points: &[f64],
    tolerance: f64,
    close: bool,
) -> bool {
    let added = path_stage_freeform(view.as_mut(), points, tolerance, close);
    if added {
        commit(view, "Freeform Pen");
    }
    added
}

pub(super) fn path_add_freeform_and_save(
    mut view: Pin<&mut PictureView>,
    points: &[f64],
    tolerance: f64,
    close: bool,
    name: &QString,
) -> bool {
    let added = path_stage_freeform(view.as_mut(), points, tolerance, close);
    if !added {
        return false;
    }
    {
        let mut rust = view.as_mut().rust_mut();
        if rust.paths.active() == ActivePath::Work {
            save_work_copy(&mut rust, &name.to_string());
        }
    }
    commit(view, "Freeform Pen");
    true
}

pub(super) fn path_add_magnetic(
    mut view: Pin<&mut PictureView>,
    points: &[f64],
    fastenings: &[i32],
    close: bool,
    save: bool,
    name: &QString,
) -> bool {
    let mut points: Vec<(f64, f64)> = points
        .as_chunks::<2>()
        .0
        .iter()
        .map(|&[x, y]| (x, y))
        .collect();
    if close && points.len() > 2 && points.first() == points.last() {
        points.pop();
    }
    if points.len() < 2 {
        return false;
    }
    let mut bounds: Vec<usize> = fastenings
        .iter()
        .filter_map(|&i| usize::try_from(i).ok())
        .filter(|&i| i < points.len())
        .collect();
    bounds.push(0);
    bounds.push(points.len() - 1);
    bounds.sort_unstable();
    bounds.dedup();
    let mut reduced = Vec::new();
    for pair in bounds.windows(2) {
        let part = pictura_core::path::simplify_freehand(&points[pair[0]..=pair[1]], 0.5);
        if !reduced.is_empty() {
            reduced.pop();
        }
        reduced.extend(part);
    }
    begin_drawing(view.as_mut());
    let added = edit(view.as_mut(), |path| {
        path.finish_editing();
        for &(x, y) in &reduced {
            path.append_corner(x, y);
        }
        if close {
            path.close_active_subpath();
        } else {
            path.finish_editing();
        }
        true
    }) == Some(true);
    if added {
        mirror_newest(view.as_mut());
    }
    if added && save {
        {
            let mut rust = view.as_mut().rust_mut();
            if rust.paths.active() == ActivePath::Work {
                save_work_copy(&mut rust, &name.to_string());
            }
        }
        commit(view, "Freeform Pen");
    }
    added
}

pub(super) fn path_hit_subpath(view: &PictureView, x: f64, y: f64, radius: f64) -> i32 {
    path(view)
        .and_then(|p| p.hit_subpath(x, y, radius.max(0.0)))
        .map_or(-1, |s| s as i32)
}

pub(super) fn path_subpath_bounds(view: &PictureView, sp: i32) -> Vec<f64> {
    index(sp)
        .and_then(|sp| path(view)?.subpath_bounds(sp))
        .map_or_else(Vec::new, |(l, t, r, b)| vec![l, t, r, b])
}

pub(super) fn path_move_anchor(
    view: Pin<&mut PictureView>,
    sp: i32,
    pt: i32,
    x: f64,
    y: f64,
) -> bool {
    let Some((sp, pt)) = index(sp).zip(index(pt)) else {
        return false;
    };
    drag_target(view, None, |p| p.move_anchor(sp, pt, x, y)) == Some(true)
}

pub(super) fn path_move_subpath(view: Pin<&mut PictureView>, sp: i32, dx: f64, dy: f64) -> bool {
    let Some(sp) = index(sp) else {
        return false;
    };
    drag_target(view, Some((dx, dy)), |p| p.move_subpath(sp, dx, dy)) == Some(true)
}

pub(super) fn path_duplicate_subpath(view: Pin<&mut PictureView>, sp: i32) -> i32 {
    index(sp)
        .and_then(|sp| edit(view, |p| p.duplicate_subpath(sp))?)
        .map_or(-1, |s| s as i32)
}

pub(super) fn path_commit_drag(view: Pin<&mut PictureView>, label: &str) {
    commit(view, label);
}

pub(super) fn path_remove_subpaths(mut view: Pin<&mut PictureView>, components: &[i32]) -> bool {
    let Some(mut indices) = components
        .iter()
        .map(|&i| index(i))
        .collect::<Option<Vec<_>>>()
    else {
        return false;
    };
    indices.sort_unstable();
    indices.dedup();
    let Some(path) = path(&view) else {
        return false;
    };
    if indices.is_empty() || indices.last().is_some_and(|&i| i >= path.subpaths.len()) {
        return false;
    }
    let removed = edit(view.as_mut(), |path| {
        for &i in indices.iter().rev() {
            path.remove_subpath(i);
        }
    })
    .is_some();
    if removed {
        commit(view, "Delete Path");
    }
    removed
}

pub(super) fn path_remove_subpath(mut view: Pin<&mut PictureView>, sp: i32) -> bool {
    let Some(sp) = index(sp) else {
        return false;
    };
    let removed = edit(view.as_mut(), |p| p.remove_subpath(sp)) == Some(true);
    if removed {
        commit(view, "Delete Path");
    }
    removed
}
