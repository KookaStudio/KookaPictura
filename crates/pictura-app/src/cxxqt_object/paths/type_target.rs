//! A path-type layer's Type Path as the target of Path and Direct Selection
//! (#1684). Edits re-set the type layer through `pictura_render`, which refits
//! Dynamic Text and reflows area type. Like a shape drag, a step defers its
//! composite to the release; the tool's commit records the one state.

use super::super::PictureViewRust;
use super::imp::layer_target;
use super::PictureView;
use core::pin::Pin;
use cxx_qt::CxxQtType;
use pictura_core::path::Subpath;
use pictura_core::TypeSpec;
use pictura_render::TypePathMarker;

/// The path of a path-type layer (on-path or area type).
pub(in crate::cxxqt_object) fn layer_type_path(layer: &pictura_core::Layer) -> Option<&Subpath> {
    Some(&layer.type_tool()?.path.as_ref()?.subpath)
}

/// Whether the layer at `target` is path type.
pub(super) fn is_type_target(rust: &PictureViewRust, target: &str) -> bool {
    rust.session
        .doc
        .as_ref()
        .and_then(|doc| pictura_render::resolve_path(doc, target))
        .and_then(layer_type_path)
        .is_some()
}

/// The targeted path-type layer and its spec.
fn type_target(rust: &PictureViewRust) -> Option<(String, TypeSpec)> {
    let target = layer_target(rust)?;
    let layer = pictura_render::resolve_path(rust.session.doc.as_ref()?, &target)?;
    layer_type_path(layer)?;
    let spec = pictura_render::type_layer_spec(layer)?;
    Some((target, spec))
}

/// Re-set the type layer at `target` as `next`, adding its reach before and
/// after to the drag's deferred damage.
fn set_type_layer(mut view: Pin<&mut PictureView>, target: &str, next: &TypeSpec) -> bool {
    let mut rust = view.as_mut().rust_mut();
    let Some(doc) = rust.session.doc.as_mut() else {
        return false;
    };
    let before = pictura_render::damage::content_influence(doc, target);
    if !pictura_render::replace_type_layer(doc, target, next) {
        return false;
    }
    let after = pictura_render::damage::content_influence(doc, target);
    let damage = pictura_render::damage::union(before, after);
    let damage = match rust.path_drag_damage.take() {
        None => damage,
        Some(pending) => pictura_render::damage::union(pending, damage),
    };
    rust.path_drag_damage = Some(damage);
    true
}

/// Re-set the type layer at `target` on `subpaths`; false when the edit is
/// refused (see `pictura_render::edit_type_path`).
pub(super) fn set_type_path(
    view: Pin<&mut PictureView>,
    target: &str,
    subpaths: &[Subpath],
) -> bool {
    let Some(next) = view
        .rust()
        .session
        .doc
        .as_ref()
        .and_then(|doc| pictura_render::resolve_path(doc, target))
        .and_then(pictura_render::type_layer_spec)
        .and_then(|spec| pictura_render::edit_type_path(&spec, subpaths))
    else {
        return false;
    };
    set_type_layer(view, target, &next)
}

/// Whether the path calls target a path-type layer's Type Path.
pub(in crate::cxxqt_object) fn path_target_is_type(view: &PictureView) -> bool {
    let rust = view.rust();
    layer_target(rust).is_some_and(|target| is_type_target(rust, &target))
}

/// The targeted on-path type's start and end markers as
/// `[x, y, up_x, up_y]` each; empty for any other target.
pub(super) fn type_path_marker_points(view: &PictureView) -> Vec<f64> {
    type_target(view.rust())
        .and_then(|(_, spec)| pictura_render::type_path_markers(&spec))
        .map_or_else(Vec::new, |markers| {
            markers
                .iter()
                .flat_map(|m| [m.point.0, m.point.1, m.up.0, m.up.1])
                .collect()
        })
}

/// Live: drag marker `marker` (0 start, 1 end) of the targeted on-path type to
/// the path point nearest `(x, y)`, flipping the type when the point is more
/// than `flip_distance` past the path on the far side. Returns the marker now
/// under the pointer (a flip swaps the roles), or -1 when there is none.
pub(super) fn type_path_marker_drag(
    mut view: Pin<&mut PictureView>,
    marker: i32,
    x: f64,
    y: f64,
    flip_distance: f64,
) -> i32 {
    let marker = match marker {
        0 => TypePathMarker::Start,
        1 => TypePathMarker::End,
        _ => return -1,
    };
    let Some((target, spec)) = type_target(view.rust()) else {
        return -1;
    };
    let Some((next, now)) =
        pictura_render::move_type_path_marker(&spec, marker, (x, y), flip_distance)
    else {
        return -1;
    };
    if next != spec && !set_type_layer(view.as_mut(), &target, &next) {
        return -1;
    }
    match now {
        TypePathMarker::Start => 0,
        TypePathMarker::End => 1,
    }
}
