use super::*;
use pictura_core::{path::Subpath, Layer, VectorFillRule, VectorMask};

const LABEL: &str = "Merge Shape Components";
const MASK_ROUND_TRIP_TOLERANCE: f64 = 1.0 / 256.0 - 1e-7;

pub(in crate::cxxqt_object::paths) fn path_merge_shape_components(
    mut view: Pin<&mut PictureView>,
) -> bool {
    !matches!(view.as_mut().edit(LABEL, apply_component_merge), Edit::None)
}

fn apply_component_merge(rust: &mut PictureViewRust) -> Edit {
    let layer_target = layer_target(rust);
    if layer_target
        .as_deref()
        .is_some_and(|target| is_type_target(rust, target))
    {
        return Edit::None;
    }
    let Some(doc) = rust.session.doc.as_mut() else {
        return Edit::None;
    };
    if let Some(target) = layer_target {
        let (width, height) = (doc.width, doc.height);
        let Some(candidate) = pictura_render::resolve_path(doc, &target)
            .and_then(|layer| merged_layer(layer, width, height))
        else {
            return Edit::None;
        };
        return replace_path_layer(rust, &target, candidate);
    }

    let Some(path) = active_path_mut(doc, rust.paths.active()) else {
        return Edit::None;
    };
    let Some(merged) =
        pictura_select::merge_shape_components(&path.subpaths, VectorFillRule::NonZero, None)
    else {
        return Edit::None;
    };
    path.subpaths = merged;
    path.finish_editing();
    Edit::Meta
}

pub(in crate::cxxqt_object::paths) fn path_apply_component_operation(
    mut view: Pin<&mut PictureView>,
    selected: &[i32],
    operation: i32,
) -> bool {
    let Some(operation) = super::shape_layer_operations::area_operation(operation) else {
        return false;
    };
    if !path_selection_target_editable(&view) {
        return false;
    }
    let selected: Vec<_> = selected
        .iter()
        .filter_map(|&component| usize::try_from(component).ok())
        .collect();
    let target = layer_target(view.rust());
    if target
        .as_deref()
        .is_some_and(|target| is_type_target(view.rust(), target))
    {
        return false;
    }

    let edit = view.as_mut().edit("Path Operation", |rust| {
        let Some(doc) = rust.session.doc.as_mut() else {
            return Edit::None;
        };
        if let Some(target) = target {
            let candidate = pictura_render::resolve_path(doc, &target).and_then(|layer| {
                let mask = layer.vector_mask.as_ref()?;
                let rule = mask.subpaths.first()?.fill_rule;
                let original = pictura_render::vector_mask_paths(layer, doc.width, doc.height)?;
                let result = pictura_select::apply_path_area_operation(
                    &original,
                    &selected,
                    operation,
                    rule,
                    Some(&mask.subpaths),
                )?;
                let has_fill = result.iter().any(|path| path.closed);
                if !has_fill
                    && (!result.is_empty() || mask.invert || mask.disabled || mask.density != 255)
                {
                    // The explicit empty form cannot encode open contours.
                    return None;
                }
                let mut candidate = layer.clone();
                if has_fill {
                    pictura_render::set_layer_shape_paths(
                        &mut candidate,
                        &result,
                        doc.width,
                        doc.height,
                    );
                } else {
                    pictura_render::set_layer_empty_shape_paths(
                        &mut candidate,
                        doc.width,
                        doc.height,
                    );
                }
                pictura_render::set_layer_live_shape(&mut candidate, None);
                Some(candidate)
            });
            return match candidate {
                Some(candidate) => replace_path_layer(rust, &target, candidate),
                None => Edit::None,
            };
        }

        let Some(path) = active_path_mut(doc, rust.paths.active()) else {
            return Edit::None;
        };
        let Some(result) = pictura_select::apply_path_area_operation(
            &path.subpaths,
            &selected,
            operation,
            VectorFillRule::NonZero,
            None,
        ) else {
            return Edit::None;
        };
        path.subpaths = result;
        path.finish_editing();
        Edit::Meta
    });
    !matches!(edit, Edit::None)
}

fn replace_path_layer(rust: &mut PictureViewRust, target: &str, candidate: Layer) -> Edit {
    let Some(doc) = rust.session.doc.as_mut() else {
        return Edit::None;
    };
    let before = pictura_render::damage::content_influence(doc, target);
    let Some(layer) = pictura_render::resolve_path_mut(doc, target) else {
        return Edit::None;
    };
    *layer = candidate;
    rust.paths.set_editing(None);
    let after = pictura_render::damage::content_influence(doc, target);
    match pictura_render::damage::union(before, after) {
        Some(rect) => Edit::regions(vec![rect], true),
        None => Edit::Full,
    }
}

fn merged_layer(layer: &Layer, width: u32, height: u32) -> Option<Layer> {
    if pictura_core::layer_pixel_locked(layer) {
        return None;
    }
    if !mask_rewrite_safe(layer, width, height) {
        return None;
    }
    let mask = layer.vector_mask.as_ref()?;
    let rule = mask.subpaths.first()?.fill_rule;
    let original = pictura_render::vector_mask_paths(layer, width, height)?;
    let result = pictura_select::merge_shape_components(&original, rule, Some(&mask.subpaths))?;
    let mut candidate = layer.clone();
    pictura_render::set_layer_shape_paths(&mut candidate, &result, width, height);
    let encoded = candidate.vector_mask.as_ref()?;
    if !mask_round_trip_matches(&result, &original, mask, encoded)
        || !pictura_select::mask_fills_match(&mask.subpaths, &encoded.subpaths, rule)
    {
        return None;
    }
    pictura_render::set_layer_live_shape(&mut candidate, None);
    Some(candidate)
}

/// The generic editor rewrites path records; refuse masks it cannot reproduce.
pub(super) fn mask_rewrite_safe(layer: &Layer, width: u32, height: u32) -> bool {
    let Some(mask) = layer.vector_mask.as_ref() else {
        return false;
    };
    let Some(block) = layer
        .extra_block(b"vmsk")
        .or_else(|| layer.extra_block(b"vsms"))
    else {
        return false;
    };
    let Some(first) = mask.subpaths.first() else {
        return mask.explicit_empty
            && block.data.get(8..) == pictura_codec::encode_empty_vector_mask().get(8..);
    };
    let rule = first.fill_rule;
    if mask
        .subpaths
        .iter()
        .any(|path| path.operation != 1 || path.fill_rule != rule)
    {
        return false;
    }
    let Some(original) = pictura_render::vector_mask_paths(layer, width, height) else {
        return false;
    };
    let canonical = pictura_codec::encode_vector_mask_with_rule(&original, width, height, rule);
    block.data.get(8..) == canonical.get(8..)
}

fn mask_round_trip_matches(
    result: &[Subpath],
    original: &[Subpath],
    mask: &VectorMask,
    encoded: &VectorMask,
) -> bool {
    // An empty or all-open mask reveals the layer, even if the input contours
    // covered nothing because their winding counts cancelled.
    let has_closed = encoded
        .subpaths
        .iter()
        .any(|s| s.closed && s.points.len() >= 3);
    has_closed
        && result.len() == encoded.subpaths.len()
        && result.iter().zip(&encoded.subpaths).all(|(path, stored)| {
            if let Some(index) = original.iter().position(|p| p == path) {
                return stored == &mask.subpaths[index];
            }
            stored.closed
                && stored.points.len() == path.points.len() + 1
                && stored.points.windows(2).all(|edge| edge[0] != edge[1])
                && path
                    .points
                    .iter()
                    .zip(&stored.points)
                    .all(|(point, &[x, y])| {
                        let dx = point.anchor.0 - f64::from(x) / 256.0;
                        let dy = point.anchor.1 - f64::from(y) / 256.0;
                        dx.hypot(dy) <= MASK_ROUND_TRIP_TOLERANCE
                    })
        })
}

#[cfg(test)]
mod tests;
