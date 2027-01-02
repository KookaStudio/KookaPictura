//! Document-scope wrappers around the M10 `pictura-ops` image operations
//! (`IMG-001`, `IMG-002`, `IMG-003`). See the document resize, canvas, and
//! orientation capabilities in `openspec/specs/`.

mod canvas;
mod crop;
mod depth;
mod geometry_tiled;
mod layer_ops;
mod lens_correction;
mod matting;
mod mode;
mod native_store;
mod orient;
mod pictura_raw;
mod resize;
mod resize_tiled;
#[cfg(test)]
mod resize_tiled_tests;
mod rotate_in;
mod slices;
mod smart_filter_apply;
mod smart_filters;

pub use canvas::{canvas_plane_bytes, extend_background, resize_canvas_document};
pub use crop::{
    crop_document, crop_document_grow, delete_cropped_pixels, reveal_all, translate_layer,
    translate_layer_active, translate_layer_index, translate_layer_path, translate_layer_rect,
};
pub use depth::{convert_depth, convert_depth_exposure_gamma, hdr_toning_histogram};
pub use layer_ops::photomerge;
pub use layer_ops::set_layer_empty_shape_paths;
pub use layer_ops::{
    add_gradient_fill, add_group, add_group_full, add_group_in, add_layer, add_layer_full,
    add_layer_in, add_layer_mask, add_layer_mask_converting_background, add_raster_layer_from_rgba,
    add_shape_layer, add_solid_fill, add_vector_mask, align_layers, any_effects_visible,
    apply_auto_align, apply_auto_blend, apply_embedded_editor_source, apply_layer_comp,
    apply_layer_mask, apply_style_blend_options, apply_visibility, arrange_path,
    arrange_path_index, background_from_layer, builtin_pattern, builtin_pattern_by_id,
    builtin_pattern_id, can_align, can_arrange_path, can_auto_align, can_auto_blend,
    can_background_from_layer, can_convert_smart_object_to_layers, can_convert_to_smart_object,
    can_create_clipping_mask, can_create_style_layers, can_delete_paths, can_distribute,
    can_duplicate_path_to, can_edit_smart_object_contents, can_lift_selection,
    can_materialize_smart_source, can_merge_scope, can_merge_target, can_move_layer_effects,
    can_move_path, can_move_path_to, can_new_smart_object_via_copy, can_rasterize_layer_style,
    can_rasterize_smart_object, can_release_clipping_mask, can_replace_smart_object_contents,
    can_reset_smart_object_transform, can_set_smart_object_stack_mode,
    can_transform_smart_object_rect, capture_last_document_state, capture_layer_comp,
    clear_all_layer_comp_warnings, clear_layer, clear_layer_comp_warning, clear_layer_style,
    clipping_release_paths, conform_for_transfer, content_rect, convert_for_smart_filters,
    convert_smart_object_to_layers, convert_to_smart_object, convert_type_to_shape, copy_layer,
    copy_layer_style, copy_merged, copy_merged_region, copy_path_to_document,
    copy_shape_attributes, coverage_bounds, create_clipping_mask, create_style_layers,
    create_style_layers_with_base, delete_hidden_layers, delete_layer_mask, delete_paths,
    delete_paths_report, delete_vector_mask, distribute_layers, duplicate_layer, duplicate_path_to,
    duplicate_paths, edit_layer_style_instances, edit_layer_style_list, fit_smart_object_to_canvas,
    flatten, flatten_rows, group_layer, group_paths, has_custom_blending_options, has_forced_locks,
    has_layer_mask, has_layer_style, has_vector_mask, hidden_layer_paths, insert_layer,
    insert_layer_above, invert_layer_mask, is_background, is_fill_content_layer, is_shape_layer,
    is_visible_in_panel, layer_comp_anchor, layer_comp_changes, layer_comp_missing_ids,
    layer_comp_warning, layer_content_bounds, layer_from_background, layer_live_shape,
    layer_mask_disabled, layer_mask_linked, layer_mask_refinement, layer_shape_paths,
    layer_style_contour, layer_style_effect_names, layer_style_field_default,
    layer_style_field_names, layer_style_gradient, layer_style_instance_count,
    layer_style_pattern_names, layer_style_value, layer_via_copy, layer_via_cut, lift_selection,
    lock_group_layers, mask_coverage_layer, mask_document, mask_document_coverage, merge_lifted,
    merge_scope, move_layer_effects, move_mask_selection_content, move_path, move_path_to,
    move_path_to_result, move_selection_content, neutral_color, new_smart_object_via_copy,
    next_layer_name, open_as_smart_object, parent_path, parse_path, paste_clip, paste_layer_style,
    paste_shape_attributes, perspective_crop, perspective_crop_refusal, perspective_crop_size,
    perspective_crop_sized, place_copies, place_embedded_raster, place_smart_object,
    plan_auto_align, plan_auto_blend, plane_has_coverage, prune_layer_comp_warnings,
    raster_smart_object_payload, rasterize_all_layers, rasterize_fill_content,
    rasterize_layer_style, rasterize_shape, rasterize_smart_object, rasterize_vector_mask,
    release_clipping_mask, rename_path, replace_layer_mask, replace_smart_object_contents,
    reset_smart_object_transform, resize_shape, resolve_path, resolve_path_mut,
    restore_last_document_state, reverse_paths, reverse_paths_result, scale_layer_effects,
    select_similar, selected_content_bounds, selection_reaches_layer, selection_transfer_source,
    selection_transform_point, set_all_effects_visible, set_blend_paths, set_color_paths,
    set_document_global_light, set_document_layer_style_value, set_fill_paths,
    set_layer_live_shape, set_layer_mask_density, set_layer_mask_enabled, set_layer_mask_feather,
    set_layer_mask_linked, set_layer_shape_paths, set_layer_shape_paths_with_rule,
    set_layer_style_contour, set_layer_style_gradient, set_layer_style_pattern,
    set_layer_style_value, set_lock_paths, set_opacity_paths, set_shape_fill,
    set_shape_fill_content, set_shape_stroke, set_smart_object_stack_mode, set_vector_mask_density,
    set_vector_mask_enabled, set_vector_mask_feather, set_vector_mask_linked, set_visible_paths,
    shape_bounds, shape_coverage, shape_fill, shape_fill_color, shape_fill_content,
    shape_layer_rect, shape_stroke, smart_object_source_bytes, smart_object_stack_mode,
    stack_into_smart_object, stamp_scope, sync_vector_mask_block, transfer_refusal,
    transform_layer, transform_layer_quad, transform_layer_quad_with, transform_layer_warp,
    transform_layer_with, transform_selection, transform_smart_object_rect, translate_layer_mask,
    trim_to_content, ungroup_layer, ungroup_paths, untrim_to, update_layer_comp,
    vector_mask_disabled, vector_mask_linked, vector_mask_paths, vector_mask_refinement,
    warp_dest_rect, warp_selection, write_mask_back, AlignEdge, ApplyOutcome, Arrange,
    AutoAlignCancelled, AutoAlignOptions, AutoAlignPlan, AutoAlignProjection,
    AutoAlignProjectionKind, AutoBlendCancelled, AutoBlendOptions, AutoBlendPlan, BlendObjective,
    BlendedLayer, Clip, DropPlacement, Interpolation, LayerMaskKind, LayerStyle, LayerTransform,
    LayerWarp, MaskDocument, MergeError, MergeOutcome, MergeScope, NewLayerSpec, PasteMode,
    ShapeAttributes, ShapeFill, ShapeStroke, ShapeStrokeFill, StampScope, TransferSource,
    VectorMaskKind, AUTO_ALIGN_PROGRESS_MAX, AUTO_BLEND_PROGRESS_MAX, MASK_FLAG_UNLINKED,
    VECTOR_MASK_FLAG_DISABLED, VECTOR_MASK_FLAG_INVERT, VECTOR_MASK_FLAG_NOT_LINKED,
};
pub use layer_ops::{content_aware_scale, ContentAwareOptions};
pub use layer_ops::{
    duplicate_is_content_neutral, insertion_is_content_neutral, move_is_content_neutral,
};
pub(crate) use layer_ops::{empty_group, insert_node, map_shape_layer, raster_layer_from_rgba};
pub use lens_correction::{apply_lens_correction, lens_correction_slots, smart_source_buffer};
pub use matting::{defringe, remove_matte, MatteBackground, MattingError};
pub use mode::{
    can_convert_depth, can_convert_mode, can_edit_duotone, convert_bit_depth, convert_mode,
    convert_mode_with_profiles, convert_to_bitmap, convert_to_duotone, convert_to_indexed,
    convert_to_indexed_with_forced, document_bit_depth, document_color_mode,
    duotone_document_options, indexed_color_table, indexed_color_table_minimum,
    indexed_exact_available, indexed_exact_fits, record_placed_cmyk, replace_indexed_color_table,
    save_view, BitmapMethod, HalftoneScreen, HalftoneShape,
};
pub(crate) use mode::{record_source_cmyk, source_in_document_mode};
pub use orient::{flip_document, oriented_plane_bytes, rotate_document};
pub use pictura_raw::{
    apply_pictura_raw, apply_pictura_raw_destructive, apply_pictura_raw_geometry,
    can_apply_pictura_raw_destructive, preview_pictura_raw, preview_raw_layer_region,
    raw_layer_preview_size,
};
pub use resize::{resize_document, resize_document_with_styles, resized_plane_bytes};
pub use rotate_in::{
    rotate_document_in, rotate_document_in_offset, rotate_document_in_with, rotated_plane_bytes,
};
pub use slices::{
    add_slice, clear_slices, remove_slice, resolve_export_slices, resolve_slices, set_slice, Slice,
};
pub use smart_filter_apply::{
    apply_smart_filter, replace_smart_filter_at, smart_chain_input, smart_filter_record,
};
pub use smart_filters::{
    add_smart_filter, add_smart_filter_mask, can_add_smart_filter, clear_smart_filters,
    delete_smart_filter, delete_smart_filter_mask, has_smart_filter_mask, reorder_smart_filters,
};

/// Reject a zero width or height with `InvalidParams`.
pub(crate) fn valid_size(width: u32, height: u32) -> Result<(), pictura_ops::OpsError> {
    if width == 0 || height == 0 {
        return Err(pictura_ops::OpsError::InvalidParams(
            "width and height must be >= 1".into(),
        ));
    }
    Ok(())
}

/// Give a document that keeps no stored composite (#1216) its composite, for
/// a mode conversion that does not stream its source (Grayscale, CMYK, Lab and
/// depth up-conversion do, #1274); the converted document keeps it, because
/// its composite is then authoritative.
pub(crate) fn materialize_composite(doc: &mut pictura_core::Document) {
    if !doc.layers.is_empty() && !crate::DocumentComposite::is_stored(doc) {
        doc.composite
            .replace(crate::composite_tiled(doc))
            .expect("valid composite");
    }
}

fn refresh_plate_preview(doc: &mut pictura_core::Document) {
    if doc.source.multichannel_plates() {
        let preview = pictura_codec::multichannel_preview(doc);
        doc.composite.replace(preview).expect("valid plate preview");
    }
}

/// Install a layer-less document's merged composite as a bottom Background.
///
/// A geometry operation calls this before mutating so it transforms real
/// pixels instead of leaving the merged composite stale or blank. Does nothing
/// when the document already has layers, or when the composite does not match
/// the document size (there are then no reliable source pixels).
pub(crate) fn materialize_merged_composite(doc: &mut pictura_core::Document) {
    if doc.source.multichannel_plates()
        || !doc.layers.is_empty()
        || !doc.composite.merged_output()
        || doc.width == 0
        || doc.height == 0
        || doc.composite.width != doc.width
        || doc.composite.height != doc.height
    {
        return;
    }
    let plane = doc.width as usize * doc.height as usize;
    let colors = doc.mode.color_channels() as usize;
    let planes = doc.composite.channels as usize;
    if plane == 0 || colors == 0 || colors > planes || doc.composite.data.len() < plane * planes {
        return;
    }
    let mut channels: Vec<pictura_core::Channel> = (0..colors)
        .map(|c| pictura_core::Channel {
            id: c as i16,
            data: doc.composite.data[c * plane..(c + 1) * plane]
                .to_vec()
                .into(),
        })
        .collect();
    let alpha = if planes > colors {
        Some(doc.composite.data[colors * plane..(colors + 1) * plane].to_vec())
    } else {
        doc.channels.first().map(|channel| {
            if channel.data.len() >= plane {
                channel.data[..plane].to_vec()
            } else {
                vec![255; plane]
            }
        })
    };
    channels.push(pictura_core::Channel {
        id: -1,
        data: alpha.unwrap_or_else(|| vec![255; plane]).into(),
    });
    doc.layers = pictura_core::LayerStack::from_layers(vec![pictura_codec::layer_from_parts(
        pictura_core::LayerParts {
            name: "Background".to_string(),
            rect: pictura_core::PsdRect {
                top: 0,
                left: 0,
                bottom: doc.height as i32,
                right: doc.width as i32,
            },
            channels,
            background: true,
            ..Default::default()
        },
    )]);
}

/// Visit each layer depth-first, groups before their children.
pub(crate) fn for_each_layer(
    layers: &mut pictura_core::LayerStack,
    f: &mut impl FnMut(&mut pictura_core::Layer),
) {
    for layer in layers {
        f(layer);
        if let Some(children) = layer.children_mut() {
            for_each_layer(children, f);
        }
    }
}

/// Resample one planar 8-bit channel from `sw×sh` to `dw×dh`: the dense
/// Image Size resampler, kept as `resize_tiled`'s oracle.
///
/// The caller validates the sizes, so a rejected `resize` (which would mean a
/// malformed plane) falls back to passing the input through untouched.
#[cfg(test)]
pub(crate) fn resample_plane(
    data: &[u8],
    sw: u32,
    sh: u32,
    dw: u32,
    dh: u32,
    resample: pictura_ops::Resample,
) -> Vec<u8> {
    let mut plane = pictura_core::PixelBuffer::new(sw, sh, 1);
    let n = plane.data.len().min(data.len());
    plane.data[..n].copy_from_slice(&data[..n]);
    pictura_ops::resize(&plane, dw, dh, resample)
        .map(|b| b.data.to_vec())
        .unwrap_or_else(|_| data.to_vec())
}

#[cfg(test)]
mod job_tests;

#[cfg(test)]
mod tests {
    use super::*;
    use pictura_core::{BitDepth, ColorMode, Document, PixelBuffer};

    type GeometryOp = Box<dyn Fn(&mut Document)>;

    fn layered() -> Document {
        let rgba = vec![200u8; 4 * 4 * 4];
        let mut doc = Document::from_rgba("base", 4, 4, &rgba);
        doc.layers[0].background = true;
        doc.composite
            .replace(crate::composite_rgba(&doc))
            .expect("valid composite");
        doc
    }

    fn merged_only() -> Document {
        let n = 4 * 4;
        let mut data = vec![0u8; n * 4];
        for i in 0..n {
            data[i] = (i * 11) as u8;
            data[n + i] = (i * 7) as u8;
            data[2 * n + i] = (i * 3) as u8;
            data[3 * n + i] = (40 + i * 13) as u8;
        }
        let mut doc = Document::new(4, 4, ColorMode::Rgb, BitDepth::Eight);
        doc.composite
            .replace(PixelBuffer {
                width: 4,
                height: 4,
                channels: 4,
                data: data.into(),
            })
            .expect("valid composite");
        doc.composite.set_merged_output(true);
        doc
    }

    #[test]
    fn a_geometry_op_leaves_the_composite_untouched() {
        let quad = [(0.0, 0.0), (4.0, 0.0), (4.0, 4.0), (0.0, 4.0)];
        let ops: Vec<(&str, GeometryOp)> = vec![
            (
                "resize",
                Box::new(|d| {
                    resize_document(d, 8, 8, pictura_ops::Resample::Nearest).unwrap();
                }),
            ),
            (
                "canvas",
                Box::new(|d| {
                    resize_canvas_document(d, 6, 6, pictura_ops::Anchor::Center).unwrap();
                }),
            ),
            ("crop", Box::new(|d| assert!(crop_document(d, 1, 1, 2, 2)))),
            (
                "crop-grow",
                Box::new(|d| assert!(crop_document_grow(d, -1, -1, 6, 6))),
            ),
            (
                "delete-cropped",
                Box::new(|d| {
                    let _ = delete_cropped_pixels(d);
                }),
            ),
            (
                "extend-background",
                Box::new(|d| {
                    resize_canvas_document(d, 6, 6, pictura_ops::Anchor::Center).unwrap();
                    let _ = extend_background(d, [0, 0, 0]);
                }),
            ),
            ("rotate", Box::new(|d| rotate_document(d, 1).unwrap())),
            ("flip", Box::new(|d| flip_document(d, true).unwrap())),
            ("translate", Box::new(|d| assert!(translate_layer(d, 1, 1)))),
            (
                "rotate-in",
                Box::new(|d| assert!(rotate_document_in(d, 30.0, (2.0, 2.0)))),
            ),
            (
                "perspective",
                Box::new(move |d| assert!(perspective_crop(d, quad))),
            ),
        ];
        for (name, op) in ops {
            let mut doc = layered();
            let before = doc.composite.buffer().clone();
            op(&mut doc);
            assert_eq!(doc.composite, before, "{name} must not composite");
        }
    }

    #[test]
    fn materializing_a_loaded_merged_document_uses_its_alpha_channel() {
        let mut doc = merged_only();
        let plane = 16;
        doc.composite
            .replace(PixelBuffer {
                width: 4,
                height: 4,
                channels: 3,
                data: doc.composite.data[..3 * plane].to_vec().into(),
            })
            .expect("valid composite");
        doc.channels = vec![pictura_core::Channel {
            id: 0,
            data: vec![7u8; plane].into(),
        }];
        materialize_merged_composite(&mut doc);
        let alpha = doc.layers[0]
            .channels()
            .iter()
            .find(|c| c.id == -1)
            .expect("alpha channel");
        assert_eq!(&alpha.data[..], &[7u8; 16]);
    }

    #[test]
    fn a_merged_only_document_keeps_its_pixels_through_geometry() {
        for name in ["resize", "crop", "rotate", "canvas"] {
            let mut doc = merged_only();
            match name {
                "resize" => {
                    resize_document(&mut doc, 8, 8, pictura_ops::Resample::Nearest).unwrap()
                }
                "crop" => assert!(crop_document(&mut doc, 1, 1, 2, 2)),
                "rotate" => rotate_document(&mut doc, 1).unwrap(),
                "canvas" => {
                    resize_canvas_document(&mut doc, 6, 6, pictura_ops::Anchor::Center).unwrap()
                }
                _ => unreachable!(),
            }
            assert_eq!(doc.layers.len(), 1, "{name}: materialized Background");
            let layer = &doc.layers[0];
            assert!(layer.background, "{name}: Background flag");
            let alpha = layer
                .channels()
                .iter()
                .find(|c| c.id == -1)
                .unwrap_or_else(|| panic!("{name}: alpha channel"));
            assert!(
                alpha.data.iter().any(|&v| v < 255),
                "{name}: alpha values preserved"
            );
            doc.composite
                .replace(crate::composite_rgba(&doc))
                .expect("valid composite");
            assert!(
                doc.composite.data.iter().any(|&v| v != 0),
                "{name}: pixels survive"
            );
        }
    }
}
