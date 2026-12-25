//! Variations as a Smart Filter (#1860).

use super::tests::{filters, smart_state};
use super::*;
use crate::cxxqt_object::impl_filters::cancel_filter_preview;
use pictura_core::{VariationsBand, VariationsParams};

fn variations(midtones_red: f64) -> Adjustment {
    Adjustment::Variations(VariationsParams {
        midtones: VariationsBand {
            color: [midtones_red, 0.0, 0.0],
            lightness: 0.0,
        },
        ..VariationsParams::default()
    })
}

fn stored_params(filter: &SmartFilter) -> VariationsParams {
    let (steps, _) = record_steps(filter).expect("a generic record");
    VariationsParams::from_slots(&steps[0].slots).expect("valid slots")
}

#[test]
fn variation_commit_appends_a_smart_filter() {
    let mut rust = smart_state();
    let before = rust.session.doc.as_ref().unwrap().layers[0].clone();
    assert!(smart_adjustment_kind("variations"));
    assert_eq!(commit_adjustment(&mut rust, &variations(25.0)), Some(true));
    let list = filters(&rust);
    assert_eq!(list.len(), 1);
    assert_eq!(list[0].name, "Variations");
    assert_eq!(stored_params(&list[0]).midtones.color[0], 25.0);
    let (steps, gallery) = record_steps(&list[0]).expect("a generic record");
    assert!(!gallery);
    assert_eq!(steps[0].kind, "variations");
    assert_eq!(steps[0].slots.len(), VariationsParams::SLOTS);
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
fn variation_commit_takes_the_selection_as_mask() {
    let mut rust = smart_state();
    let mut data = vec![0u8; 256];
    data[..128].fill(255);
    rust.session.selection = Some(pictura_select::Selection {
        width: 16,
        height: 16,
        data: data.clone().into(),
    });
    assert_eq!(commit_adjustment(&mut rust, &variations(40.0)), Some(true));
    let layer = &rust.session.doc.as_ref().unwrap().layers[0];
    let so = layer.smart_object().unwrap();
    assert!(so.filter_mask_enabled);
    assert_eq!(so.filter_mask.as_ref().unwrap().data.to_vec(), data);
}

#[test]
fn variation_preview_then_cancel_restores() {
    let mut rust = smart_state();
    let before = rust.session.doc.as_ref().unwrap().layers[0].clone();
    assert!(matches!(
        preview_adjustment(&mut rust, &variations(50.0)),
        Some(Some(_))
    ));
    let list = filters(&rust);
    assert_eq!(list.last().unwrap().name, "Variations");
    assert!(cancel_filter_preview(&mut rust).is_some());
    let after = &rust.session.doc.as_ref().unwrap().layers[0];
    assert_eq!(
        after.smart_object().unwrap().smart_filters,
        before.smart_object().unwrap().smart_filters
    );
    assert_eq!(after.channels(), before.channels());
}

#[test]
fn edit_kind_reports_variations_step() {
    let mut rust = smart_state();
    assert_eq!(commit_adjustment(&mut rust, &variations(35.0)), Some(true));
    let filter = &filters(&rust)[0];
    assert_eq!(edit_kind(filter), 5);
    let (steps, _) = record_steps(filter).unwrap();
    assert_eq!(steps[0].kind, "variations");
    let params = VariationsParams::from_slots(&steps[0].slots).expect("valid slots");
    assert_eq!(params.midtones.color[0], 35.0);
    assert!(edit_begin(&mut rust, "0", 0));
}

#[test]
fn variation_edit_commit_replaces_in_place() {
    let mut rust = smart_state();
    assert_eq!(commit_adjustment(&mut rust, &variations(30.0)), Some(true));
    assert_eq!(commit_kind(&mut rust, "gaussian-blur", &[2.0]), Some(true));
    assert!(edit_begin(&mut rust, "0", 0));
    assert_eq!(commit_adjustment(&mut rust, &variations(75.0)), Some(true));
    edit_end(&mut rust);
    let list = filters(&rust);
    assert_eq!(list.len(), 2);
    assert_eq!(list[0].name, "Variations");
    assert_eq!(stored_params(&list[0]).midtones.color[0], 75.0);
    assert_eq!(list[1].name, "Gaussian Blur");
}
