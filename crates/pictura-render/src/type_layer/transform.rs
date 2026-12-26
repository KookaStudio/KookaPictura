//! Free Transform / Skew of a type layer as type (split from `type_layer.rs`).

use pictura_core::{Document, Layer, LockFlags};

use super::{replace_type_layer, rgb8, type_layer_spec};

/// How much taller a glyph is on the canvas than its type size under the linear
/// part `matrix` (`xx, xy, yx, yy`): its height across the baseline, so turning
/// the text, stretching it along the baseline, or slanting it does not count.
/// The type size a user reads and sets is the stored size times this. 1 for a
/// matrix with no usable height.
pub fn type_glyph_scale(matrix: [f64; 4]) -> f64 {
    let [xx, xy, yx, yy] = matrix;
    let scale = (xx * yy - xy * yx).abs() / xx.hypot(xy);
    if scale.is_finite() && scale > 1e-6 {
        scale
    } else {
        1.0
    }
}

/// [`type_glyph_scale`] of a layer, read without laying its text out. Path type
/// follows its path, not the matrix, so its scale is 1.
pub fn type_layer_glyph_scale(layer: &Layer) -> f64 {
    match layer.type_tool() {
        Some(tool) if tool.path.is_none() => {
            let [xx, xy, yx, yy, ..] = tool.transform;
            type_glyph_scale([xx, xy, yx, yy])
        }
        _ => 1.0,
    }
}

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
        if let Some(end) = text_path.end.as_mut() {
            *end *= scale;
        }
        spec.character.size *= if text_path.dynamic.is_some() {
            1.0
        } else {
            scale
        };
        spec.box_bounds = if text_path.kind == pictura_core::TextPathKind::Area {
            let (origin, box_bounds) = crate::type_path::area_frame(&text_path.subpath)?;
            spec.origin = origin;
            Some(box_bounds)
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

#[cfg(test)]
mod tests {
    use super::type_glyph_scale;

    #[test]
    fn glyph_scale_is_the_height_across_the_baseline() {
        let near = |matrix, want: f64| {
            let got = type_glyph_scale(matrix);
            assert!((got - want).abs() < 1e-9, "{matrix:?}: {got} for {want}");
        };
        near([1.0, 0.0, 0.0, 1.0], 1.0);
        near([1.465, 0.0, 0.0, 4.085], 4.085);
        near([2.0, 0.0, 0.0, 1.0], 1.0);
        let (s, c) = 0.3f64.sin_cos();
        near([c, s, -s, c], 1.0);
        near([3.0 * c, 3.0 * s, -2.0 * s, 2.0 * c], 2.0);
        near([1.0, 0.0, 0.5, 1.0], 1.0);
        near([-1.0, 0.0, 0.0, 2.0], 2.0);
        near([0.0, 0.0, 0.0, 0.0], 1.0);
        near([1.0, 0.0, 0.0, 0.0], 1.0);
        near([f64::NAN, 0.0, 0.0, 1.0], 1.0);
    }
}
