//! Image > Adjustments: destructive adjustments of the active pixel layer,
//! within the selection. A dialog edits a scratch adjustment block (the 4-byte
//! key then the payload, the encoding an adjustment layer stores) through the
//! same descriptor pages the Properties panel uses, previews it on the canvas
//! through the Filter menu's preview machinery (cancelled by
//! `filter_preview_cancel`), and applies it as one state named for the
//! adjustment. Invert, Desaturate, Equalize, and the Auto commands apply
//! directly. Free functions over a [`PictureView`] (their own bridge).
//!
//! [`PictureView`]: super::qobject::PictureView

mod gradient_map;
mod histogram;
pub(in crate::cxxqt_object) use histogram::HistogramJob;
use histogram::{histogram_set_delay_for_test, histogram_start, histogram_stats, histogram_take};
mod image_mode;
mod image_ops;
mod image_size;
pub(in crate::cxxqt_object) use image_size::image_size_fits_budget;
mod imp;
pub(in crate::cxxqt_object) mod jobs;
mod new_document;
mod threshold_histogram;

use super::hdr_conversion::convert_depth_method;
use super::image_hdr_toning::{hdr_toning_apply, hdr_toning_histogram, hdr_toning_preview};
use super::qobject::PictureView;
#[cfg(test)]
pub(in crate::cxxqt_object) use imp::adjustment_block_from_slots;
pub(in crate::cxxqt_object) use imp::adjustment_permitted;
pub(super) use imp::configured_direct;
use imp::*;

#[cxx_qt::bridge]
pub mod ffi {
    unsafe extern "C++" {
        include!("cxx-qt-lib/qstring.h");
        type QString = cxx_qt_lib::QString;
        include!("cxx-qt-lib/qstringlist.h");
        type QStringList = cxx_qt_lib::QStringList;
        include!("cxx-qt-lib/qimage.h");
        type QImage = cxx_qt_lib::QImage;
        include!("cxx-qt-lib/qlist.h");
        type QList_f64 = cxx_qt_lib::QList<f64>;

        include!("pictura_app/src/cxxqt_object.cxxqt.h");
        #[namespace = "pictura"]
        type PictureView = super::PictureView;
    }

    #[namespace = "pictura"]
    extern "Rust" {
        /// The block the `kind` dialog opens on (`"levels"`, `"curves"`, …; colours `0xRRGGBB` for Gradient Map), or empty for an unknown kind. `cmyk` selects the CMYK identity for a CMYK document.
        fn image_adjustment_default(
            kind: &QString,
            foreground: u32,
            background: u32,
            cmyk: bool,
        ) -> Vec<u8>;

        /// `block`'s descriptor page (the Properties panel's row format), or empty. `cmyk` reads the block as a CMYK document.
        fn image_adjustment_page(block: &[u8], cmyk: bool) -> QStringList;

        /// Threshold's opening edit target (empty path) or the source below its adjustment layer.
        fn image_adjustment_threshold_histogram(view: &PictureView, path: &QString) -> Vec<u32>;

        /// Start a histogram read and return its ticket; a newer start
        /// supersedes it. `source` is 0 Entire Image, 1 Selected Layer, 2
        /// Adjustment Composite. `uncached` reads level 0 at native depth.
        fn histogram_start(view: Pin<&mut PictureView>, source: i32, uncached: bool) -> u64;

        /// Empty while `ticket` is computing; `[0]` when it was superseded,
        /// cancelled, or went stale; otherwise `[levels, extras, pixels,
        /// cache_level, has_original]` then red, green, blue, luminosity, and
        /// each extra channel's `levels` counts. While an adjustment preview
        /// is active, `has_original` is 1 and the original channel planes
        /// follow the adjusted planes.
        fn histogram_take(view: Pin<&mut PictureView>, ticket: u64) -> Vec<u64>;

        /// `[mean, std_dev, median, pixels, count, percentile]` of one
        /// channel's bins on the 0–255 scale. Counts are divided by `scale`.
        /// `first < 0` is no pointer, `first == last` a level, else a range.
        fn histogram_stats(bins: &[u64], scale: f64, first: i32, last: i32) -> Vec<f64>;

        /// Hold the worker for `ms` before it starts, so a test can act mid-run.
        fn histogram_set_delay_for_test(view: Pin<&mut PictureView>, ms: i32);

        /// `block` with parameter `key` set to `value`, or empty when refused. `cmyk` reads the block as a CMYK document.
        fn image_adjustment_set(block: &[u8], key: &QString, value: f64, cmyk: bool) -> Vec<u8>;

        /// Sample a bounded square in the current composite. Transparent pixels
        /// contribute no color; 0 means there was no visible sample.
        fn image_adjust_sample(view: &PictureView, x: i32, y: i32, size: i32) -> u32;

        /// Bounded display crop at a pyramid level beyond the configured cache.
        fn image_adjust_clipping_source(
            view: &PictureView,
            level: i32,
            x: i32,
            y: i32,
            w: i32,
            h: i32,
        ) -> QImage;

        /// Color-based Vibrance recommendation for the active raster before preview, or zero when no boost is recommended.
        fn image_adjustment_vibrance_auto(view: &PictureView) -> i32;

        /// A Curves `block`'s `channel` points as `"x,y x,y …"`, or empty.
        fn image_adjustment_curve(block: &[u8], channel: i32) -> QString;

        /// A Curves `block` with `channel`'s points replaced, or empty when refused.
        fn image_adjustment_set_curve(block: &[u8], channel: i32, points: &QString) -> Vec<u8>;

        /// A Hue/Saturation `block`'s colour band for `range` (0 Reds … 5 Magentas) as four space-separated degree values, or empty.
        fn image_adjustment_hue_band(block: &[u8], range: i32) -> QString;

        /// A Hue/Saturation `block` with `range`'s colour band replaced, or empty when refused.
        fn image_adjustment_set_hue_band(
            block: &[u8],
            range: i32,
            begin_ramp: i32,
            begin_sustain: i32,
            end_sustain: i32,
            end_ramp: i32,
        ) -> Vec<u8>;

        /// Preview `block` on the active layer over the document rect `(x, y, w, h)` (the whole layer when `w` is not positive), re-applied from the pre-preview pixels; no history. False when refused.
        fn image_adjust_preview(
            view: Pin<&mut PictureView>,
            block: &[u8],
            x: i32,
            y: i32,
            w: i32,
            h: i32,
        ) -> bool;

        /// Apply `block` to the whole active layer as one `label` state (an open preview is replaced). False when refused.
        fn image_adjust_apply(view: Pin<&mut PictureView>, block: &[u8], label: &QString) -> bool;

        /// Apply a dialog-less command — `"invert"`, `"desaturate"`, `"equalize"`, `"auto-tone"`, `"auto-contrast"`, `"auto-color"` — as one state named as CS6 names it. False when refused.
        fn image_adjust_direct(view: Pin<&mut PictureView>, kind: &QString) -> bool;

        fn adjustment_document_takes(view: &PictureView, kind: &QString, layer: bool) -> bool;

        /// Whether the Image > Adjustments `kind` applies to a Smart Object as
        /// a Smart Filter (Shadows/Highlights).
        fn adjustment_smart_capable(kind: &QString) -> bool;

        /// The `kind` dialog's block for a stored Smart Filter step's slot `values`
        /// (`layer_smart_filter_params`), or empty when they do not decode.
        fn image_adjustment_from_slots(kind: &QString, values: &QList_f64) -> Vec<u8>;

        /// Convert a 32-bit document with the selected HDR Conversion method
        /// (0 Local Adaptation, 1 Equalize Histogram, 2 Exposure and Gamma,
        /// 3 Highlight Compression), recomposite, and record one
        /// `HDR Conversion` state. `curve` is Local Adaptation's Toning Curve
        /// (256 samples, or empty for none). False without a document or when
        /// refused.
        #[allow(clippy::too_many_arguments)]
        fn convert_depth_method(
            view: Pin<&mut PictureView>,
            bits: i32,
            method: i32,
            exposure_ev: f64,
            gamma: f64,
            radius: f64,
            strength: f64,
            local_gamma: f64,
            local_exposure: f64,
            detail: f64,
            shadow: f64,
            highlight: f64,
            vibrance: f64,
            saturation: f64,
            curve: &[f64],
        ) -> bool;

        /// The Toning Curve histogram of the active document as Local
        /// Adaptation reads it: `[min_ev, max_ev]` then 256 bins over that EV
        /// axis; empty without a document.
        fn hdr_toning_histogram(view: &PictureView) -> Vec<f64>;

        /// Preview HDR Toning's Local Adaptation (with `curve`, 256 Toning
        /// Curve samples or empty) on the active layer,
        /// re-applied from the pre-preview pixels; no history. The whole layer
        /// is previewed regardless of `(x, y, w, h)`, because the operator's
        /// global pivot makes a cropped section differ from the commit. False
        /// when refused.
        #[allow(clippy::too_many_arguments)]
        fn hdr_toning_preview(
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
            x: i32,
            y: i32,
            w: i32,
            h: i32,
        ) -> bool;

        /// Apply H DR Toning's Local Adaptation to the whole active layer as one
        /// `label` state (an open preview is replaced). False when refused.
        #[allow(clippy::too_many_arguments)]
        fn hdr_toning_apply(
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
        ) -> bool;
    }
}
