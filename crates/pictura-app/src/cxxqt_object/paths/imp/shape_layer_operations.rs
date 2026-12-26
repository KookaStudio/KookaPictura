//! Whole-layer area operations from Path Selection's options bar.

use super::*;
use crate::cxxqt_object::impl_layers_select::{remap_links_after_delete, remap_path_after_delete};
use crate::cxxqt_object::layer_codec::container_slice;
use pictura_core::Layer;
use pictura_select::PathAreaOperation;

pub(super) fn area_operation(operation: i32) -> Option<PathAreaOperation> {
    match operation {
        1 => Some(PathAreaOperation::Combine),
        2 => Some(PathAreaOperation::Subtract),
        3 => Some(PathAreaOperation::Intersect),
        4 => Some(PathAreaOperation::Exclude),
        _ => None,
    }
}

fn layer_selection(doc: &Document, rust: &PictureViewRust) -> bool {
    rust.layer_target.selected().len() >= 2
        && rust.layers.edit_target().is_none()
        && active_in(doc, rust.paths.active()) == ActivePath::None
}

fn eligible_layers<'a>(
    doc: &'a Document,
    paths: &'a [String],
) -> Option<Vec<(&'a str, &'a Layer)>> {
    let parent = pictura_render::parent_path(paths.first()?);
    let siblings = container_slice(doc, parent.unwrap_or_default())?;
    let mut ordered = Vec::with_capacity(paths.len());
    for path in paths {
        if pictura_render::parent_path(path) != parent {
            return None;
        }
        let index = crate::cxxqt_object::layer_codec::leaf_index(path)?;
        let layer = siblings.get(index)?;
        let mask = layer.vector_mask.as_ref()?;
        if layer.clipping
            || siblings.get(index + 1).is_some_and(|above| above.clipping)
            || layer.mask.is_some()
            || doc.variables.protects_layer(layer)
            || mask.invert
            || mask.disabled
            || mask.density != 255
            || mask.feather() != 0.0
            || mask
                .subpaths
                .iter()
                .any(|path| !path.closed || path.points.len() < 3)
            || !editable_shape_layer(doc, path, layer)
        {
            return None;
        }
        ordered.push((index, path.as_str(), layer));
    }
    ordered.sort_unstable_by_key(|(index, _, _)| *index);
    Some(
        ordered
            .into_iter()
            .map(|(_, path, layer)| (path, layer))
            .collect(),
    )
}

pub(in crate::cxxqt_object::paths) fn path_selected_shape_layer_operation_state(
    view: &PictureView,
) -> i32 {
    let rust = view.rust();
    let Some(doc) = rust
        .session
        .doc
        .as_ref()
        .filter(|doc| layer_selection(doc, rust))
    else {
        return 0;
    };
    if rust.session.read_only() || eligible_layers(doc, rust.layer_target.selected()).is_none() {
        -1
    } else {
        1
    }
}

pub(in crate::cxxqt_object::paths) fn path_apply_selected_shape_layer_operation(
    mut view: Pin<&mut PictureView>,
    operation: i32,
) -> bool {
    let Some(operation) = area_operation(operation) else {
        return false;
    };
    let edit = view.as_mut().edit("Path Operation", |rust| {
        let Some(doc) = rust
            .session
            .doc
            .as_ref()
            .filter(|doc| layer_selection(doc, rust))
        else {
            return Edit::None;
        };
        let Some(layers) = eligible_layers(doc, rust.layer_target.selected()) else {
            return Edit::None;
        };
        let masks: Option<Vec<_>> = layers
            .iter()
            .map(|(_, layer)| Some(layer.vector_mask.as_ref()?.subpaths.as_slice()))
            .collect();
        let Some(outline) = masks
            .and_then(|masks| pictura_select::apply_shape_layer_area_operation(&masks, operation))
        else {
            return Edit::None;
        };
        let Some(((top_path, top), lower)) = layers.split_last() else {
            return Edit::None;
        };
        let mut result = (*top).clone();
        if outline.is_empty() {
            pictura_render::set_layer_empty_shape_paths(&mut result, doc.width, doc.height);
        } else {
            pictura_render::set_layer_shape_paths(&mut result, &outline, doc.width, doc.height);
        }
        pictura_render::set_layer_live_shape(&mut result, None);

        let removed: Vec<_> = lower.iter().map(|(path, _)| *path).collect();
        let mut next = doc.clone();
        let deleted = pictura_render::delete_paths_report(&mut next, &removed);
        if deleted.len() != removed.len() {
            return Edit::None;
        }
        let Some(result_path) = remap_path_after_delete(top_path, &deleted) else {
            return Edit::None;
        };
        let Some(layer) = pictura_render::resolve_path_mut(&mut next, &result_path) else {
            return Edit::None;
        };
        *layer = result;

        rust.session.doc.set(Some(next));
        remap_links_after_delete(rust, &deleted);
        rust.select_only_layer(&result_path);
        Edit::Structural { damage: None }
    });
    !matches!(edit, Edit::None)
}
