//! Image > Adjustments > Variations (#1859): the dialog's thumbnail-grid
//! preview, destructive apply, and thumbnail renderer. The approximation
//! kernel lives in `pictura_adjust::variations`; free functions over a
//! [`PictureView`] (their own bridge), like Replace Color and Match Color.
//!
//! [`PictureView`]: super::qobject::PictureView

mod imp;

use super::qobject::PictureView;
use imp::*;

#[cxx_qt::bridge]
pub mod ffi {
    unsafe extern "C++" {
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
        /// Preview Variations on the active layer over the document rect
        /// `(x, y, w, h)` (the whole layer when `w` is not positive),
        /// re-applied from the pre-preview pixels; no history. `values` is the
        /// 13-double band/saturation vector. False when refused.
        fn image_variations_preview(
            view: Pin<&mut PictureView>,
            values: &QList_f64,
            x: i32,
            y: i32,
            w: i32,
            h: i32,
        ) -> bool;

        /// Apply Variations to the whole active layer inside the selection as
        /// one "Variations" state (an open preview is replaced). False when
        /// refused.
        fn image_variations_apply(view: Pin<&mut PictureView>, values: &QList_f64) -> bool;

        /// Render the current picture at a preview level with `values` applied,
        /// as a thumbnail. With `show_clipping`, newly clipped pixels are marked
        /// red (highlight) or blue (shadow).
        fn image_variations_thumbnail(
            view: &PictureView,
            values: &QList_f64,
            size: i32,
            show_clipping: bool,
        ) -> QImage;
    }
}
