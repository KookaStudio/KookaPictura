use super::*;

use super::super::impl_filters::apply_filter_obj_active_region;
use crate::cxxqt_object::edit::Edit;
use core::pin::Pin;
use cxx_qt::CxxQtType;
use cxx_qt_lib::QString;
use pictura_core::{PsdRect, ToningCurve};
use pictura_filters::{Filter, HdrToningParams};
use std::sync::Arc;

#[allow(clippy::too_many_arguments)]
pub(crate) fn params(
    radius: f64,
    strength: f64,
    gamma: f64,
    exposure: f64,
    detail: f64,
    shadow: f64,
    highlight: f64,
    vibrance: f64,
    saturation: f64,
    curve: Option<Arc<ToningCurve>>,
) -> HdrToningParams {
    HdrToningParams {
        radius,
        strength,
        gamma,
        exposure,
        detail,
        shadow,
        highlight,
        vibrance,
        saturation,
        curve,
    }
}

/// A Toning Curve from the bridge: empty is none; anything but 256 samples is
/// refused.
pub(crate) fn toning_curve(samples: &[f64]) -> Result<Option<Arc<ToningCurve>>, ()> {
    match samples.len() {
        0 => Ok(None),
        256 => Ok(Some(Arc::new(std::array::from_fn(|i| samples[i] as f32)))),
        _ => Err(()),
    }
}

pub(crate) fn hdr_toning_histogram(view: &PictureView) -> Vec<f64> {
    let Some(doc) = view.rust().session.doc.as_ref() else {
        return Vec::new();
    };
    let (axis, bins) = pictura_render::hdr_toning_histogram(doc);
    [axis.min_ev, axis.max_ev]
        .into_iter()
        .chain(bins.iter().map(|&b| f64::from(b)))
        .collect()
}

/// Run HDR Toning (a preview over `preview` when given) and refresh the canvas;
/// records `label` on a commit.
pub(crate) fn run(
    mut view: Pin<&mut PictureView>,
    params: HdrToningParams,
    preview: Option<PsdRect>,
    label: Option<&str>,
) -> bool {
    if !crate::cxxqt_object::image_adjust::adjustment_permitted(view.rust(), "hdr-toning", false) {
        return false;
    }
    let commit = label.is_some();
    let region = {
        let mut rust = view.as_mut().rust_mut();
        apply_filter_obj_active_region(&mut rust, Filter::HdrToning(params), commit, preview)
    };
    let Some(region) = region else {
        return false;
    };
    let outcome = match region {
        Some(rect) => Edit::regions(vec![rect], false),
        None => Edit::Full,
    };
    match label {
        Some(label) => {
            view.as_mut().edit(label, |_| outcome);
        }
        None => {
            view.as_mut().preview(|_| outcome);
        }
    }
    true
}

#[allow(clippy::too_many_arguments)]
pub(crate) fn hdr_toning_preview(
    view: Pin<&mut PictureView>,
    radius: f64,
    strength: f64,
    gamma: f64,
    exposure: f64,
    detail: f64,
    shadow: f64,
    highlight: f64,
    vibrance: f64,
    saturation: f64,
    curve: &[f64],
    _x: i32,
    _y: i32,
    _w: i32,
    _h: i32,
) -> bool {
    // The global pivot makes a cropped section differ from the commit, so a
    // preview always runs the whole layer, still without recording history.
    let Ok(curve) = toning_curve(curve) else {
        return false;
    };
    run(
        view,
        params(
            radius, strength, gamma, exposure, detail, shadow, highlight, vibrance, saturation,
            curve,
        ),
        None,
        None,
    )
}

#[allow(clippy::too_many_arguments)]
pub(crate) fn hdr_toning_apply(
    view: Pin<&mut PictureView>,
    radius: f64,
    strength: f64,
    gamma: f64,
    exposure: f64,
    detail: f64,
    shadow: f64,
    highlight: f64,
    vibrance: f64,
    saturation: f64,
    curve: &[f64],
    label: &QString,
) -> bool {
    let Ok(curve) = toning_curve(curve) else {
        return false;
    };
    run(
        view,
        params(
            radius, strength, gamma, exposure, detail, shadow, highlight, vibrance, saturation,
            curve,
        ),
        None,
        Some(&label.to_string()),
    )
}
