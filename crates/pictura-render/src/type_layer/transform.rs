//! Free Transform / Skew of a type layer as type (split from `type_layer.rs`).

use pictura_core::{Document, LockFlags};

use super::{replace_type_layer, rgb8, type_layer_spec};

/// Free Transform / Skew of a type layer as type: fold the document-space
/// affine `a` (`xx, xy, yx, yy, tx, ty`, the `TySh` order) into its matrix and
/// origin and re-set it, so the text stays sharp and editable. `None` when the
/// layer is not type this can re-set (no style, a layer mask, or not 8-bit RGB),
/// leaving the caller to resample its pixels; `Some(false)` for a
/// position-locked layer.
///
/// ponytail: a type layer with a layer mask is resampled as pixels.
pub fn transform_type_layer(doc: &mut Document, path: &str, a: [f64; 6]) -> Option<bool> {
    let layer = crate::resolve_path(doc, path)?;
    if layer.mask.is_some() || !rgb8(doc) {
        return None;
    }
    if layer.lock.contains(LockFlags::POSITION) {
        return Some(false);
    }
    let mut spec = type_layer_spec(layer)?;
    let (ox, oy) = spec.origin;
    spec.origin = (a[0] * ox + a[2] * oy + a[4], a[1] * ox + a[3] * oy + a[5]);
    if let Some(text_path) = spec.path.as_mut() {
        // Path text transforms its path geometry; the tangent layout follows
        // the transformed curve. Uniform scale also scales the type size and
        // the arc-length start, so the text keeps its place on the path.
        let scale = (a[0] * a[3] - a[1] * a[2]).abs().sqrt();
        text_path.subpath.transform(a);
        text_path.start *= scale;
        spec.character.size *= if text_path.dynamic.is_some() {
            1.0
        } else {
            scale
        };
        spec.box_bounds = if text_path.kind == pictura_core::TextPathKind::Area {
            let points = text_path.subpath.flattened(0.25).points;
            let first = *points.first()?;
            let (mut left, mut top, mut right, mut bottom) = (first.0, first.1, first.0, first.1);
            for &(x, y) in &points {
                left = left.min(x);
                top = top.min(y);
                right = right.max(x);
                bottom = bottom.max(y);
            }
            spec.origin = (left, top);
            Some([0.0, 0.0, right - left, bottom - top])
        } else {
            None
        };
    } else if !crate::type_block::transform_box(&mut spec, a) {
        let [xx, xy, yx, yy] = spec.matrix;
        spec.matrix = [
            a[0] * xx + a[2] * xy,
            a[1] * xx + a[3] * xy,
            a[0] * yx + a[2] * yy,
            a[1] * yx + a[3] * yy,
        ];
    }
    Some(replace_type_layer(doc, path, &spec))
}
