//! Shadows/Highlights as a Smart Filter (#996).

use super::tests::{filters, smart_state};
use super::*;
use crate::cxxqt_object::impl_filters::cancel_filter_preview;
use pictura_core::{ShadowsHighlightsOptions, ShadowsHighlightsParams};

fn shadows(amount: f64) -> Adjustment {
    Adjustment::ShadowsHighlights(ShadowsHighlightsParams {
        shadows_amount: amount,
        highlights_amount: 0.0,
        local: Some(ShadowsHighlightsOptions::FACTORY),
    })
}

fn stored_params(filter: &SmartFilter) -> ShadowsHighlightsParams {
    let (steps, _) = record_steps(filter).expect("a generic record");
    ShadowsHighlightsParams::from_slots(&steps[0].slots).expect("valid slots")
}

#[test]
fn shadow_highlight_commit_appends_a_smart_filter() {
    let mut rust = smart_state();
    let before = rust.session.doc.as_ref().unwrap().layers[0].clone();
    assert_eq!(commit_adjustment(&mut rust, &shadows(60.0)), Some(true));
    let list = filters(&rust);
    assert_eq!(list.len(), 1);
    assert_eq!(list[0].name, "Shadows/Highlights");
    assert_eq!(stored_params(&list[0]).shadows_amount, 60.0);
    let after = &rust.session.doc.as_ref().unwrap().layers[0];
    assert_eq!(
        after.smart_object().unwrap().payload_digest,
        before.smart_object().unwrap().payload_digest,
        "the source is untouched"
    );
    assert!(
        rust.filters.last().is_none(),
        "Last Filter repeats filters only"
    );
}

#[test]
fn shadow_highlight_commit_takes_the_selection_as_mask() {
    let mut rust = smart_state();
    let mut data = vec![0u8; 256];
    data[..128].fill(255);
    rust.session.selection = Some(pictura_select::Selection {
        width: 16,
        height: 16,
        data: data.clone().into(),
    });
    assert_eq!(commit_adjustment(&mut rust, &shadows(40.0)), Some(true));
    let layer = &rust.session.doc.as_ref().unwrap().layers[0];
    let so = layer.smart_object().unwrap();
    assert!(so.filter_mask_enabled);
    assert_eq!(so.filter_mask.as_ref().unwrap().data.to_vec(), data);
}

#[test]
fn shadow_highlight_preview_then_cancel_restores() {
    let mut rust = smart_state();
    let before = rust.session.doc.as_ref().unwrap().layers[0].clone();
    assert!(matches!(
        preview_adjustment(&mut rust, &shadows(50.0)),
        Some(Some(_))
    ));
    let list = filters(&rust);
    assert_eq!(list.last().unwrap().name, "Shadows/Highlights");
    assert!(cancel_filter_preview(&mut rust).is_some());
    let after = &rust.session.doc.as_ref().unwrap().layers[0];
    assert_eq!(
        after.smart_object().unwrap().smart_filters,
        before.smart_object().unwrap().smart_filters
    );
    assert_eq!(after.channels(), before.channels());
}

#[test]
fn a_pointwise_adjustment_is_refused_on_a_smart_object() {
    let mut rust = smart_state();
    assert_eq!(
        commit_adjustment(&mut rust, &Adjustment::Invert),
        Some(false)
    );
    assert!(rust.filters.error().is_some());
    assert!(filters(&rust).is_empty());
}

#[test]
fn edit_kind_reports_an_adjustment_step() {
    let mut rust = smart_state();
    assert_eq!(commit_adjustment(&mut rust, &shadows(35.0)), Some(true));
    let filter = &filters(&rust)[0];
    assert_eq!(edit_kind(filter), 5);
    let (steps, _) = record_steps(filter).unwrap();
    let block = crate::cxxqt_object::image_adjust::adjustment_block_from_slots(
        &steps[0].kind,
        &steps[0].slots,
    );
    let data = pictura_core::AdjustmentData {
        key: block[..4].try_into().unwrap(),
        data: block[4..].to_vec().into(),
    };
    let Some(Adjustment::ShadowsHighlights(params)) = pictura_render::decode_adjustment(&data)
    else {
        panic!("the block decodes to Shadows/Highlights");
    };
    assert_eq!(params.shadows_amount, 35.0);
    assert!(edit_begin(&mut rust, "0", 0));
}

#[test]
fn shadow_highlight_edit_commit_replaces_in_place() {
    let mut rust = smart_state();
    assert_eq!(commit_adjustment(&mut rust, &shadows(30.0)), Some(true));
    assert_eq!(commit_kind(&mut rust, "gaussian-blur", &[2.0]), Some(true));
    assert!(edit_begin(&mut rust, "0", 0));
    assert_eq!(commit_adjustment(&mut rust, &shadows(75.0)), Some(true));
    edit_end(&mut rust);
    let list = filters(&rust);
    assert_eq!(list.len(), 2);
    assert_eq!(list[0].name, "Shadows/Highlights");
    assert_eq!(stored_params(&list[0]).shadows_amount, 75.0);
    assert_eq!(list[1].name, "Gaussian Blur");
}
