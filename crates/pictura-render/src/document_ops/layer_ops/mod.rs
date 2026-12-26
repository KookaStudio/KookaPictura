//! Layer creation and grouping at document scope (M37).
//!
//! Pure functions over `&mut Document`, following the bottom-first convention of
//! `Document::layers` (index 0 is the bottom of the stack).

mod align;
mod auto_align;
mod auto_blend;
mod clipboard;
mod clipping;
mod content_aware;
#[cfg(test)]
mod content_aware_tests;
mod create;
mod crossed_quad;
pub(super) mod kernel;
mod layer_comps;
#[cfg(test)]
mod layer_comps_tests;
mod layer_masks;
mod layer_style;
mod mask_domain;
mod mask_edit;
mod merge;
#[cfg(test)]
mod merge_tests;
mod move_content;
mod neutral;
mod paths;
mod perspective_crop;
mod properties;
mod rasterize;
mod selection_transform;
#[cfg(test)]
mod selection_transform_tests;
mod shape_layer;
mod shape_style;
mod smart_object;
mod smart_object_place;
mod smart_object_stack;
#[cfg(test)]
mod tests;
#[cfg(test)]
mod tests_background;
#[cfg(test)]
mod tests_clipboard;
#[cfg(test)]
mod tests_duplicate_to;
#[cfg(test)]
mod tests_perspective_crop;
#[cfg(test)]
mod tests_stack;
#[cfg(test)]
mod tests_tiled_selection;
#[cfg(test)]
mod tests_transfer;
#[cfg(test)]
mod tests_transfer_convert;
#[cfg(test)]
mod tests_via;
mod transfer;
mod transfer_convert;
mod transfer_place;
mod transform;
#[cfg(test)]
mod transform_alpha_tests;
mod transform_native;
#[cfg(test)]
mod transform_oracle;
#[cfg(test)]
mod transform_tests;
mod transform_tiled;
#[cfg(test)]
mod transform_tiled_tests;
mod type_shape;
mod vector_masks;
mod via;
mod warp;
#[cfg(test)]
mod warp_oracle;
mod warp_raster;
#[cfg(test)]
mod warp_tests;
#[cfg(test)]
mod warp_tiled_tests;

pub use align::{
    align_layers, can_align, can_distribute, distribute_layers, layer_content_bounds,
    layer_has_content, AlignEdge,
};
pub use auto_align::photomerge;
pub use auto_align::{
    apply_auto_align, can_auto_align, plan_auto_align, AutoAlignCancelled, AutoAlignOptions,
    AutoAlignPlan, AutoAlignProjection, AutoAlignProjectionKind, LayerWarp,
    AUTO_ALIGN_PROGRESS_MAX,
};
pub use auto_blend::{
    apply_auto_blend, can_auto_blend, plan_auto_blend, AutoBlendOptions, AutoBlendPlan,
    BlendObjective, BlendedLayer, Cancelled as AutoBlendCancelled, AUTO_BLEND_PROGRESS_MAX,
};
pub use clipboard::{
    clear_layer, copy_layer, copy_merged, copy_merged_region, coverage_bounds, paste_clip,
    plane_has_coverage, Clip, PasteMode,
};
pub use clipping::{
    can_create_clipping_mask, can_release_clipping_mask, clipping_release_paths,
    create_clipping_mask, release_clipping_mask,
};
pub use content_aware::{content_aware_scale, ContentAwareOptions};
pub use create::{
    add_gradient_fill, add_group, add_group_full, add_group_in, add_layer, add_layer_full,
    add_layer_in, add_raster_layer_from_rgba, add_solid_fill, background_from_layer,
    can_background_from_layer, duplicate_layer, group_layer, insert_layer, insert_layer_above,
    layer_from_background, neutral_color, next_layer_name, ungroup_layer, NewLayerSpec,
};
pub(crate) use create::{empty_group, insert_node, raster_layer_from_rgba};
pub use kernel::Interpolation;
pub use layer_comps::{
    apply_layer_comp, capture_last_document_state, capture_layer_comp,
    clear_all_layer_comp_warnings, clear_layer_comp_warning, layer_comp_anchor, layer_comp_changes,
    layer_comp_missing_ids, layer_comp_warning, prune_layer_comp_warnings,
    restore_last_document_state, update_layer_comp, ApplyOutcome,
};
pub use layer_masks::{
    add_layer_mask, add_layer_mask_converting_background, apply_layer_mask, delete_layer_mask,
    has_layer_mask, invert_layer_mask, layer_mask_disabled, layer_mask_linked,
    layer_mask_refinement, replace_layer_mask, set_layer_mask_density, set_layer_mask_enabled,
    set_layer_mask_feather, set_layer_mask_linked, LayerMaskKind, MASK_FLAG_UNLINKED,
};
pub(super) use layer_style::scale_layer_style;
pub use layer_style::{
    any_effects_visible, apply_style_blend_options, builtin_pattern, builtin_pattern_by_id,
    builtin_pattern_id, can_create_style_layers, can_move_layer_effects, clear_layer_style,
    copy_layer_style, create_style_layers, create_style_layers_with_base,
    edit_layer_style_instances, edit_layer_style_list, has_custom_blending_options,
    has_layer_style, layer_style_contour, layer_style_effect_names, layer_style_field_default,
    layer_style_field_names, layer_style_gradient, layer_style_instance_count,
    layer_style_pattern_names, layer_style_value, move_layer_effects, paste_layer_style,
    scale_layer_effects, set_all_effects_visible, set_document_global_light,
    set_document_layer_style_value, set_layer_style_contour, set_layer_style_gradient,
    set_layer_style_pattern, set_layer_style_value, LayerStyle,
};
pub(crate) use mask_domain::normalize_layer_mask;
pub use mask_domain::translate_layer_mask;
pub use mask_edit::{
    mask_coverage_layer, mask_document, mask_document_coverage, move_mask_selection_content,
    write_mask_back, MaskDocument,
};
pub use merge::{
    can_merge_scope, can_merge_target, flatten, is_visible_in_panel, merge_scope, stamp_scope,
    MergeError, MergeOutcome, MergeScope, StampScope,
};
pub use move_content::{
    can_lift_selection, content_rect, lift_selection, merge_lifted, move_selection_content,
    selected_content_bounds, selection_reaches_layer, trim_to_content, untrim_to,
};
pub use neutral::{
    duplicate_is_content_neutral, insertion_is_content_neutral, move_is_content_neutral,
};
pub use paths::{
    flatten_rows, is_background, parent_path, parse_path, resolve_path, resolve_path_mut,
};
pub use perspective_crop::{
    perspective_crop, perspective_crop_refusal, perspective_crop_size, perspective_crop_sized,
};
pub use properties::{
    apply_visibility, arrange_path, arrange_path_index, can_arrange_path, can_delete_paths,
    can_duplicate_path_to, can_move_path, can_move_path_to, delete_hidden_layers, delete_paths,
    delete_paths_report, duplicate_path_to, duplicate_paths, group_paths, hidden_layer_paths,
    lock_group_layers, move_path, move_path_to, move_path_to_result, rename_path, reverse_paths,
    reverse_paths_result, select_similar, set_blend_paths, set_color_paths, set_fill_paths,
    set_lock_paths, set_opacity_paths, set_visible_paths, ungroup_paths, Arrange,
};
pub use rasterize::{
    can_rasterize_layer_style, is_fill_content_layer, rasterize_all_layers, rasterize_fill_content,
    rasterize_layer_style, rasterize_shape,
};
pub use selection_transform::{
    selection_transform_point, transform_selection, warp_dest_rect, warp_selection,
};
pub(crate) use shape_layer::map_shape_layer;
pub use shape_layer::{
    add_shape_layer, has_forced_locks, is_shape_layer, layer_live_shape, layer_shape_paths,
    set_layer_empty_shape_paths, set_layer_live_shape, set_layer_shape_paths,
    set_layer_shape_paths_with_rule, shape_coverage, shape_fill_color, shape_layer_rect,
};
pub use shape_style::{
    copy_shape_attributes, paste_shape_attributes, resize_shape, set_shape_fill,
    set_shape_fill_content, set_shape_stroke, shape_bounds, shape_fill, shape_fill_content,
    shape_stroke, ShapeAttributes, ShapeFill, ShapeStroke, ShapeStrokeFill,
};
pub use smart_object::{
    apply_embedded_editor_source, can_convert_smart_object_to_layers, can_convert_to_smart_object,
    can_edit_smart_object_contents, can_materialize_smart_source, can_new_smart_object_via_copy,
    can_rasterize_smart_object, can_replace_smart_object_contents,
    can_reset_smart_object_transform, can_transform_smart_object_rect, convert_for_smart_filters,
    convert_smart_object_to_layers, convert_to_smart_object, fit_smart_object_to_canvas,
    new_smart_object_via_copy, open_as_smart_object, place_smart_object, rasterize_smart_object,
    replace_smart_object_contents, reset_smart_object_transform, smart_object_source_bytes,
    stack_into_smart_object, transform_smart_object_rect,
};
pub use smart_object_place::{place_embedded_raster, raster_smart_object_payload};
pub use smart_object_stack::{
    can_set_smart_object_stack_mode, set_smart_object_stack_mode, smart_object_stack_mode,
};
pub use transfer::copy_path_to_document;
pub use transfer_convert::{
    conform_for_transfer, selection_transfer_source, transfer_refusal, TransferSource,
};
pub use transfer_place::{place_copies, DropPlacement};
pub use transform::{
    transform_layer, transform_layer_quad, transform_layer_quad_with, transform_layer_with,
    LayerTransform,
};
pub use type_shape::convert_type_to_shape;
pub use vector_masks::{
    add_vector_mask, delete_vector_mask, has_vector_mask, rasterize_vector_mask,
    set_vector_mask_density, set_vector_mask_enabled, set_vector_mask_feather,
    set_vector_mask_linked, sync_vector_mask_block, vector_mask_disabled, vector_mask_linked,
    vector_mask_paths, vector_mask_refinement, VectorMaskKind, VECTOR_MASK_FLAG_DISABLED,
    VECTOR_MASK_FLAG_INVERT, VECTOR_MASK_FLAG_NOT_LINKED,
};
pub use via::{layer_via_copy, layer_via_cut};
pub use warp::transform_layer_warp;
