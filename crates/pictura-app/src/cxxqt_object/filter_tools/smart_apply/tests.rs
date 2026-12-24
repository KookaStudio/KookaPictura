use super::*;
use crate::cxxqt_object::impl_filters::{
    apply_filter_active_region, cancel_filter_preview, pixel_filter_target,
};
use crate::cxxqt_object::tests::pixel_layer;
use crate::layer_target::LayerTarget;
use pictura_core::{BitDepth, ColorMode, Document};

/// A 16×16 embedded Smart Object with a left/right step, so a blur shows.
pub(super) fn smart_state() -> PictureViewRust {
    let mut doc = Document::new(16, 16, ColorMode::Rgb, BitDepth::Eight);
    let mut layer = pixel_layer("px", 16, 16, (40, 120, 200));
    for ch in layer.channels_mut().iter_mut().filter(|c| c.id >= 0) {
        ch.data = (0..16 * 16)
            .map(|i| if i % 16 < 8 { 40u8 } else { 200 })
            .collect();
    }
    doc.layers = pictura_core::LayerStack::from_layers(vec![layer]);
    assert!(pictura_render::convert_to_smart_object(&mut doc, "0"));
    PictureViewRust {
        session: crate::cxxqt_object::document_session::DocumentSession::with_document(doc),
        layer_target: LayerTarget::only("0"),
        gpu_compute: false,
        ..Default::default()
    }
}

pub(super) fn filters(rust: &PictureViewRust) -> Vec<pictura_core::SmartFilter> {
    rust.session.doc.as_ref().unwrap().layers[0]
        .smart_object()
        .unwrap()
        .smart_filters
        .clone()
}

#[test]
fn preview_cancel_restores_layer() {
    let mut rust = smart_state();
    let before = rust.session.doc.as_ref().unwrap().layers[0].clone();
    rust.session.selection = Some(pictura_select::Selection {
        width: 16,
        height: 16,
        data: vec![255; 256].into(),
    });
    assert!(apply_filter_active_region(&mut rust, "gaussian-blur", &[3.0], false, None).is_some());
    assert_eq!(filters(&rust).len(), 1, "the preview pushes the record");
    assert!(rust.session.doc.as_ref().unwrap().layers[0]
        .smart_object()
        .unwrap()
        .filter_mask
        .is_some());
    assert!(cancel_filter_preview(&mut rust).is_some());
    let after = &rust.session.doc.as_ref().unwrap().layers[0];
    let (a, b) = (
        after.smart_object().unwrap(),
        before.smart_object().unwrap(),
    );
    assert_eq!(a.smart_filters, b.smart_filters);
    assert_eq!(a.filter_mask, b.filter_mask);
    assert_eq!(a.filter_mask_enabled, b.filter_mask_enabled);
    assert_eq!(after.channels(), before.channels());
}

#[test]
fn preview_then_commit_appends_once() {
    let mut rust = smart_state();
    for radius in [1.0, 4.0] {
        assert!(
            apply_filter_active_region(&mut rust, "gaussian-blur", &[radius], false, None)
                .is_some()
        );
    }
    assert_eq!(commit_kind(&mut rust, "gaussian-blur", &[4.0]), Some(true));
    let list = filters(&rust);
    assert_eq!(list.len(), 1);
    assert_eq!(list[0].name, "Gaussian Blur");
    assert!(rust.session.live.filter_preview().is_none());
}

#[test]
fn gallery_commits_one_entry() {
    let mut rust = smart_state();
    let kinds = vec!["gaussian-blur".to_string(), "emboss".to_string()];
    let mut params = vec![2.0];
    params.extend(catalogue::descriptor("emboss").unwrap().defaults());
    let steps = stack_steps(&kinds, &params).expect("steps");
    assert!(smart_commit(&mut rust, &steps, true));
    let list = filters(&rust);
    assert_eq!(list.len(), 1);
    assert_eq!(list[0].name, pictura_codec::FILTER_GALLERY_NAME);
    let (decoded, gallery) = pictura_codec::decode_pictura_filter(&list[0].options).unwrap();
    assert!(gallery);
    assert_eq!(decoded.len(), 2);
}

#[test]
fn pixel_target_refuses_smart_object() {
    let mut rust = smart_state();
    assert!(pixel_filter_target(&mut rust).is_none());
    assert!(rust
        .filters
        .error()
        .as_deref()
        .is_some_and(|e| e.contains("smart object")));

    let mut linked = smart_state();
    pictura_codec::edit_layer(
        &mut linked.session.doc.as_mut().unwrap().layers[0],
        |parts| {
            parts.smart_object.as_mut().unwrap().kind = pictura_core::SmartObjectKind::External;
        },
    );
    assert_eq!(
        commit_kind(&mut linked, "gaussian-blur", &[2.0]),
        Some(false)
    );
    assert!(filters(&linked).is_empty());

    let mut excluded = smart_state();
    assert_eq!(commit_kind(&mut excluded, "liquify", &[]), Some(false));
    assert!(excluded
        .filters
        .error()
        .as_deref()
        .is_some_and(|e| e.starts_with("Rasterize the Smart Object")));
}

#[test]
fn last_filter_appends() {
    let mut rust = smart_state();
    assert_eq!(commit_kind(&mut rust, "gaussian-blur", &[2.0]), Some(true));
    let (kind, params) = rust.filters.last().clone().expect("last filter");
    assert_eq!(commit_kind(&mut rust, &kind, &params), Some(true));
    assert_eq!(filters(&rust).len(), 2);
}

/// A Smart Object carrying Gaussian Blur (index 0) then Emboss (index 1).
fn two_filter_state() -> PictureViewRust {
    let mut rust = smart_state();
    assert_eq!(commit_kind(&mut rust, "gaussian-blur", &[1.0]), Some(true));
    assert_eq!(commit_kind(&mut rust, "emboss", &[]), Some(true));
    let _ = pictura_render::composite_rgba(rust.session.doc.as_ref().unwrap());
    rust
}

#[test]
fn edit_kind_reports_generic_and_gallery() {
    let mut rust = two_filter_state();
    let kinds = vec!["gaussian-blur".to_string()];
    let steps = stack_steps(&kinds, &[2.0]).expect("steps");
    assert!(smart_commit(&mut rust, &steps, true));
    assert_eq!(commit_kind(&mut rust, "blur", &[]), Some(true));
    let kinds: Vec<i32> = filters(&rust).iter().map(edit_kind).collect();
    // Gaussian Blur and Emboss have dialogs, the gallery is 4, Blur has none.
    assert_eq!(kinds, vec![3, 3, 4, 0]);
    assert!(!edit_begin(&mut rust, "0", 3), "a filter with no dialog");
    assert!(!edit_begin(&mut rust, "0", 9), "out of range");
    assert!(edit_begin(&mut rust, "0", 2));
}

#[test]
fn edit_preview_hides_filters_above() {
    let mut rust = two_filter_state();
    let before = filters(&rust);
    assert!(edit_begin(&mut rust, "0", 0));
    assert!(apply_filter_active_region(&mut rust, "gaussian-blur", &[5.0], false, None).is_some());
    let previewed = filters(&rust);
    assert_eq!(previewed.len(), 1, "the filter above is not previewed");
    assert_ne!(
        previewed[0].options, before[0].options,
        "the edited values preview"
    );
    assert!(cancel_filter_preview(&mut rust).is_some());
    edit_end(&mut rust);
    assert_eq!(filters(&rust), before, "cancel restores the whole chain");
}

#[test]
fn edit_commit_replaces_in_place() {
    let mut rust = two_filter_state();
    assert!(pictura_render::delete_smart_filter_mask(
        rust.session.doc.as_mut().unwrap(),
        "0"
    ));
    let before = filters(&rust);
    set_selection_everywhere(&mut rust);
    assert!(edit_begin(&mut rust, "0", 0));
    assert!(apply_filter_active_region(&mut rust, "gaussian-blur", &[5.0], false, None).is_some());
    assert_eq!(commit_kind(&mut rust, "gaussian-blur", &[5.0]), Some(true));
    edit_end(&mut rust);
    let after = filters(&rust);
    assert_eq!(after.len(), 2, "replaced, not appended");
    assert_eq!(after[1], before[1], "the filter above is kept");
    let (steps, _) = record_steps(&after[0]).expect("generic record");
    assert_eq!(steps[0].slots, vec![5.0]);
    let so = rust.session.doc.as_ref().unwrap().layers[0]
        .smart_object()
        .unwrap();
    assert!(so.filter_mask.is_none(), "an edit does not add a mask");
}

fn set_selection_everywhere(rust: &mut PictureViewRust) {
    rust.session.selection = Some(pictura_select::Selection {
        width: 16,
        height: 16,
        data: vec![255; 256].into(),
    });
}

fn preview_rect() -> PsdRect {
    PsdRect {
        top: 0,
        left: 0,
        bottom: 16,
        right: 16,
    }
}

fn preview_steps(kind: &str, params: &[f64]) -> Vec<FilterStep> {
    vec![single_step(kind, params).expect("valid preview step")]
}

fn chain_preview(
    rust: &PictureViewRust,
    steps: &[FilterStep],
    gallery: bool,
) -> pictura_core::PixelBuffer {
    super::super::canvas_proxy::smart_proxy_buffer(rust, steps, gallery, preview_rect(), 1.0)
        .expect("smart proxy")
}

fn live_reference(
    rust: &mut PictureViewRust,
    steps: &[FilterStep],
    gallery: bool,
) -> pictura_core::PixelBuffer {
    smart_preview(rust, steps, gallery).expect("live preview");
    let doc = rust.session.doc.as_ref().unwrap();
    pictura_render::composite_rgba(doc)
}

#[test]
fn gallery_smart_chain_preview() {
    let rust = two_filter_state();
    let before = filters(&rust);
    let steps = preview_steps("gaussian-blur", &[3.0]);
    let shown = chain_preview(&rust, &steps, true);
    let mut reference = two_filter_state();
    assert_eq!(
        shown.data,
        live_reference(&mut reference, &steps, true).data
    );
    assert_eq!(filters(&rust), before);
    assert!(rust.session.live.filter_preview().is_none());
}

#[test]
fn shear_smart_chain_preview() {
    let rust = two_filter_state();
    let mut slots = catalogue::descriptor("shear").unwrap().defaults();
    slots[2] = 0.5;
    let steps = preview_steps("shear", &slots);
    let shown = chain_preview(&rust, &steps, false);
    let mut reference = two_filter_state();
    assert_eq!(
        shown.data,
        live_reference(&mut reference, &steps, false).data
    );
    assert_eq!(filters(&rust).len(), 2);
}

#[test]
fn smart_chain_reedit_preview() {
    let mut rust = two_filter_state();
    let before = filters(&rust);
    assert!(edit_begin(&mut rust, "0", 0));
    let steps = preview_steps("gaussian-blur", &[4.0]);
    let shown = chain_preview(&rust, &steps, true);
    let mut reference = two_filter_state();
    assert!(edit_begin(&mut reference, "0", 0));
    assert_eq!(
        shown.data,
        live_reference(&mut reference, &steps, true).data
    );
    let base = smart_state();
    let base = pictura_render::composite_rgba(base.session.doc.as_ref().unwrap());
    assert_ne!(shown.data, base.data);
    assert_eq!(chain_preview(&rust, &[], true).data, base.data);
    assert_eq!(filters(&rust), before);
    edit_end(&mut rust);
    assert_eq!(filters(&rust), before);
}

#[test]
fn smart_chain_mask_preview() {
    for editing in [false, true] {
        let mut rust = two_filter_state();
        let mut reference = two_filter_state();
        for state in [&mut rust, &mut reference] {
            let doc = state.session.doc.as_mut().unwrap();
            let mut active = doc.layers[0].clone();
            active.blend = pictura_core::BlendMode::Multiply;
            if editing {
                pictura_codec::edit_layer(&mut active, |parts| {
                    let so = parts.smart_object.as_mut().unwrap();
                    so.smart_filters[1].enabled = false;
                    so.filter_mask = Some(FilterMask {
                        rect: preview_rect(),
                        data: (0..256)
                            .map(|i| if i % 16 < 8 { 96 } else { 255 })
                            .collect::<Vec<_>>()
                            .into(),
                    });
                    so.filter_mask_enabled = true;
                });
            }
            doc.layers = pictura_core::LayerStack::from_layers(vec![
                pixel_layer("below", 16, 16, (180, 90, 60)),
                active,
            ]);
            state.layer_target = LayerTarget::only("1");
            state.session.selection = Some(pictura_select::Selection {
                width: 16,
                height: 16,
                data: (0..256)
                    .map(|i| if i / 16 < 8 { 128 } else { 0 })
                    .collect::<Vec<_>>()
                    .into(),
            });
            if editing {
                assert!(edit_begin(state, "1", 0));
            }
        }
        let steps = preview_steps("gaussian-blur", &[4.0]);
        let shown = chain_preview(&rust, &steps, false);
        let reduced = super::super::canvas_proxy::smart_proxy_buffer(
            &rust,
            &steps,
            false,
            preview_rect(),
            0.5,
        )
        .expect("reduced masked preview");
        let expected = live_reference(&mut reference, &steps, false);
        assert_eq!(shown.data, expected.data);
        let mut flat = Document::new(16, 16, ColorMode::Rgb, BitDepth::Eight);
        flat.composite.replace(expected).unwrap();
        let reduced_reference = pictura_render::FilterProxy::new(&flat, None, preview_rect(), 0.5)
            .unwrap()
            .into_document();
        assert_eq!(reduced.data, reduced_reference.composite.buffer().data);
    }
}

#[test]
fn smart_chain_crop_preview() {
    let rust = two_filter_state();
    let steps = preview_steps("gaussian-blur", &[3.0]);
    let region = PsdRect {
        top: 4,
        left: 4,
        bottom: 12,
        right: 12,
    };
    let shown = super::super::canvas_proxy::smart_proxy_buffer(&rust, &steps, true, region, 1.0)
        .expect("cropped preview");
    let mut reference = two_filter_state();
    let whole = live_reference(&mut reference, &steps, true);
    for channel in 0..4 {
        for y in 0..8 {
            let start = channel * 256 + (y + 4) * 16 + 4;
            let out = channel * 64 + y * 8;
            assert_eq!(&shown.data[out..out + 8], &whole.data[start..start + 8]);
        }
    }
}

#[test]
fn reduced_smart_chain_preview() {
    let rust = two_filter_state();
    let doc = rust.session.doc.as_ref().unwrap();
    let object = doc.layers[0].smart_object().unwrap();
    assert!(object.filter_mask_enabled && object.filter_mask_extend_with_white);
    assert_eq!(
        object.filter_mask.as_ref().unwrap().data.to_vec(),
        vec![255]
    );
    let cached = pictura_render::FilterProxy::render_cached_smart(
        doc,
        "0",
        preview_rect(),
        0.5,
        &[pictura_filters::Filter::GaussianBlur { radius: 2.0 }],
        false,
        usize::MAX,
    );
    assert!(
        cached.is_some(),
        "the white mask keeps the warm chain eligible"
    );
    let steps = preview_steps("gaussian-blur", &[4.0]);
    let shown =
        super::super::canvas_proxy::smart_proxy_buffer(&rust, &steps, true, preview_rect(), 0.5)
            .expect("reduced preview");
    assert_eq!((shown.width, shown.height), (8, 8));
    let input = pictura_render::composite_rgba(rust.session.doc.as_ref().unwrap());
    let plane = input.pixel_count();
    let channels = [0, 1, 2, -1]
        .into_iter()
        .enumerate()
        .map(|(index, id)| pictura_core::Channel {
            id,
            data: input.data[index * plane..(index + 1) * plane]
                .to_vec()
                .into(),
        })
        .collect();
    let layer = pictura_codec::layer_from_parts(pictura_core::LayerParts {
        rect: preview_rect(),
        channels,
        ..Default::default()
    });
    let mut reference = Document::new(16, 16, ColorMode::Rgb, BitDepth::Eight);
    reference.layers = pictura_core::LayerStack::from_layers(vec![layer]);
    let proxy = pictura_render::FilterProxy::new(&reference, None, preview_rect(), 0.5).unwrap();
    let want = proxy
        .render(
            "0",
            &[pictura_filters::Filter::GaussianBlur { radius: 2.0 }],
            false,
        )
        .unwrap();
    assert_eq!(shown.data, want.data);
    let identity = preview_steps("gaussian-blur", &[0.1]);
    let other =
        super::super::canvas_proxy::smart_proxy_buffer(&rust, &identity, true, preview_rect(), 0.5)
            .expect("reduced preview");
    assert_ne!(shown.data, other.data, "the pending effect contributes");
}

#[test]
fn pixel_layer_preview_unchanged() {
    let mut doc = Document::new(16, 16, ColorMode::Rgb, BitDepth::Eight);
    doc.layers =
        pictura_core::LayerStack::from_layers(vec![pixel_layer("pixel", 16, 16, (40, 120, 200))]);
    let mut rust = PictureViewRust {
        session: crate::cxxqt_object::document_session::DocumentSession::with_document(doc),
        layer_target: LayerTarget::only("0"),
        gpu_compute: false,
        ..Default::default()
    };
    let before = rust.session.doc.as_ref().unwrap().layers[0]
        .channels()
        .to_vec();
    let result = super::super::canvas_proxy::pane_buffer(
        &mut rust,
        "shear",
        &catalogue::descriptor("shear").unwrap().defaults(),
        16,
    )
    .expect("pane");
    assert_eq!((result.width, result.height), (16, 16));
    assert_eq!(
        rust.session.doc.as_ref().unwrap().layers[0].channels(),
        &before
    );
}

#[test]
fn smart_preview_unknown_record() {
    let mut rust = two_filter_state();
    pictura_codec::edit_layer(&mut rust.session.doc.as_mut().unwrap().layers[0], |parts| {
        parts
            .smart_object
            .as_mut()
            .unwrap()
            .smart_filters
            .push(pictura_core::SmartFilter {
                filter_id: -987,
                name: "unknown".to_string(),
                enabled: true,
                options: Vec::new().into(),
                ..Default::default()
            });
    });
    let steps = preview_steps("gaussian-blur", &[2.0]);
    assert!(super::super::canvas_proxy::smart_proxy_buffer(
        &rust,
        &steps,
        true,
        preview_rect(),
        1.0
    )
    .is_none());
    pictura_codec::edit_layer(&mut rust.session.doc.as_mut().unwrap().layers[0], |parts| {
        parts
            .smart_object
            .as_mut()
            .unwrap()
            .smart_filters
            .last_mut()
            .unwrap()
            .enabled = false;
    });
    assert!(super::super::canvas_proxy::smart_proxy_buffer(
        &rust,
        &steps,
        true,
        preview_rect(),
        1.0
    )
    .is_some());
    pictura_codec::edit_layer(&mut rust.session.doc.as_mut().unwrap().layers[0], |parts| {
        parts
            .smart_object
            .as_mut()
            .unwrap()
            .smart_filters
            .last_mut()
            .unwrap()
            .enabled = true;
    });
    assert!(edit_begin(&mut rust, "0", 0));
    assert!(super::super::canvas_proxy::smart_proxy_buffer(
        &rust,
        &steps,
        true,
        preview_rect(),
        1.0
    )
    .is_some());
    edit_end(&mut rust);
}

#[test]
fn smart_preview_colored_pencil() {
    let rust = two_filter_state();
    let kinds = vec!["colored-pencil-rgb".to_string(), "cutout".to_string()];
    let params = vec![4.0, 8.0, 25.0, 1.0, 40.0, 140.0, 220.0, 4.0, 4.0, 2.0];
    let steps = stack_steps(&kinds, &params).expect("mixed stack");
    let shown = chain_preview(&rust, &steps, true);
    let mut reference = two_filter_state();
    assert_eq!(
        shown.data,
        live_reference(&mut reference, &steps, true).data
    );
    assert_eq!(steps[0].slots[4..7], [40.0, 140.0, 220.0]);
}

#[test]
fn smart_preview_budget_fallback() {
    let rust = two_filter_state();
    let steps = preview_steps("gaussian-blur", &[2.0]);
    let enormous = PsdRect {
        top: 0,
        left: 0,
        bottom: i32::MAX,
        right: i32::MAX,
    };
    assert!(super::super::canvas_proxy::smart_proxy_with_budget(
        &rust, &steps, true, enormous, 1.0, 1024
    )
    .is_none());
    assert_eq!(filters(&rust).len(), 2);
    assert!(rust.session.live.filter_preview().is_none());
}

#[test]
fn smart_preview_colored_pencil_crop_uses_layer_origin() {
    let mut rust = two_filter_state();
    let doc = rust.session.doc.as_mut().unwrap();
    doc.layers[0].rect.left += 2;
    doc.layers[0].rect.right += 2;
    let _ = pictura_render::composite_rgba(doc);
    let kinds = vec!["colored-pencil-rgb".to_string(), "cutout".to_string()];
    let params = vec![4.0, 8.0, 25.0, 1.0, 40.0, 140.0, 220.0, 4.0, 4.0, 2.0];
    let steps = stack_steps(&kinds, &params).unwrap();
    let region = PsdRect {
        top: 4,
        left: 4,
        bottom: 12,
        right: 12,
    };
    let shown =
        super::super::canvas_proxy::smart_proxy_buffer(&rust, &steps, true, region, 1.0).unwrap();
    let whole = live_reference(&mut rust, &steps, true);
    for c in 0..4 {
        for y in 0..8 {
            let from = c * 256 + (y + 4) * 16 + 4;
            let to = c * 64 + y * 8;
            assert_eq!(&shown.data[to..to + 8], &whole.data[from..from + 8]);
        }
    }
}

#[test]
fn smart_shear_reduced_matches_reduced_cached_source() {
    let rust = two_filter_state();
    let mut slots = catalogue::descriptor("shear").unwrap().defaults();
    slots[2] = 0.5;
    let steps = preview_steps("shear", &slots);
    let shown =
        super::super::canvas_proxy::smart_proxy_buffer(&rust, &steps, false, preview_rect(), 0.5)
            .expect("reduced Shear");
    let input = pictura_render::composite_rgba(rust.session.doc.as_ref().unwrap());
    let plane = input.pixel_count();
    let channels = [0, 1, 2, -1]
        .into_iter()
        .enumerate()
        .map(|(index, id)| pictura_core::Channel {
            id,
            data: input.data[index * plane..(index + 1) * plane]
                .to_vec()
                .into(),
        })
        .collect();
    let layer = pictura_codec::layer_from_parts(pictura_core::LayerParts {
        rect: preview_rect(),
        channels,
        ..Default::default()
    });
    let mut reference = Document::new(16, 16, ColorMode::Rgb, BitDepth::Eight);
    reference.layers = pictura_core::LayerStack::from_layers(vec![layer]);
    let shear =
        crate::cxxqt_object::filter_map::filter_from_kind_params("shear", &steps[0].slots).unwrap();
    let want = pictura_render::FilterProxy::new(&reference, None, preview_rect(), 0.5)
        .unwrap()
        .render("0", &[shear], false)
        .unwrap();
    assert_eq!(shown.data, want.data);
}

#[test]
fn smart_reduced_offset_mask_matches_staged_reference() {
    fn offset_mask_state() -> PictureViewRust {
        let mut rust = two_filter_state();
        let doc = rust.session.doc.as_mut().unwrap();
        doc.layers[0].rect.left += 2;
        doc.layers[0].rect.right += 2;
        pictura_codec::edit_layer(&mut doc.layers[0], |parts| {
            let object = parts.smart_object.as_mut().unwrap();
            object.filter_mask = Some(FilterMask {
                rect: preview_rect(),
                data: (0..256)
                    .map(|i| if i % 16 < 8 { 96 } else { 255 })
                    .collect::<Vec<_>>()
                    .into(),
            });
            object.filter_mask_enabled = true;
        });
        let _ = pictura_render::composite_rgba(doc);
        rust
    }
    let mut shear_slots = catalogue::descriptor("shear").unwrap().defaults();
    shear_slots[2] = 0.5;
    for (steps, gallery) in [
        (preview_steps("gaussian-blur", &[4.0]), true),
        (preview_steps("shear", &shear_slots), false),
    ] {
        for region in [
            preview_rect(),
            PsdRect {
                top: 4,
                left: 4,
                bottom: 12,
                right: 12,
            },
        ] {
            let rust = offset_mask_state();
            let shown =
                super::super::canvas_proxy::smart_proxy_buffer(&rust, &steps, gallery, region, 0.5)
                    .expect("reduced masked preview");
            let mut reference = offset_mask_state();
            let expected = live_reference(&mut reference, &steps, gallery);
            let mut flat = Document::new(16, 16, ColorMode::Rgb, BitDepth::Eight);
            flat.composite.replace(expected).unwrap();
            let reduced = pictura_render::FilterProxy::new(&flat, None, region, 0.5)
                .unwrap()
                .into_document();
            assert_eq!(shown.data, reduced.composite.buffer().data);
        }
    }
}

#[test]
fn smart_colored_pencil_reedit_and_reduced_width() {
    let kinds = vec!["colored-pencil-rgb".to_string(), "cutout".to_string()];
    let params = vec![4.0, 8.0, 25.0, 1.0, 40.0, 140.0, 220.0, 4.0, 4.0, 2.0];
    let steps = stack_steps(&kinds, &params).unwrap();
    let make = || {
        let mut rust = two_filter_state();
        assert!(smart_commit(&mut rust, &steps, true));
        assert_eq!(commit_kind(&mut rust, "gaussian-blur", &[1.0]), Some(true));
        let _ = pictura_render::composite_rgba(rust.session.doc.as_ref().unwrap());
        assert!(edit_begin(&mut rust, "0", 2));
        rust
    };
    let rust = make();
    let shown = chain_preview(&rust, &steps, true);
    let mut reference = make();
    assert_eq!(
        shown.data,
        live_reference(&mut reference, &steps, true).data
    );
    let scaled = catalogue::scale_pixel_params(&steps[0].kind, &steps[0].slots, 0.5);
    assert_eq!(scaled[0], 2.0);
    assert_eq!(&scaled[3..], &steps[0].slots[3..]);
    let reduced =
        super::super::canvas_proxy::smart_proxy_buffer(&rust, &steps, true, preview_rect(), 0.5)
            .expect("reduced re-edit");
    let mut flat = Document::new(16, 16, ColorMode::Rgb, BitDepth::Eight);
    flat.composite
        .replace(live_reference(&mut make(), &steps, true))
        .unwrap();
    let expected = pictura_render::FilterProxy::new(&flat, None, preview_rect(), 0.5)
        .unwrap()
        .into_document();
    assert_eq!(reduced.data, expected.composite.buffer().data);
}

#[test]
fn smart_shear_reedit_hides_later_filters() {
    let mut slots = catalogue::descriptor("shear").unwrap().defaults();
    slots[2] = 0.5;
    let make = || {
        let mut rust = two_filter_state();
        assert_eq!(commit_kind(&mut rust, "shear", &slots), Some(true));
        assert_eq!(commit_kind(&mut rust, "gaussian-blur", &[2.0]), Some(true));
        let _ = pictura_render::composite_rgba(rust.session.doc.as_ref().unwrap());
        assert!(edit_begin(&mut rust, "0", 2));
        rust
    };
    let rust = make();
    let steps = preview_steps("shear", &slots);
    let shown = chain_preview(&rust, &steps, false);
    let mut reference = make();
    assert_eq!(
        shown.data,
        live_reference(&mut reference, &steps, false).data
    );
    assert_eq!(filters(&rust).len(), 4);
}

#[test]
fn selection_becomes_mask_and_clears_after_commit() {
    let mut rust = smart_state();
    let mut data = vec![0u8; 256];
    data[..128].fill(255);
    rust.session.selection = Some(pictura_select::Selection {
        width: 16,
        height: 16,
        data: data.clone().into(),
    });
    assert_eq!(commit_kind(&mut rust, "gaussian-blur", &[2.0]), Some(true));
    let layer = &rust.session.doc.as_ref().unwrap().layers[0];
    let so = layer.smart_object().unwrap();
    assert!(so.filter_mask_enabled);
    assert_eq!(so.filter_mask.as_ref().unwrap().data.to_vec(), data);
    assert!(rust.session.selection.is_none(), "the commit deselects");
    assert!(
        rust.session.deselected_selection.is_some(),
        "Reselect remembers the selection"
    );
}

#[test]
fn refused_smart_filter_keeps_selection() {
    let mut rust = smart_state();
    set_selection_everywhere(&mut rust);
    assert_eq!(commit_kind(&mut rust, "liquify", &[]), Some(false));
    assert!(rust.session.selection.is_some());
}

#[test]
fn staged_awa_step_keeps_constraint_records_instead_of_session_id() {
    let line = pictura_filters::AwaConstraint {
        points: vec![[0.1, 0.3], [0.8, 0.5]],
        polygon: false,
        orientation: pictura_filters::AwaOrientation::Fixed(0.25),
    };
    let records = vec![line.to_record()];
    let id = crate::cxxqt_object::filter_tools::adaptive_wide_angle::awa_register_records(&records)
        .expect("valid constraint record");
    let mut slots = catalogue::descriptor("adaptive-wide-angle")
        .unwrap()
        .defaults();
    slots[6] = f64::from(id);
    let step = single_step("adaptive-wide-angle", &slots).unwrap();
    assert_eq!(step.resources, records);
    assert_eq!(step.slots[6], 0.0);
    slots[6] = f64::from(u32::MAX);
    assert!(single_step("adaptive-wide-angle", &slots).is_none());
}

/// What a preview worker renders for the captured state.
fn worker_preview(
    rust: &PictureViewRust,
    steps: &[FilterStep],
    gallery: bool,
) -> Option<pictura_core::PixelBuffer> {
    let (input, source) = super::super::smart_proxy::SmartProxyInput::capture(rust)?;
    super::super::smart_proxy::render_smart_proxy(
        &input,
        &source,
        steps,
        gallery,
        preview_rect(),
        1.0,
        usize::MAX,
    )
}

#[test]
fn cold_gallery_preview_matches_warm() {
    let mut rust = two_filter_state();
    let before = filters(&rust);
    let revision = rust.session.content_revision;
    let steps = preview_steps("gaussian-blur", &[3.0]);
    let expected = chain_preview(&rust, &steps, true);
    rust.filter_jobs.force_cold_for_test = true;
    assert!(
        super::super::canvas_proxy::smart_proxy_buffer(&rust, &steps, true, preview_rect(), 1.0)
            .is_none(),
        "a synchronous preview decoded on its caller's thread"
    );
    let shown = worker_preview(&rust, &steps, true).expect("decoded on the worker");
    assert_eq!(shown.data, expected.data);
    assert_eq!(filters(&rust), before);
    assert_eq!(rust.session.content_revision, revision);
    assert!(rust.session.live.filter_preview().is_none());
}

#[test]
fn cold_gallery_uses_live_preview_baseline() {
    let mut rust = two_filter_state();
    let original = filters(&rust);
    let preview = preview_steps("gaussian-blur", &[3.0]);
    let expected = chain_preview(&rust, &preview, true);
    let temporary = preview_steps("blur", &[]);
    assert!(smart_preview(&mut rust, &temporary, false).is_some());
    let temporary_filters = filters(&rust);
    assert_ne!(temporary_filters, original);
    // The live plane gets its first identity after the baseline was captured.
    let _ = rust.session.doc.as_ref().unwrap().layers[0]
        .smart_object()
        .unwrap()
        .payload_identity();
    rust.filter_jobs.force_cold_for_test = true;
    for _ in 0..2 {
        let shown = worker_preview(&rust, &preview, true).expect("cold preview");
        assert_eq!(shown.data, expected.data);
    }
    assert_eq!(filters(&rust), temporary_filters);
    assert!(cancel_filter_preview(&mut rust).is_some());
    assert_eq!(filters(&rust), original);
}

#[test]
fn cold_shear_uses_latest_candidate() {
    let mut rust = two_filter_state();
    let mut values = catalogue::descriptor("shear").unwrap().defaults();
    values[2] = 0.5;
    let initial = preview_steps("shear", &values);
    values[2] = -0.5;
    values[4] = -0.5;
    let current = preview_steps("shear", &values);
    let previous = chain_preview(&rust, &initial, false);
    let expected = chain_preview(&rust, &current, false);
    assert_ne!(previous.data, expected.data);
    let before = filters(&rust);
    rust.filter_jobs.force_cold_for_test = true;
    let first = worker_preview(&rust, &initial, false).expect("cold preview");
    assert_eq!(first.data, previous.data);
    let second = worker_preview(&rust, &current, false).expect("retained source");
    assert_eq!(second.data, expected.data);
    assert_eq!(filters(&rust), before);
    assert!(rust.session.live.filter_preview().is_none());
}
