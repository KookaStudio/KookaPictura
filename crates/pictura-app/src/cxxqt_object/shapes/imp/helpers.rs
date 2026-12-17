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
