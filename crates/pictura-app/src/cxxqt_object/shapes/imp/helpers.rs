use super::*;

pub(super) fn prepare_shape_patterns(
    doc: &mut pictura_core::Document,
    spec: &ShapeSpec,
    strict: bool,
) -> bool {
    let before = doc.layer_section_extra.clone();
    for (enabled, payload) in [
        (fill_kind(spec) == 3, &spec.fill_pattern),
        (spec.stroke && spec.stroke_kind == 3, &spec.stroke_pattern),
    ] {
        let resolved = |doc: &mut pictura_core::Document, payload: &str| {
            if strict {
                pattern_from_payload(payload).is_some_and(|params| {
                    super::super::super::impl_layers::ensure_payload_pattern(
                        doc,
                        &params.pattern_id,
                        payload,
                    )
                })
            } else {
                ensure_shape_pattern(doc, payload)
            }
        };
        if enabled && !text(payload).is_some_and(|p| resolved(doc, &p)) {
            doc.layer_section_extra = before;
            return false;
        }
    }
    true
}

pub(super) fn apply_shape_appearance(layer: &mut Layer, spec: &ShapeSpec, foreground: u32) -> i32 {
    let fill = fill_from_spec(spec, foreground);
    pictura_render::set_shape_fill_content(layer, fill.as_ref());
    let Some(stroke) = stroke_from_spec(spec) else {
        return 0;
    };
    pictura_render::set_shape_stroke(layer, Some(&stroke));
    stroke.width as i32
}

pub(in crate::cxxqt_object) fn shape_replace_active_outline_and_clear_work_path(
    view: Pin<&mut PictureView>,
    coords: &[f64],
) -> bool {
    replace_shape_boolean_outline(view, coords, true)
}

pub(super) fn replace_shape_boolean_outline(
    mut view: Pin<&mut PictureView>,
    coords: &[f64],
    clear_work_path: bool,
) -> bool {
    let paths = if coords.is_empty() {
        Vec::new()
    } else {
        let Some(paths) = super::super::super::shape_coords::decode(coords) else {
            return false;
        };
        paths
    };
    let edit = view.as_mut().edit("Path Operation", |rust| {
        let (Some(doc), Some(path)) = (rust.session.doc.as_mut(), rust.layer_target.single())
        else {
            return Edit::None;
        };
        let path = path.to_string();
        let empty = paths.is_empty();
        let Some(layer) = pictura_render::resolve_path(doc, &path).filter(|layer| {
            if empty || clear_work_path {
                super::super::super::paths::editable_shape_layer(doc, &path, layer)
            } else {
                pictura_render::is_shape_layer(layer)
            }
        }) else {
            return Edit::None;
        };
        if empty
            && layer.vector_mask.as_ref().is_some_and(|mask| {
                mask.explicit_empty || mask.invert || mask.disabled || mask.density != 255
            })
        {
            return Edit::None;
        }
        let (width, height) = (doc.width, doc.height);
        if pictura_render::layer_shape_paths(layer, width, height).as_deref()
            == Some(paths.as_slice())
        {
            return Edit::None;
        }
        let before = pictura_render::damage::influence(doc, &path);
        let Some(layer) = pictura_render::resolve_path_mut(doc, &path) else {
            return Edit::None;
        };
        if empty {
            pictura_render::set_layer_empty_shape_paths(layer, width, height);
        } else {
            pictura_render::set_layer_shape_paths(layer, &paths, width, height);
        }
        pictura_render::set_layer_live_shape(layer, None);
        if clear_work_path {
            doc.work_path = VectorPath::default();
        }
        let after = pictura_render::damage::influence(doc, &path);
        match pictura_render::damage::union(before, after) {
            Some(rect) => Edit::regions(vec![rect], true),
            None => Edit::Full,
        }
    });
    !matches!(edit, Edit::None)
}
