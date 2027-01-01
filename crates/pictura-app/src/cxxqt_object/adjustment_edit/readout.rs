//! The Info panel's before-and-after values: the mean of the sampled box of the
//! picture without and with the adjustment being previewed, never a wider
//! composite.

use super::super::display_preview::PreviewKind;
use super::super::document_session::{FilterPreview, PreviewSource};
use super::super::eyedropper_sample::mean_planar_argb;
use super::super::geometry::layer_has_effects;
use super::super::hdr_preview::mean_scene;
use super::super::hit_testing::{mask_target_base, sample_box};
use super::super::picture::picture_region;
use super::super::state::PictureViewRust;
use super::PictureView;
use cxx_qt::CxxQtType;
use pictura_core::{BitDepth, Document, Layer, PsdRect};

pub(super) fn adjustment_preview_active(view: &PictureView) -> bool {
    active(view.rust())
}

pub(super) fn adjustment_preview_argb(view: &PictureView, x: i32, y: i32, size: i32) -> Vec<u32> {
    argb_pair(view.rust(), x, y, size).map_or_else(Vec::new, |pair| pair.to_vec())
}

pub(super) fn adjustment_preview_scene(view: &PictureView, x: i32, y: i32, size: i32) -> Vec<f64> {
    scene_pair(view.rust(), x, y, size).unwrap_or_default()
}

fn active(rust: &PictureViewRust) -> bool {
    rust.session.live.adjustment_preview()
        || rust
            .display_preview
            .as_ref()
            .is_some_and(|preview| preview.kind == PreviewKind::Adjustment)
}

fn argb_pair(rust: &PictureViewRust, x: i32, y: i32, size: i32) -> Option<[u32; 2]> {
    let at = box_rect(rust, x, y, size)?;
    let before = mean_planar_argb(&pictura_render::composite_region(&before_at(rust, at)?, at));
    let after = match unpreviewed_after(rust, at) {
        Some(doc) => mean_planar_argb(&pictura_render::composite_region(&doc, at)),
        None => mean_planar_argb(&picture_region(rust.session.doc.as_ref()?, rust, at)),
    };
    Some([before, after])
}

fn scene_pair(rust: &PictureViewRust, x: i32, y: i32, size: i32) -> Option<Vec<f64>> {
    let at = box_rect(rust, x, y, size)?;
    let scene = |doc: &Document| {
        pictura_render::hdr_scene_region(doc, at, false).map(|samples| mean_scene(&samples))
    };
    let before = scene(&before_at(rust, at)?)?;
    let after = match unpreviewed_after(rust, at) {
        Some(doc) => scene(&doc)?,
        None => scene(rust.session.doc.as_ref()?)?,
    };
    Some([before, after].concat())
}

fn box_rect(rust: &PictureViewRust, x: i32, y: i32, size: i32) -> Option<PsdRect> {
    let doc = rust.session.doc.as_ref()?;
    sample_box(x, y, size, doc.width as i32, doc.height as i32)
}

/// A document that composites inside `at` as it did before the live
/// adjustment; `None` without one. Other pixels may be missing.
fn before_at(rust: &PictureViewRust, at: PsdRect) -> Option<Document> {
    if !active(rust) {
        return None;
    }
    if let Some(original) = rust.before_adjustment_edit() {
        return Some(original);
    }
    let live = rust.session.doc.as_ref()?;
    let (path, layer) = if let Some(preview) = rust.session.live.filter_preview() {
        (
            preview.layer_path.as_str(),
            original_layer(live, preview, at)?,
        )
    } else {
        let (path, original) = rust.session.live.mask_filter_preview()?;
        (mask_target_base(path), original.clone())
    };
    let mut doc = live.clone();
    *pictura_render::resolve_path_mut(&mut doc, path)? = layer;
    Some(doc)
}

fn original_layer(doc: &Document, preview: &FilterPreview, at: PsdRect) -> Option<Layer> {
    let live = pictura_render::resolve_path(doc, &preview.layer_path)?;
    let box_alone =
        pictura_render::document_bit_depth(doc) == BitDepth::Eight && !layer_has_effects(live);
    box_alone
        .then(|| preview.baseline.original_box(live, at))
        .flatten()
        .or_else(|| Some(preview.baseline.cached_original(live).clone()))
}

/// The adjusted document inside `at` when the live section preview left some of
/// it out; `None` when the picture as shown already holds the adjusted pixels.
/// Sections run pointwise adjustments only, so the box alone is exact.
fn unpreviewed_after(rust: &PictureViewRust, at: PsdRect) -> Option<Document> {
    let preview = rust.session.live.filter_preview()?;
    let PreviewSource::AdjustmentSection {
        adjustment,
        section,
        ignore_selection,
    } = &preview.source
    else {
        return None;
    };
    if at.intersect(*section) == Some(at) {
        return None;
    }
    let live = rust.session.doc.as_ref()?;
    let mut layer = original_layer(live, preview, at)?;
    let selection = rust
        .session
        .selection
        .as_ref()
        .filter(|_| !ignore_selection)
        .map(pictura_select::Selection::coverage);
    pictura_render::apply_adjustment_region_with_native(
        &mut layer,
        adjustment,
        selection.as_ref(),
        at,
        pictura_render::CmykMix::for_document(live).as_ref(),
        pictura_render::document_color_mode(live).into(),
        pictura_render::adjustment_native_target(live, &preview.layer_path, adjustment).ok()?,
    )
    .ok()?;
    let mut doc = live.clone();
    *pictura_render::resolve_path_mut(&mut doc, &preview.layer_path)? = layer;
    Some(doc)
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::cxxqt_object::document_session::{DocumentSession, PreviewBaseline};
    use crate::cxxqt_object::hit_testing::mean_argb;
    use crate::cxxqt_object::impl_filters::{
        apply_op_active_region, cancel_filter_preview, ActiveOp,
    };
    use crate::cxxqt_object::picture::composites_so_far;
    use pictura_render::Adjustment;

    const SIDE: u32 = 8;

    /// An 8 × 8 picture whose red channel is unique at every pixel.
    fn view() -> PictureViewRust {
        let rgba: Vec<u8> = (0..SIDE * SIDE)
            .flat_map(|i| [i as u8, 100, 200, 255])
            .collect();
        let mut view = PictureViewRust {
            session: DocumentSession::with_document(Document::from_rgba("d", SIDE, SIDE, &rgba)),
            ..Default::default()
        };
        view.select_only_layer("0");
        view
    }

    fn preview(view: &mut PictureViewRust, op: ActiveOp, section: Option<PsdRect>) {
        assert!(apply_op_active_region(view, &op, false, section, false).is_some());
    }

    fn left_half() -> Option<PsdRect> {
        Some(PsdRect {
            top: 0,
            left: 0,
            bottom: SIDE as i32,
            right: SIDE as i32 / 2,
        })
    }

    fn shown(view: &PictureViewRust, x: i32, y: i32) -> u32 {
        let at = box_rect(view, x, y, 1).expect("inside");
        let doc = view.session.doc.as_ref().expect("doc");
        mean_planar_argb(&pictura_render::composite_region(doc, at))
    }

    #[test]
    fn adjustment_readout_rebuilds_a_section_original_once() {
        let mut view = view();
        let whole = |layer: &Layer| {
            layer
                .channels()
                .iter()
                .map(|channel| (channel.id, channel.data.to_vec()))
                .collect::<Vec<_>>()
        };
        let layer = |view: &PictureViewRust| {
            pictura_render::resolve_path(view.session.doc.as_ref().expect("doc"), "0")
                .expect("layer")
                .clone()
        };
        let before = whole(&layer(&view));
        for op in [Adjustment::Invert, Adjustment::Posterize(2)] {
            preview(&mut view, ActiveOp::Adjustment(op), left_half());
            let live = layer(&view);
            assert_ne!(whole(&live), before);
            let baseline = &view.session.live.filter_preview().expect("live").baseline;
            let first = baseline.cached_original(&live);
            assert_eq!(whole(first), before);
            assert!(std::ptr::eq(first, baseline.cached_original(&live)));
        }
    }

    #[test]
    fn adjustment_readout_pairs_a_pixel_layer() {
        let mut view = view();
        assert_eq!(argb_pair(&view, 3, 2, 1), None, "no preview is live");
        let before = shown(&view, 3, 2);
        preview(&mut view, ActiveOp::Adjustment(Adjustment::Invert), None);
        let after = shown(&view, 3, 2);
        assert_ne!(before, after);
        let composites = composites_so_far();
        assert_eq!(argb_pair(&view, 3, 2, 1), Some([before, after]));
        assert!(composites_so_far() <= composites + 1, "one pixel is read");
        assert_eq!(argb_pair(&view, SIDE as i32, 0, 1), None, "outside");
        cancel_filter_preview(&mut view);
        assert_eq!(argb_pair(&view, 3, 2, 1), None);
        assert_eq!(shown(&view, 3, 2), before);
    }

    #[test]
    fn adjustment_readout_adjusts_outside_the_section() {
        let mut whole = view();
        preview(&mut whole, ActiveOp::Adjustment(Adjustment::Invert), None);
        let mut view = view();
        let untouched: Vec<u32> = [1, 6].map(|x| shown(&view, x, 5)).to_vec();
        preview(
            &mut view,
            ActiveOp::Adjustment(Adjustment::Invert),
            left_half(),
        );
        assert_eq!(shown(&view, 6, 5), untouched[1], "the section stops short");
        for (x, before) in [1, 6].into_iter().zip(untouched) {
            assert_eq!(
                argb_pair(&view, x, 5, 1),
                Some([before, shown(&whole, x, 5)]),
                "x {x}"
            );
        }
    }

    #[test]
    fn adjustment_readout_averages_the_sampled_box() {
        let mean = |view: &PictureViewRust, x: i32, y: i32| {
            mean_argb(
                (y - 1..=y + 1)
                    .flat_map(|sy| (x - 1..=x + 1).map(move |sx| (sx, sy)))
                    .map(|(sx, sy)| shown(view, sx, sy)),
            )
        };
        let mean_corner = |view: &PictureViewRust| {
            mean_argb(
                [(0, 0), (1, 0), (0, 1), (1, 1)]
                    .into_iter()
                    .map(|(x, y)| shown(view, x, y)),
            )
        };
        let original = view();
        let mut whole = view();
        preview(&mut whole, ActiveOp::Adjustment(Adjustment::Invert), None);
        let mut section = view();
        preview(
            &mut section,
            ActiveOp::Adjustment(Adjustment::Invert),
            left_half(),
        );
        // Inside the section, across its edge, and outside it.
        for x in [2, 4, 6] {
            let pair = Some([mean(&original, x, 3), mean(&whole, x, 3)]);
            assert_eq!(argb_pair(&whole, x, 3, 3), pair, "whole, x {x}");
            assert_eq!(argb_pair(&section, x, 3, 3), pair, "section, x {x}");
        }
        let corner = Some([mean_corner(&original), mean_corner(&whole)]);
        assert_eq!(
            argb_pair(&section, 0, 0, 3),
            corner,
            "clamped at the corner"
        );
        let PreviewBaseline::Section { whole, .. } = &section
            .session
            .live
            .filter_preview()
            .expect("live")
            .baseline
        else {
            panic!("a section preview keeps a section baseline");
        };
        assert!(whole.get().is_none(), "the whole layer is not rebuilt");
    }

    #[test]
    fn adjustment_readout_keeps_the_selection_outside_the_section() {
        let mut view = view();
        view.session.selection = Some(pictura_select::Selection::none(SIDE, SIDE));
        let before = shown(&view, 6, 5);
        preview(
            &mut view,
            ActiveOp::Adjustment(Adjustment::Invert),
            left_half(),
        );
        assert_eq!(argb_pair(&view, 6, 5, 1), Some([before, before]));
    }

    #[test]
    fn adjustment_readout_pairs_a_mask_target() {
        let mut view = view();
        {
            let doc = view.session.doc.as_mut().expect("doc");
            assert!(pictura_render::add_layer_mask(
                doc,
                "0",
                pictura_render::LayerMaskKind::RevealAll,
                None
            ));
        }
        view.layers.set_edit_target(Some("0".to_string()));
        let before = shown(&view, 3, 2);
        preview(&mut view, ActiveOp::Adjustment(Adjustment::Invert), None);
        let after = shown(&view, 3, 2);
        assert_ne!(before, after, "the inverted mask hides the layer");
        assert_eq!(argb_pair(&view, 3, 2, 1), Some([before, after]));
    }

    #[test]
    fn adjustment_readout_ignores_filters_but_not_hdr_toning() {
        let mut view = view();
        preview(
            &mut view,
            ActiveOp::Filter(pictura_filters::Filter::GaussianBlur { radius: 1.0 }),
            None,
        );
        assert!(!active(&view));
        cancel_filter_preview(&mut view);
        preview(
            &mut view,
            ActiveOp::Filter(pictura_filters::Filter::HdrToning(Default::default())),
            None,
        );
        assert!(active(&view));
    }
}
