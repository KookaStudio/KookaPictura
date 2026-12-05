use super::{is_visible_in_panel, resolve_path, splice_result, MergeError, MergeOutcome};
use crate::{
    editable_vector_mask_paths, is_shape_layer, set_layer_live_shape, set_layer_shape_paths,
};
use pictura_core::{
    layer_move_locked, layer_pixel_locked,
    path::{promote_shared_operations, PathOperation, Subpath},
    Document, Layer,
};

type Selected = [(Vec<usize>, String)];

pub(super) fn all_shapes(doc: &Document, selected: &Selected) -> bool {
    selected
        .iter()
        .all(|(_, path)| resolve_path(doc, path).is_some_and(is_shape_layer))
}

/// Build a vector replacement while keeping each source's painted area independent.
pub(super) fn shape_merge_plan<'a>(
    doc: &'a Document,
    selected: &Selected,
) -> Option<(&'a Layer, Vec<Subpath>)> {
    // selected_paths places same-parent siblings front to back.
    let (top, top_path) = selected.first()?;
    let (_, parent) = top.split_last()?;
    let mut siblings = doc.layers.as_slice();
    for &index in parent {
        siblings = siblings.get(index)?.children();
    }

    let mut contours = Vec::new();
    let mut common_rule = None;
    for (number, (segments, path)) in selected.iter().rev().enumerate() {
        let (&index, source_parent) = segments.split_last()?;
        if parent != source_parent || !is_visible_in_panel(doc, path) {
            return None;
        }
        let source = siblings.get(index)?;
        let mask = source.vector_mask.as_ref()?;
        if !is_shape_layer(source)
            || source.mask.is_some()
            || !mask.has_fill()
            || mask.invert
            || mask.density != 255
            || mask.feather() != 0.0
            || source.clipping
            || siblings.get(index + 1).is_some_and(|layer| layer.clipping)
            || layer_move_locked(source)
            || layer_pixel_locked(source)
            || doc.variables.protects_layer(source)
        {
            return None;
        }
        let (mut paths, rule) = editable_vector_mask_paths(source, doc.width, doc.height)?;
        if common_rule.is_some_and(|common| common != rule) {
            return None;
        }
        common_rule = Some(rule);
        promote_shared_operations(&mut paths);
        // An upper operation would otherwise see the already merged lower area.
        if number != 0
            && paths.iter().any(|path| {
                !matches!(
                    path.operation,
                    PathOperation::Combine | PathOperation::Continue
                )
            })
        {
            return None;
        }
        contours.append(&mut paths);
    }

    Some((resolve_path(doc, top_path)?, contours))
}

pub(super) fn merge_shapes(
    doc: &mut Document,
    selected: &Selected,
) -> Result<MergeOutcome, MergeError> {
    let (top, contours) = shape_merge_plan(doc, selected).ok_or(MergeError::InvalidTarget)?;
    let mut result = top.clone();
    set_layer_shape_paths(&mut result, &contours, doc.width, doc.height);
    set_layer_live_shape(&mut result, None);
    let remove: Vec<_> = selected
        .iter()
        .map(|(segments, _)| segments.clone())
        .collect();
    let path = splice_result(doc, &remove, &remove[0], result).ok_or(MergeError::InvalidTarget)?;
    Ok(MergeOutcome {
        path,
        replaced: remove.len(),
    })
}
