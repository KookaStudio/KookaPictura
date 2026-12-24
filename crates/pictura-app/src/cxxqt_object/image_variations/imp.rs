use super::*;

use super::super::helpers_composite::buffer_to_image;
use super::super::impl_filters::{apply_op_active_region, cancel_filter_preview, ActiveOp};
use super::super::picture::preview_picture_of;
use crate::cxxqt_object::edit::Edit;
use core::pin::Pin;
use cxx_qt::CxxQtType;
use cxx_qt_lib::QImage;
use pictura_core::{PsdRect, VariationsBand, VariationsParams};
use pictura_render::Adjustment;

use super::ffi::QList_f64;

/// Decode the dialog's 13-double value vector:
/// `[shadows r,g,b,lightness, midtones r,g,b,lightness,
///   highlights r,g,b,lightness, saturation]`.
pub(super) fn parse_values(values: &[f64]) -> Option<VariationsParams> {
    if values.len() != 13
        || values
            .iter()
            .any(|v| !v.is_finite() || !(-100.0..=100.0).contains(v))
    {
        return None;
    }
    let band = |at: usize| VariationsBand {
        color: [values[at], values[at + 1], values[at + 2]],
        lightness: values[at + 3],
    };
    Some(VariationsParams {
        shadows: band(0),
        midtones: band(4),
        highlights: band(8),
        saturation: values[12],
    })
}

pub(super) fn run(
    mut view: Pin<&mut PictureView>,
    p: VariationsParams,
    preview: Option<PsdRect>,
    label: Option<&str>,
) -> bool {
    if !crate::cxxqt_object::image_adjust::adjustment_permitted(view.rust(), "variations", false) {
        return false;
    }
    let adjustment = Adjustment::Variations(p);
    if let Some(applied) = smart_route(view.as_mut(), &adjustment, label) {
        return applied;
    }
    let commit = label.is_some();
    let region = {
        let mut rust = view.as_mut().rust_mut();
        apply_op_active_region(
            &mut rust,
            &ActiveOp::Adjustment(adjustment),
            commit,
            preview,
            false,
        )
    };
    let Some(region) = region else {
        {
            let mut rust = view.as_mut().rust_mut();
            let _ = cancel_filter_preview(&mut rust);
        }
        view.as_mut().recomposite();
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

/// On a Smart Object, preview or commit `adjustment` as a Smart Filter
/// (`smart_apply`); `None` elsewhere, so the destructive path runs.
fn smart_route(
    mut view: Pin<&mut PictureView>,
    adjustment: &Adjustment,
    label: Option<&str>,
) -> Option<bool> {
    use crate::cxxqt_object::filter_tools::smart_apply;
    if let Some(label) = label {
        return smart_apply::route_adjustment_commit(view, adjustment, label);
    }
    let region = {
        let mut rust = view.as_mut().rust_mut();
        smart_apply::preview_adjustment(&mut rust, adjustment)?
    };
    match region {
        Some(Some(rect)) => view.as_mut().refresh_region(rect),
        Some(None) => view.as_mut().recomposite(),
        None => return Some(false),
    }
    Some(true)
}

pub(super) fn image_variations_preview(
    mut view: Pin<&mut PictureView>,
    values: &QList_f64,
    x: i32,
    y: i32,
    w: i32,
    h: i32,
) -> bool {
    let values: Vec<f64> = values.iter().copied().collect();
    let Some(p) = parse_values(&values) else {
        view.as_mut()
            .rust_mut()
            .filters
            .set_error(Some("the Variations settings are malformed".to_string()));
        return false;
    };
    let section = (w > 0 && h > 0).then_some(PsdRect {
        top: y,
        left: x,
        bottom: y + h,
        right: x + w,
    });
    run(view, p, section, None)
}

pub(super) fn image_variations_apply(mut view: Pin<&mut PictureView>, values: &QList_f64) -> bool {
    let values: Vec<f64> = values.iter().copied().collect();
    let Some(p) = parse_values(&values) else {
        view.as_mut()
            .rust_mut()
            .filters
            .set_error(Some("the Variations settings are malformed".to_string()));
        return false;
    };
    run(view, p, None, Some("Variations"))
}

pub(super) fn image_variations_thumbnail(
    view: &PictureView,
    values: &QList_f64,
    size: i32,
    show_clipping: bool,
) -> QImage {
    let values: Vec<f64> = values.iter().copied().collect();
    let Some(p) = parse_values(&values) else {
        return QImage::default();
    };
    let rust = view.rust();
    let Some(doc) = rust.session.doc.as_ref() else {
        return QImage::default();
    };
    let side = size.clamp(1, 512) as u32;
    // Thumbnails always show the pre-dialog picture plus the requested total
    // settings, so a live preview (even a partial visible rect) cannot compound
    // into the step a click commits.
    let restored = rust.session.live.filter_preview().map(|preview| {
        let mut copy = doc.clone();
        if let Some(layer) = pictura_render::resolve_path_mut(&mut copy, &preview.layer_path) {
            let original = preview.baseline.original(layer).into_owned();
            *layer = original;
        }
        copy
    });
    let source = restored.as_ref().unwrap_or(doc);
    let mut buffer = preview_picture_of(source, side);
    let original = show_clipping.then(|| buffer.clone());
    if pictura_render::apply_adjustment_buffer(&Adjustment::Variations(p), &mut buffer).is_err() {
        return QImage::default();
    }
    if let Some(original) = original {
        let n = buffer.pixel_count();
        for i in 0..n {
            let mut high = false;
            let mut low = false;
            for c in 0..3 {
                let before = original.data[c * n + i];
                let after = buffer.data[c * n + i];
                high |= after == 255 && before < 255;
                low |= after == 0 && before > 0;
            }
            if high {
                for c in 0..3 {
                    buffer.data[c * n + i] = if c == 0 { 255 } else { 0 };
                }
            } else if low {
                for c in 0..3 {
                    buffer.data[c * n + i] = if c == 2 { 255 } else { 0 };
                }
            }
        }
    }
    buffer_to_image(&buffer)
}

#[cfg(test)]
mod tests {
    use super::parse_values;

    #[test]
    fn values_vector_round_trips_and_rejects_malformed() {
        let mut values = vec![0.0; 13];
        values[0] = 5.0;
        values[7] = -10.0;
        values[12] = 25.0;
        let parsed = parse_values(&values).expect("13 in-range values parse");
        assert_eq!(parsed.shadows.color[0], 5.0);
        assert_eq!(parsed.midtones.lightness, -10.0);
        assert_eq!(parsed.saturation, 25.0);
        assert!(parse_values(&[0.0; 12]).is_none());
        assert!(parse_values(&[0.0; 14]).is_none());
        let mut out = values.clone();
        out[3] = 101.0;
        assert!(parse_values(&out).is_none());
        let mut nan = values;
        nan[12] = f64::NAN;
        assert!(parse_values(&nan).is_none());
    }
}
