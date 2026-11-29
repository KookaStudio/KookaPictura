//! Quick Compare's "before" image (#1515): the document as its view received
//! it, kept beside the live one and shown through its own tile pyramid.
//!
//! The baseline is a clone taken in `replace_document`. Layer planes share
//! their tiles copy-on-write, so the clone costs only what is edited after it.
//! Free functions over a [`PictureView`] (their own bridge).

use super::super::helpers_composite::level_display_image;
use super::super::qobject::PictureView;
use super::super::state::PictureViewRust;
use super::rebuild::build_keys;
use cxx_qt::CxxQtType;
use cxx_qt_lib::QImage;
use pictura_core::{Document, PsdRect};
use pictura_render::{PyramidLevel, TilePyramid, TileSource};
use std::cell::RefCell;

#[cxx_qt::bridge]
pub mod ffi {
    unsafe extern "C++" {
        include!("cxx-qt-lib/qimage.h");
        type QImage = cxx_qt_lib::QImage;

        include!("pictura_app/src/cxxqt_object.cxxqt.h");
        #[namespace = "pictura"]
        type PictureView = super::PictureView;
    }

    #[namespace = "pictura"]
    extern "Rust" {
        /// Whether the view holds a baseline to compare against.
        fn quick_compare_available(view: &PictureView) -> bool;
        /// The baseline's width in pixels; 0 without one.
        fn quick_compare_width(view: &PictureView) -> i32;
        /// The baseline's height in pixels; 0 without one.
        fn quick_compare_height(view: &PictureView) -> i32;
        /// A premultiplied crop of the baseline's display at pyramid `level`
        /// and level-space rect `(x, y, w, h)`; null when it misses the level.
        fn quick_compare_crop(
            view: &PictureView,
            level: i32,
            x: i32,
            y: i32,
            w: i32,
            h: i32,
        ) -> QImage;
    }
}

/// The opened document and the display tiles built from it.
pub(in crate::cxxqt_object) struct Baseline {
    doc: Document,
    cache: RefCell<TilePyramid>,
}

impl Baseline {
    pub(in crate::cxxqt_object) fn new(doc: Document) -> Self {
        // ponytail: a quarter of the display budget; the before side is shown
        // only while comparing, so its tiles may be evicted freely.
        let budget = pictura_core::memory::governor().display_budget() / 4;
        let cache = TilePyramid::new(doc.width, doc.height, budget);
        Self {
            doc,
            cache: RefCell::new(cache),
        }
    }

    #[cfg(test)]
    pub(in crate::cxxqt_object) fn document(&self) -> &Document {
        &self.doc
    }

    /// `rect` of `level`, premultiplied, or `None` when it misses the level.
    /// Missing tiles are built at once.
    // ponytail: synchronous even on large documents, so the first compare
    // frame of a huge image waits for its visible tiles; no worker yet.
    pub(in crate::cxxqt_object) fn crop(&self, level: i32, rect: PsdRect) -> Option<PyramidLevel> {
        let level = usize::try_from(level).ok()?;
        let mut cache = self.cache.borrow_mut();
        if level >= cache.level_count() || rect.width() <= 0 || rect.height() <= 0 {
            return None;
        }
        let (lw, lh) = cache.level_size(level);
        if rect.right <= 0 || rect.bottom <= 0 || rect.left >= lw as i32 || rect.top >= lh as i32 {
            return None;
        }
        let (crop, missing) = cache.crop(TileSource::Composite, level, rect);
        if missing.is_empty() {
            return Some(crop);
        }
        let below = missing
            .iter()
            .map(|key| key.level as usize)
            .max()
            .unwrap_or(0);
        let mut local = cache.snapshot(below);
        let built = build_keys(
            &self.doc, None, false, None, None, false, &mut local, &missing,
        );
        for (key, data) in built {
            cache.insert(key, data);
        }
        Some(cache.crop(TileSource::Composite, level, rect).0)
    }
}

fn baseline(view: &PictureView) -> Option<&Baseline> {
    view.rust().compare_baseline.as_ref()
}

fn quick_compare_available(view: &PictureView) -> bool {
    baseline(view).is_some()
}

fn quick_compare_width(view: &PictureView) -> i32 {
    baseline(view).map_or(0, |b| b.doc.width as i32)
}

fn quick_compare_height(view: &PictureView) -> i32 {
    baseline(view).map_or(0, |b| b.doc.height as i32)
}

fn quick_compare_crop(view: &PictureView, level: i32, x: i32, y: i32, w: i32, h: i32) -> QImage {
    baseline_crop(view.rust(), level, x, y, w, h)
}

fn baseline_crop(rust: &PictureViewRust, level: i32, x: i32, y: i32, w: i32, h: i32) -> QImage {
    let rect = PsdRect {
        top: y,
        left: x,
        bottom: y.saturating_add(h),
        right: x.saturating_add(w),
    };
    rust.compare_baseline
        .as_ref()
        .and_then(|b| b.crop(level, rect))
        .filter(|crop| crop.width() > 0 && crop.height() > 0)
        .map_or_else(QImage::default, |crop| level_display_image(&crop))
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::history::History;
    use pictura_core::{BitDepth, ColorMode, LayerStack};

    fn solid_doc(w: u32, h: u32, rgb: (u8, u8, u8)) -> Document {
        let mut doc = Document::new(w, h, ColorMode::Rgb, BitDepth::Eight);
        let layer = super::super::super::tests::pixel_layer("base", w, h, rgb);
        doc.layers = LayerStack::from_layers(vec![layer]);
        doc
    }

    fn installed(doc: Document) -> PictureViewRust {
        let mut rust = PictureViewRust {
            gpu_compute: false,
            ..Default::default()
        };
        rust.replace_document(Some(doc), History::default(), Default::default(), None);
        rust
    }

    fn rect(w: i32, h: i32) -> PsdRect {
        PsdRect {
            top: 0,
            left: 0,
            bottom: h,
            right: w,
        }
    }

    fn paint_red_channel(rust: &mut PictureViewRust, value: u8) {
        let doc = rust.session.doc.as_mut().expect("document");
        for v in doc.layers[0].channels_mut()[0].data.as_mut_slice() {
            *v = value;
        }
    }

    #[test]
    fn quick_compare_baseline_shares_until_edit() {
        let mut rust = installed(solid_doc(16, 12, (10, 20, 30)));
        {
            let live = rust.session.doc.as_ref().expect("document");
            let base = rust.compare_baseline.as_ref().expect("baseline").document();
            let shares = live.layers[0].channels()[0]
                .data
                .shares(&base.layers[0].channels()[0].data);
            assert!(shares, "the baseline shares the opened layer's pixels");
        }
        paint_red_channel(&mut rust, 200);
        let base = rust.compare_baseline.as_ref().expect("baseline").document();
        assert!(
            base.layers[0].channels()[0]
                .data
                .as_slice()
                .iter()
                .all(|&v| v == 10),
            "an edit leaves the baseline's pixels"
        );
    }

    #[test]
    fn quick_compare_crop_is_opened_composite() {
        // Large enough for a second pyramid level.
        let mut rust = installed(solid_doc(600, 400, (10, 20, 30)));
        paint_red_channel(&mut rust, 200);
        let baseline = rust.compare_baseline.as_ref().expect("baseline");
        let crop = baseline.crop(0, rect(600, 400)).expect("crop");
        assert_eq!((crop.width(), crop.height()), (600, 400));
        assert!(
            crop.data()
                .as_chunks::<4>()
                .0
                .iter()
                .all(|px| *px == [10, 20, 30, 255]),
            "the crop shows the opened pixels"
        );
        let coarse = baseline.crop(1, rect(300, 200)).expect("level 1 crop");
        assert_eq!((coarse.width(), coarse.height()), (300, 200));
        assert!(coarse
            .data()
            .as_chunks::<4>()
            .0
            .iter()
            .all(|px| *px == [10, 20, 30, 255]));
    }

    #[test]
    fn quick_compare_crop_outside_baseline_is_null() {
        let rust = installed(solid_doc(16, 12, (10, 20, 30)));
        let baseline = rust.compare_baseline.as_ref().expect("baseline");
        let outside = PsdRect {
            top: 0,
            left: 16,
            bottom: 12,
            right: 32,
        };
        assert!(baseline.crop(0, outside).is_none());
        assert!(baseline.crop(-1, rect(4, 4)).is_none());
        assert!(baseline.crop(99, rect(4, 4)).is_none());
        let partial = PsdRect {
            top: 4,
            left: 8,
            bottom: 20,
            right: 24,
        };
        let crop = baseline.crop(0, partial).expect("a partial crop is kept");
        assert_eq!((crop.width(), crop.height()), (16, 16));
        assert_eq!(&crop.data()[..4], &[10, 20, 30, 255]);
    }

    #[test]
    fn quick_compare_baseline_follows_a_new_document() {
        let mut rust = installed(solid_doc(16, 12, (10, 20, 30)));
        rust.replace_document(
            Some(solid_doc(8, 8, (90, 90, 90))),
            History::default(),
            Default::default(),
            None,
        );
        let base = rust.compare_baseline.as_ref().expect("baseline").document();
        assert_eq!((base.width, base.height), (8, 8));
    }
}
