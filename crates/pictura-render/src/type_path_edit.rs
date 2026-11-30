//! Editing a committed type layer's path: Path and Direct Selection's anchor,
//! handle, and whole-path edits, and the on-path start and end markers.
//!
//! Each function returns the re-set spec, fitted for Dynamic Text, or `None`
//! when the edit is refused; the caller re-sets the layer with
//! `replace_type_layer`.

use pictura_core::path::Subpath;
use pictura_core::{DynamicShape, TextPath, TextPathKind, TypeSpec};

use crate::type_path::{run, travel};

const FLATTEN: f64 = 0.25;

/// One of on-path type's two markers.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum TypePathMarker {
    Start,
    End,
}

impl TypePathMarker {
    fn other(self) -> Self {
        match self {
            Self::Start => Self::End,
            Self::End => Self::Start,
        }
    }
}

/// A marker's point on the path and the unit vector from it towards the
/// type's ascent side (the way a marker tick is drawn).
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct MarkerPlace {
    pub point: (f64, f64),
    pub up: (f64, f64),
}

/// The on-path layer's path, or `None` for other type.
fn on_path(spec: &TypeSpec) -> Option<&TextPath> {
    spec.path
        .as_ref()
        .filter(|p| p.kind == TextPathKind::OnPath)
}

/// `spec` with its path replaced by `subpaths`. Refused unless it is one
/// subpath with at least two anchors, closed for area type. The markers stay
/// within the new length, and a Circle, Arch, or Bow becomes On Path: its
/// geometry is no longer the preset's.
pub fn edit_type_path(spec: &TypeSpec, subpaths: &[Subpath]) -> Option<TypeSpec> {
    let [subpath] = subpaths else {
        return None;
    };
    let path = spec.path.as_ref()?;
    if subpath.points.len() < 2 || (path.kind == TextPathKind::Area && !subpath.closed) {
        return None;
    }
    let mut out = spec.clone();
    let path = out.path.as_mut()?;
    path.subpath = subpath.clone();
    if path.kind == TextPathKind::Area {
        if spec.matrix == TypeSpec::IDENTITY {
            let (origin, box_bounds) = crate::type_path::area_frame(&path.subpath)?;
            out.origin = origin;
            out.box_bounds = Some(box_bounds);
        }
        return Some(out);
    }
    let total = travel(path).flattened(FLATTEN).total;
    if !subpath.closed {
        path.start = path.start.clamp(0.0, total);
        path.end = path
            .end
            .filter(|end| *end < total)
            .map(|end| end.max(path.start));
    }
    if let Some(dynamic) = path.dynamic.as_mut() {
        dynamic.shape = DynamicShape::Path;
    }
    Some(crate::type_dynamic::fit_dynamic(&out).into_owned())
}

/// Where the start and end markers sit on on-path type.
pub fn type_path_markers(spec: &TypeSpec) -> Option<[MarkerPlace; 2]> {
    let path = on_path(spec)?;
    let flattened = travel(path).flattened(FLATTEN);
    let (start, limit) = run(path, &flattened);
    let place = |arc: f64| {
        let (point, tangent) = flattened.point_at(arc)?;
        Some(MarkerPlace {
            point,
            up: (tangent.1, -tangent.0),
        })
    };
    Some([place(start)?, place(limit)?])
}

/// `spec` flipped across its path: the type reads the other way on the other
/// side, and the markers keep their points while swapping roles. Dynamic Text
/// toggles its Reverse Direction instead of the flip.
pub fn flip_type_path(spec: &TypeSpec) -> Option<TypeSpec> {
    let mut out = spec.clone();
    let path = out
        .path
        .as_mut()
        .filter(|p| p.kind == TextPathKind::OnPath)?;
    let flattened = travel(path).flattened(FLATTEN);
    let total = flattened.total;
    if total <= 0.0 {
        return None;
    }
    let (start, limit) = run(path, &flattened);
    if flattened.closed {
        path.start = (total - limit).rem_euclid(total);
        path.end = path.end.map(|_| (total - start).rem_euclid(total));
    } else {
        path.start = total - limit;
        path.end = (start > 0.0).then_some(total - start);
    }
    match path.dynamic.as_mut() {
        Some(dynamic) => dynamic.reverse = !dynamic.reverse,
        None => path.flip = !path.flip,
    }
    Some(crate::type_dynamic::fit_dynamic(&out).into_owned())
}

/// `spec` with `marker` moved to the path point nearest `point`. A point more
/// than `flip_distance` away on the side opposite the type flips it first;
/// the marker being dragged then has the other role, which is returned with
/// the spec. The start stays at or before the end on an open path.
pub fn move_type_path_marker(
    spec: &TypeSpec,
    marker: TypePathMarker,
    point: (f64, f64),
    flip_distance: f64,
) -> Option<(TypeSpec, TypePathMarker)> {
    let path = on_path(spec)?;
    let flattened = travel(path).flattened(FLATTEN);
    let (arc, _) = flattened.nearest(point.0, point.1)?;
    let (on, tangent) = flattened.point_at(arc)?;
    let up = (tangent.1, -tangent.0);
    let side = (point.0 - on.0) * up.0 + (point.1 - on.1) * up.1;
    let (mut out, marker) = if side < -flip_distance {
        (flip_type_path(spec)?, marker.other())
    } else {
        (spec.clone(), marker)
    };
    let path = out.path.as_mut()?;
    let flattened = travel(path).flattened(FLATTEN);
    let (arc, _) = flattened.nearest(point.0, point.1)?;
    let total = flattened.total;
    let (start, limit) = run(path, &flattened);
    match (marker, flattened.closed) {
        (TypePathMarker::Start, true) => path.start = arc,
        (TypePathMarker::Start, false) => path.start = arc.min(limit),
        (TypePathMarker::End, true) => {
            path.end = ((arc - start).rem_euclid(total) > 1e-6).then_some(arc);
        }
        (TypePathMarker::End, false) => {
            let end = arc.max(start);
            path.end = (end < total - 1e-6).then_some(end);
        }
    }
    Some((crate::type_dynamic::fit_dynamic(&out).into_owned(), marker))
}

#[cfg(test)]
#[path = "type_path_edit/tests.rs"]
mod tests;
