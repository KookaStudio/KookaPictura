//! CPU compositing for Kooka Pictura.
//!
//! M2 scope: composite the document layer stack (opacity, raster masks, groups,
//! 27 blend modes) into an image. Spec: `docs/05-layers/blend-modes.md` and the
//! W3C Compositing and Blending Level 1 model. GPU acceleration is M2.5.
//!
//! Contract owned by task M2-A:
//!
//! ```ignore
//! /// 4-channel (R,G,B,A) planar, straight alpha, 8-bit, at document size.
//! pub fn composite_rgba(doc: &pictura_core::Document) -> pictura_core::PixelBuffer;
//! ```
//!
//! # Groups and pass-through
//!
//! A group whose blend mode is [`BlendMode::PassThrough`] is composited as a
//! true pass-through when **opacity is 255 and it has no mask**: its children
//! are composited directly onto the running canvas, so child blend modes see
//! the backdrop outside the group. Any other blend mode is an **isolated**
//! group: children composite onto a private transparent buffer that is then
//! blended as one layer with the group's mode, opacity, and mask.
//!
//! Approximation: a pass-through group with non-255 opacity or a mask falls
//! back to isolated compositing with `PassThrough` treated as `Normal`. The
//! reference applies the group opacity/mask to the pass-through result while
//! still letting children blend against the parent backdrop; that mixed model
//! is not implemented. Exact pass-through parity is limited to the 255/no-mask
//! case (see the test below).

mod backend;
pub use backend::Backend;
mod blend;
mod canvas_damage;
pub mod cold_profile;
pub mod view_frame;
pub use canvas_damage::CanvasDamage;
mod composite;
mod contact_sheet;
pub use contact_sheet::{SheetGrid, SheetRect};
mod composite_blend;
mod composite_channels;
mod composite_clipping;
mod composite_columns;
pub use composite_columns::CompositeSolid;
mod composite_knockout;
mod composite_plan;
mod composite_region;
mod composite_request;
mod composite_route;
pub use composite_route::{content_route, ContentRoute};
mod composite_rows;
mod document_composite;
mod document_preview;
pub use document_composite::{
    patch_buffer_region, rgba_frame, CompositeScope, DocumentComposite, Refreshed,
};
pub use document_preview::document_preview;
pub mod damage;
mod layer_source;
pub use layer_effects::{layer_effects_pad, layer_paint_bounds};
pub use layer_source::{purge_source_cache, set_source_cache_budget};
mod mask_refine;
pub use mask_refine::{mask_feather_reach, vector_mask_coverage};
mod render_session;
pub use render_session::{RenderSession, DEFAULT_PREVIEW_BUDGET};
mod stroke_backdrop;
pub use stroke_backdrop::{StrokeBackdrop, BACKDROP_BLOCK, DEFAULT_BACKDROP_BUDGET};
pub mod raw_develop;
mod raw_object;
pub use raw_object::{keeps_baked_pixels, open_raw_smart_object};
mod region_level;
mod scheduler;
mod smart_source;
pub use layer_source::{smart_object_document_pixels, smart_object_thumbnail_source};
pub use region_level::{
    band_rows, composite_channels, composite_region, composite_region_level, composite_tiled,
    composite_tiled_channels, keep_channels_tiled, level_size, premultiply_planar, region_level,
    region_level_chunked, stream_composite, ChunkConvert, Level0Solid, Level0Source,
};
mod tile_build;
pub use tile_build::{build_keys, build_keys_solid};
mod frame_samples;
pub mod planar;
pub use frame_samples::{FrameTileSample, FrameTileSamples};
mod tile_pyramid;
pub use tile_pyramid::{
    cache_levels, interleave, level_count, set_cache_levels, Ticket, TileKey, TilePyramid,
    TileSource, TileStats, MAX_CACHE_LEVELS, MIN_CACHE_LEVELS, TILE_SIDE,
};
mod pyramid_level;
#[cfg(any(test, feature = "test-oracle"))]
mod view_pyramid;
#[cfg(any(feature = "gpu", test))]
pub(crate) use composite::mask_alpha;
pub(crate) use composite::{channel, channel_plane, has_channel, render_smart_source};
pub use composite::{
    composite_rgba, decode_adjustment, encode_brightness_contrast,
    encode_brightness_contrast_legacy, encode_brightness_contrast_params, encode_hue_saturation,
    encode_invert, encode_photo_filter, encode_posterize, encode_solid_color_fill,
    encode_threshold,
};
pub use composite_request::{composite, composite_with_blend_time, CompositeRequest};
pub use pictura_codec::{decode_fill, encode_fill_content};
pub use pyramid_level::{PyramidLevel, SMALLEST_SIDE, TILE};
#[cfg(any(test, feature = "test-oracle"))]
pub use view_pyramid::{Planes, ViewPyramid};

mod composite_native;
mod hdr_scene;
pub use composite_native::{
    native_composite_samples, refresh_native_composite, restore_native_composite,
};
pub use hdr_scene::{hdr_scene_region, supports_hdr_scene};
pub use pictura_adjust::{
    apply as apply_adjustment_buffer, match_color_stats, replace_color_mask, replace_color_result,
    replace_color_shift_for, Adjustment, AutoKind, ColorBalanceMode, ExposureGamma,
    GradientFillParams, GradientKind, GradientMapParams, GradientStop, HdrToneMap,
    LocalAdaptationParams, MatchColorAccumulator, MatchColorParams, MatchColorStats, OpacityStop,
    PatternFillParams, ReplaceColorParams, ReplaceColorSample, VariationsBand, VariationsParams,
};
pub use pictura_adjust::{
    raw_geometry_size, render_pictura_raw_rgb16, render_pictura_raw_rgb16_sized,
};
pub use pictura_core::AdjustmentKind;

mod color_balance;
mod gradient_map;
pub use color_balance::encode_color_balance;
pub use gradient_map::{encode_gradient_map, gradient_map_dither};

mod channel_mixer;
pub use channel_mixer::{encode_channel_mixer, encode_channel_mixer_ink};

mod channel_mixer_cmyk;
pub use channel_mixer_cmyk::CmykMix;

mod curves;
pub use curves::encode_curves;

mod adjustment_catalogue;
pub use adjustment_catalogue::{
    adjustment_entry, direct_adjustment, entry_of, AdjustmentEntry, GpuRoute, ImageCommand,
    LayerEntry, ADJUSTMENT_CATALOGUE,
};
mod adjustment_defaults;
pub use adjustment_defaults::{dialog_default, layer_default, Defaults};
mod adjustment_params;
mod adjustment_presets;
pub use adjustment_params::{
    adjustment_editor, adjustment_editor_in_mode, curve_points, hue_saturation_band,
    reset_adjustment, reset_adjustment_in_mode, set_adjustment_param, set_adjustment_param_in_mode,
    set_curve_points, set_hue_saturation_band, AdjustmentEditor, AdjustmentParam, ParamKind,
};
pub use adjustment_presets::{
    blocks_match as preset_blocks_match, delete as delete_preset,
    is_saveable as preset_is_saveable, kind as preset_kind, kind_of as preset_kind_of,
    save as save_preset, saved_block as saved_preset_block, saved_names as saved_preset_names,
    supports_menu as preset_supports_menu, MENU_KINDS, SAVEABLE_KINDS,
};

mod selective_color;
pub use pictura_adjust::{SelectiveColorMethod, SelectiveRange};
pub use selective_color::encode_selective_color;

mod color_lookup;
pub use color_lookup::{
    color_lookup_preset_index, encode_color_lookup, identity_cube, set_color_lookup_preset,
};

mod color_lookup_presets;
pub use color_lookup_presets::{preset_cube, COLOR_LOOKUP_PRESETS};

mod vector_mask;

mod fill;
pub use fill::{
    decode_layer_fill, decode_vector_fill, encode_gradient_fill, encode_gradient_fill_params,
    encode_pattern_fill, gradient_rgba, pattern_preview_rgba,
};

mod svg;
pub use svg::{encode_document_svg, svg_nodes};
mod svg_import;
pub use svg_import::{import_svg, sniff_svg, SvgImport};

pub mod layer_effects;
pub use layer_effects::{
    decode_bevel_emboss, decode_color_overlay, decode_drop_shadow, decode_gradient_overlay,
    decode_inner_glow, decode_inner_shadow, decode_outer_glow, decode_pattern_overlay,
    decode_satin, decode_stroke, paint_reach, BevelDirection, BevelEmboss, BevelHighlight,
    BevelShadow, BevelStyle, BevelTechnique, BevelTexture, ColorOverlay, DashPattern, DropShadow,
    GlowSource, GlowTechnique, GradientOverlay, InnerGlow, InnerShadow, OuterGlow, PatternOverlay,
    Satin, Stroke, StrokeFill, StrokeLine, StrokePosition,
};

/// Whether this build was compiled with the test-only `software-gpu` feature,
/// which lets the GPU probe accept a software (CPU-type) device on any backend.
/// No workspace manifest enables it; only the GPU parity CI jobs pass it.
pub const SOFTWARE_GPU: bool = cfg!(feature = "software-gpu");
#[cfg(feature = "gpu")]
pub mod gpu;
#[cfg(feature = "gpu")]
pub use gpu::{
    backend_label, compiled_backends, device_available, dx12_compiler, dx12_compiler_label,
    env_candidates, gpu_adapter_info, gpu_available, gpu_backend_status, platform, probe_backend,
    probe_backend_outcome, resolve_candidates, selected_backend, set_backend, set_safe_mode,
    GpuAdapterInfo, GpuBackend, GpuBackendStatus, GpuError, Platform, ProbeOutcome, ProbeReport,
};

mod apply_image;
pub use apply_image::{
    apply_image_native, apply_image_planes, apply_image_region, ApplyImageChannel, ApplyImageMode,
    ApplyImageParams, ApplyImagePlanes, ApplyImageTarget,
};
mod calculations;
pub use calculations::{calculate, CalculationsParams};
mod auto_adjustment;
pub use auto_adjustment::{adjustment_auto_source, auto_adjustment_block, AutoHistogram};
mod filter;
pub use filter::apply_configured_auto_native;
pub use filter::{
    adjustment_native_target, apply_adjustment_region, apply_adjustment_region_in_mode,
    apply_adjustment_region_with_native, apply_filter, apply_filter_region,
};

mod shadow_highlight;
mod smart_filter;
pub use smart_filter::{
    adjustment_step, apply_smart_filter_chain, apply_smart_filter_chain_in_mode,
    apply_smart_filter_steps, bake_smart_source_preview, decode_smart_filter,
    filter_mask_limits_coverage, SmartFilterOp,
};

pub mod locks;

mod filter_proxy;
pub use filter_proxy::{ColdSmartSource, FilterProxy, MaskExtremes, PreparedSmartSource};

#[cfg(feature = "gpu")]
mod gpu_filter;
pub mod metrics;
#[cfg(feature = "gpu")]
pub use gpu_filter::{apply_filter_active, filter_gpu_available};

pub mod document_ops;
pub use document_ops::{
    add_gradient_fill, add_group, add_group_full, add_group_in, add_layer, add_layer_full,
    add_layer_in, add_layer_mask, add_layer_mask_converting_background, add_raster_layer_from_rgba,
    add_shape_layer, add_slice, add_smart_filter, add_smart_filter_mask, add_solid_fill,
    add_vector_mask, align_layers, any_effects_visible, apply_auto_align, apply_auto_blend,
    apply_embedded_editor_source, apply_layer_comp, apply_layer_mask, apply_lens_correction,
    apply_pictura_raw, apply_pictura_raw_destructive, apply_pictura_raw_geometry,
    apply_style_blend_options, apply_visibility, arrange_path, arrange_path_index,
    background_from_layer, builtin_pattern, builtin_pattern_by_id, builtin_pattern_id,
    can_add_smart_filter, can_align, can_apply_pictura_raw_destructive, can_arrange_path,
    can_auto_align, can_auto_blend, can_background_from_layer, can_convert_depth, can_convert_mode,
    can_convert_smart_object_to_layers, can_convert_to_smart_object, can_create_clipping_mask,
    can_create_style_layers, can_delete_paths, can_distribute, can_duplicate_path_to,
    can_edit_smart_object_contents, can_lift_selection, can_materialize_smart_source,
    can_merge_scope, can_merge_target, can_move_layer_effects, can_move_path, can_move_path_to,
    can_new_smart_object_via_copy, can_rasterize_layer_style, can_rasterize_smart_object,
    can_release_clipping_mask, can_replace_smart_object_contents, can_reset_smart_object_transform,
    can_set_smart_object_stack_mode, can_transform_smart_object_rect, canvas_plane_bytes,
    capture_last_document_state, capture_layer_comp, clear_all_layer_comp_warnings, clear_layer,
    clear_layer_comp_warning, clear_layer_style, clear_slices, clear_smart_filters,
    clipping_release_paths, conform_for_transfer, content_rect, convert_bit_depth, convert_depth,
    convert_depth_exposure_gamma, convert_for_smart_filters, convert_mode,
    convert_mode_with_profiles, convert_smart_object_to_layers, convert_to_bitmap,
    convert_to_indexed, convert_to_smart_object, convert_type_to_shape, copy_layer,
    copy_layer_style, copy_merged, copy_merged_region, copy_path_to_document,
    copy_shape_attributes, coverage_bounds, create_clipping_mask, create_style_layers,
    create_style_layers_with_base, crop_document, crop_document_grow, defringe,
    delete_cropped_pixels, delete_hidden_layers, delete_layer_mask, delete_paths,
    delete_paths_report, delete_smart_filter, delete_smart_filter_mask, delete_vector_mask,
    distribute_layers, document_bit_depth, document_color_mode, duplicate_is_content_neutral,
    duplicate_layer, duplicate_path_to, duplicate_paths, edit_layer_style_instances,
    edit_layer_style_list, extend_background, fit_smart_object_to_canvas, flatten, flatten_rows,
    flip_document, group_layer, group_paths, has_custom_blending_options, has_forced_locks,
    has_layer_mask, has_layer_style, has_smart_filter_mask, has_vector_mask, hdr_toning_histogram,
    hidden_layer_paths, indexed_exact_available, insert_layer, insertion_is_content_neutral,
    invert_layer_mask, is_background, is_fill_content_layer, is_shape_layer, is_visible_in_panel,
    layer_comp_anchor, layer_comp_changes, layer_comp_missing_ids, layer_comp_warning,
    layer_content_bounds, layer_from_background, layer_live_shape, layer_mask_disabled,
    layer_mask_linked, layer_mask_refinement, layer_shape_paths, layer_style_contour,
    layer_style_effect_names, layer_style_field_default, layer_style_field_names,
    layer_style_gradient, layer_style_instance_count, layer_style_pattern_names, layer_style_value,
    layer_via_copy, layer_via_cut, lens_correction_slots, lift_selection, lock_group_layers,
    mask_coverage_layer, mask_document, mask_document_coverage, merge_lifted, merge_scope,
    move_is_content_neutral, move_layer_effects, move_mask_selection_content, move_path,
    move_path_to, move_path_to_result, move_selection_content, neutral_color,
    new_smart_object_via_copy, next_layer_name, open_as_smart_object, oriented_plane_bytes,
    parent_path, parse_path, paste_clip, paste_layer_style, paste_shape_attributes,
    perspective_crop, perspective_crop_refusal, perspective_crop_size, perspective_crop_sized,
    place_copies, place_embedded_raster, place_smart_object, plan_auto_align, plan_auto_blend,
    plane_has_coverage, preview_pictura_raw, preview_raw_layer_region, prune_layer_comp_warnings,
    raster_smart_object_payload, rasterize_all_layers, rasterize_fill_content,
    rasterize_layer_style, rasterize_shape, rasterize_smart_object, rasterize_vector_mask,
    raw_layer_preview_size, record_placed_cmyk, release_clipping_mask, remove_matte, remove_slice,
    rename_path, reorder_smart_filters, replace_layer_mask, replace_smart_object_contents,
    reset_smart_object_transform, resize_canvas_document, resize_document,
    resize_document_with_styles, resize_shape, resized_plane_bytes, resolve_export_slices,
    resolve_path, resolve_path_mut, resolve_slices, restore_last_document_state, reveal_all,
    reverse_paths, reverse_paths_result, rotate_document, rotate_document_in,
    rotate_document_in_offset, rotate_document_in_with, rotated_plane_bytes, save_view,
    scale_layer_effects, select_similar, selected_content_bounds, selection_reaches_layer,
    selection_transfer_source, selection_transform_point, set_all_effects_visible, set_blend_paths,
    set_color_paths, set_document_global_light, set_document_layer_style_value, set_fill_paths,
    set_layer_live_shape, set_layer_mask_density, set_layer_mask_enabled, set_layer_mask_feather,
    set_layer_mask_linked, set_layer_shape_paths, set_layer_shape_paths_with_rule,
    set_layer_style_contour, set_layer_style_gradient, set_layer_style_pattern,
    set_layer_style_value, set_lock_paths, set_opacity_paths, set_shape_fill,
    set_shape_fill_content, set_shape_stroke, set_slice, set_smart_object_stack_mode,
    set_vector_mask_density, set_vector_mask_enabled, set_vector_mask_feather,
    set_vector_mask_linked, set_visible_paths, shape_bounds, shape_coverage, shape_fill,
    shape_fill_color, shape_fill_content, shape_layer_rect, shape_stroke,
    smart_object_source_bytes, smart_object_stack_mode, smart_source_buffer,
    stack_into_smart_object, stamp_scope, sync_vector_mask_block, transfer_refusal,
    transform_layer, transform_layer_quad, transform_layer_quad_with, transform_layer_warp,
    transform_layer_with, transform_selection, transform_smart_object_rect, translate_layer,
    translate_layer_active, translate_layer_index, translate_layer_mask, translate_layer_path,
    translate_layer_rect, trim_to_content, ungroup_layer, ungroup_paths, untrim_to,
    update_layer_comp, vector_mask_disabled, vector_mask_linked, vector_mask_paths,
    vector_mask_refinement, warp_dest_rect, warp_selection, write_mask_back, AlignEdge,
    ApplyOutcome, Arrange, AutoAlignCancelled, AutoAlignOptions, AutoAlignPlan,
    AutoAlignProjection, AutoAlignProjectionKind, AutoBlendCancelled, AutoBlendOptions,
    AutoBlendPlan, BitmapMethod, BlendObjective, BlendedLayer, Clip, DropPlacement, HalftoneScreen,
    HalftoneShape, Interpolation, LayerMaskKind, LayerStyle, LayerTransform, LayerWarp,
    MaskDocument, MatteBackground, MattingError, MergeError, MergeOutcome, MergeScope,
    NewLayerSpec, PasteMode, ShapeAttributes, ShapeFill, ShapeStroke, ShapeStrokeFill, Slice,
    StampScope, TransferSource, VectorMaskKind, AUTO_ALIGN_PROGRESS_MAX, AUTO_BLEND_PROGRESS_MAX,
    MASK_FLAG_UNLINKED, VECTOR_MASK_FLAG_DISABLED, VECTOR_MASK_FLAG_INVERT,
    VECTOR_MASK_FLAG_NOT_LINKED,
};
pub use document_ops::{
    apply_smart_filter, replace_smart_filter_at, smart_chain_input, smart_filter_record,
};
pub use document_ops::{content_aware_scale, ContentAwareOptions};
pub use document_ops::{insert_layer_above, set_layer_empty_shape_paths};

mod text_render;
mod type_block;
mod type_decor;
mod type_dynamic;
mod type_style;
pub use text_render::{materialize_text_rgba, render_text_layer, BundledRasterizer, BundledText};
mod font_instance;
mod fonts;
pub use fonts::{
    font_family, font_has_outlines, font_postscript_name, generation as font_registry_generation,
    missing_glyph_protection, opentype_features, register_font, replace_font,
    set_missing_glyph_protection,
};
mod missing_fonts;
pub use missing_fonts::{replace_type_fonts, REPLACEMENT_FONT};
mod text_gamma;
pub use text_gamma::{set_text_gamma, text_gamma, text_gamma_alpha, DEFAULT_TEXT_GAMMA};
mod pdf_text;
pub use pdf_text::{pdf_live_type, pdf_type_fonts, LiveType};
mod type_caret;
pub use type_caret::{type_baselines, type_caret_stops};
mod type_box;
mod type_justify;
mod type_paragraph;
pub use type_paragraph::{type_overflows, type_to_paragraph, type_to_point};
mod named_style;
mod type_channels;
pub use named_style::{edit_named_style, NamedStyleEdit};
mod type_layer;
mod type_outline;
mod type_path;
mod type_runs;
pub use type_runs::fit_type_runs;
mod type_path_edit;
mod type_warp;
mod variable_pixels;
pub use type_block::apply_block;
pub use type_box::TypePlacement;
pub use type_dynamic::{apply_dynamic, preset_subpath as dynamic_preset_subpath};
pub use type_layer::{
    add_type_layer, apply_type_style, has_type_layers, materialize_type_layer,
    re_render_type_layers, render_type, replace_type_layer, replace_type_matches,
    replace_variable_text, type_glyph_scale, type_layer_at, type_layer_glyph_scale,
    type_layer_spec, type_layers_editable, type_mask, type_placement,
};
pub use type_outline::{
    outline_paths as type_outline_paths, outline_refusal as type_outline_refusal, OutlineRefusal,
};
pub use type_path::{overflow_point as type_path_overflow_point, path_hit_at, PathHit};
pub use type_path_edit::{
    edit_type_path, flip_type_path, move_type_path_marker, type_path_markers, MarkerPlace,
    TypePathMarker,
};
pub use type_warp::{type_warp_refusal, WarpRefusal};
pub use variable_pixels::{place_pixels, replace_variable_pixels};

pub use pictura_ops::{Anchor, Resample};

#[cfg(test)]
use composite::blend;
#[cfg(test)]
use composite::blend_if_factor;

#[cfg(test)]
mod feature_gate_tests;
#[cfg(test)]
mod test_support;
#[cfg(test)]
mod tests;

#[cfg(test)]
mod coverage_tests;
