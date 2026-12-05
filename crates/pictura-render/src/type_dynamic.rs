//! CC Dynamic Text on shapes and paths: on-path type sized to fill its path.
//!
//! A Circle, Arch, or Bow shape generates the layer's path in a frame (a centre
//! and a width); On Path keeps the layer's own path. Either way the path is an
//! ordinary [`TextPath`] subpath, so layout, transform, hit-testing, and the
//! `Txt2` fallback are the on-path code's. The size is fitted on the fly so the
//! text's advance fills the available length.
//!
//! ponytail: CC's preset geometry and fit are unpublished; the shapes and the
//! linear fit here are an approximation, and a rotated preset loses its
//! rotation when the shape is switched.

use std::borrow::Cow;

use pictura_core::path::{PathPoint, Subpath};
use pictura_core::{DynamicShape, DynamicText, TextPath, TextPathKind, TypeSpec};

/// The smallest frame width a preset is generated in.
const MIN_WIDTH: f64 = 16.0;
/// Keeps the fitted text inside the on-path overflow test's tolerance.
const FIT_SLACK: f64 = 0.999;
const MIN_SIZE: f64 = 1.0;
const MAX_SIZE: f64 = 1296.0;

/// The preset path for `shape` in a frame centred on `center`, `width` wide.
/// Every preset runs clockwise on screen from its left end; `Path` has none.
pub fn preset_subpath(shape: DynamicShape, center: (f64, f64), width: f64) -> Option<Subpath> {
    use std::f64::consts::PI;
    let width = width.max(MIN_WIDTH);
    let r = width / 2.0;
    let (cx, cy) = center;
    Some(match shape {
        DynamicShape::Circle => arc_subpath((cx, cy), r, PI, 3.0 * PI, 4, true),
        DynamicShape::Arch => arc_subpath((cx, cy + r / 2.0), r, PI, 2.0 * PI, 2, false),
        DynamicShape::Bow => {
            let sagitta = width / 6.0;
            let radius = (r * r + sagitta * sagitta) / (2.0 * sagitta);
            let half = (r / radius).asin();
            let top = 1.5 * PI;
            let centre = (cx, cy - sagitta / 2.0 + radius);
            arc_subpath(centre, radius, top - half, top + half, 1, false)
        }
        DynamicShape::Path => return None,
    })
}

/// A circular arc from angle `a0` to `a1` (screen coordinates, so increasing
/// angles run clockwise) as `segments` cubic pieces.
fn arc_subpath(
    center: (f64, f64),
    radius: f64,
    a0: f64,
    a1: f64,
    segments: usize,
    closed: bool,
) -> Subpath {
    let step = (a1 - a0) / segments as f64;
    let k = 4.0 / 3.0 * (step / 4.0).tan() * radius;
    let at = |a: f64| (center.0 + radius * a.cos(), center.1 + radius * a.sin());
    let tangent = |a: f64| (-a.sin() * k, a.cos() * k);
    let anchors = if closed { segments } else { segments + 1 };
    let points = (0..anchors)
        .map(|i| {
            let a = a0 + step * i as f64;
            let p = at(a);
            let t = tangent(a);
            let first = i == 0 && !closed;
            let last = i == segments && !closed;
            PathPoint {
                anchor: p,
                in_handle: (!first).then_some((p.0 - t.0, p.1 - t.1)),
                out_handle: (!last).then_some((p.0 + t.0, p.1 + t.1)),
                smooth: true,
            }
        })
        .collect();
    Subpath {
        operation: Default::default(),
        points,
        closed,
    }
}

/// `spec` with its size fitted to its path when it is dynamic on-path type,
/// or set to its smallest line size when it is Block; borrowed unchanged
/// otherwise.
pub(crate) fn fit_dynamic(spec: &TypeSpec) -> Cow<'_, TypeSpec> {
    if let Some(smallest) = crate::type_block::layout(spec).and_then(|l| l.smallest()) {
        if (smallest - spec.character.size).abs() <= smallest * 1e-9 {
            return Cow::Borrowed(spec);
        }
        let mut fitted = spec.clone();
        fitted.character.size = smallest;
        return Cow::Owned(fitted);
    }
    let Some(path) = spec.path.as_ref() else {
        return Cow::Borrowed(spec);
    };
    if path.kind != TextPathKind::OnPath || path.dynamic.is_none() {
        return Cow::Borrowed(spec);
    }
    let flattened = crate::type_path::travel(path).flattened(0.25);
    let (start, limit) = crate::type_path::run(path, &flattened);
    let available = limit - start;
    let Some(advance) = crate::type_path::natural_advance(spec) else {
        return Cow::Borrowed(spec);
    };
    if advance <= 0.0 || available <= 0.0 {
        return Cow::Borrowed(spec);
    }
    let size = (spec.character.size * FIT_SLACK * available / advance).clamp(MIN_SIZE, MAX_SIZE);
    // Shaping runs in f32, so refitting a fitted size drifts in the seventh
    // digit; keep the stored size so a refit is idempotent.
    if (size - spec.character.size).abs() <= spec.character.size * 1e-6 {
        return Cow::Borrowed(spec);
    }
    let mut fitted = spec.clone();
    fitted.character.size = size;
    Cow::Owned(fitted)
}

/// The type layer's path with its Dynamic Text settings (kept in the text
/// descriptor) restored; settings on area type are dropped. The file's flip is
/// the whole reversal, so Reverse Direction is taken back out of it.
pub(crate) fn tool_path(tool: &pictura_core::TypeTool) -> Option<TextPath> {
    let mut path = tool.path.clone()?;
    if path.kind == TextPathKind::OnPath {
        path.dynamic = pictura_codec::decode_dynamic_text(&tool.text_desc);
        path.flip ^= path.dynamic.is_some_and(|d| d.reverse);
    }
    Some(path)
}

/// `spec` re-set with `dynamic` (None turns it off), sized to fit. `None` when
/// refused: On Path without on-path type, or a preset with nothing to measure.
///
/// Turning it off keeps the path (or Block's box) and the last fitted size,
/// and any shape turns Block off. A preset different
/// from the current shape is generated in the current path's box for on-path
/// type, else in the layer's rect; it resets the start, box, and matrix.
pub fn apply_dynamic(spec: &TypeSpec, dynamic: Option<DynamicText>) -> Option<TypeSpec> {
    let mut out = fit_dynamic(spec).into_owned();
    out.block = None;
    let current = out
        .path
        .as_ref()
        .filter(|path| path.kind == TextPathKind::OnPath)
        .and_then(|path| path.dynamic);
    // The flip and Reverse Direction are one reversal: each hand-over keeps
    // the text where it was, so the Reverse Direction box tells the truth.
    let Some(mut dynamic) = dynamic else {
        if let Some(path) = out.path.as_mut() {
            path.flip = path.reversed();
            path.dynamic = None;
        }
        return Some(out);
    };
    // A new preset path starts unflipped; On Path keeps the layer's path.
    let keeps_path = current.is_none() && dynamic.shape == DynamicShape::Path;
    if let Some(path) = out.path.as_mut().filter(|_| keeps_path) {
        dynamic.reverse ^= std::mem::take(&mut path.flip);
    }
    let on_path = out
        .path
        .as_ref()
        .is_some_and(|path| path.kind == TextPathKind::OnPath);
    if dynamic.shape == DynamicShape::Path {
        if !on_path {
            return None;
        }
    } else if current.map(|c| c.shape) != Some(dynamic.shape) {
        // A path type layer keeps its path's box: its layer rect includes the
        // fitted glyphs' ink, which would grow the frame on every switch.
        let (center, width) = match out.path.as_ref().filter(|_| on_path) {
            Some(path) => path_frame(&path.subpath)?,
            None => {
                let rect = crate::type_placement(spec)?.rect;
                let (w, h) = (f64::from(rect.width()), f64::from(rect.height()));
                (
                    (
                        f64::from(rect.left) + w / 2.0,
                        f64::from(rect.top) + h / 2.0,
                    ),
                    w,
                )
            }
        };
        let subpath = preset_subpath(dynamic.shape, center, width)?;
        out.path = Some(TextPath {
            kind: TextPathKind::OnPath,
            subpath,
            start: 0.0,
            end: None,
            flip: false,
            dynamic: None,
        });
        out.box_bounds = None;
        out.matrix = TypeSpec::IDENTITY;
        out.origin = center;
    }
    out.path.as_mut()?.dynamic = Some(dynamic);
    Some(fit_dynamic(&out).into_owned())
}

/// A path's bounding-box centre and width.
fn path_frame(subpath: &Subpath) -> Option<((f64, f64), f64)> {
    let points = subpath.flatten(0.25);
    let first = *points.first()?;
    let (mut left, mut top, mut right, mut bottom) = (first.0, first.1, first.0, first.1);
    for (x, y) in points {
        left = left.min(x);
        top = top.min(y);
        right = right.max(x);
        bottom = bottom.max(y);
    }
    Some((((left + right) / 2.0, (top + bottom) / 2.0), right - left))
}

#[cfg(test)]
#[path = "type_dynamic/tests.rs"]
mod tests;
