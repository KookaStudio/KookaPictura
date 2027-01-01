//! The Properties panel's adjustment editing: the page descriptor of the
//! adjustment layer at `path`, live parameter / curve / reset edits that
//! recomposite without a history state, and the commit that records one
//! "Modify … Layer" state per gesture. Free functions over a [`PictureView`]
//! (their own bridge, so the `PictureView` declaration list does not grow).
//!
//! [`PictureView`]: super::qobject::PictureView

mod imp;
mod readout;

use super::qobject::PictureView;
pub(super) use imp::*;
use readout::{adjustment_preview_active, adjustment_preview_argb, adjustment_preview_scene};

#[cxx_qt::bridge]
pub mod ffi {
    #[namespace = "pictura"]
    struct AutoCorrectionSettings {
        algorithm: i32,
        snap: bool,
        shadow_clip: f64,
        highlight_clip: f64,
        shadow: u32,
        midtone: u32,
        highlight: u32,
    }
    unsafe extern "C++" {
        include!("cxx-qt-lib/qimage.h");
        type QImage = cxx_qt_lib::QImage;
        include!("cxx-qt-lib/qstring.h");
        type QString = cxx_qt_lib::QString;
        include!("cxx-qt-lib/qstringlist.h");
        type QStringList = cxx_qt_lib::QStringList;

        include!("pictura_app/src/cxxqt_object.cxxqt.h");
        #[namespace = "pictura"]
        type PictureView = super::PictureView;
    }

    #[namespace = "pictura"]
    extern "Rust" {
        type AutoCorrectionSource;

        fn adjustment_auto_source(view: &PictureView, path: &QString) -> Box<AutoCorrectionSource>;
        fn adjustment_input_image(
            view: &PictureView,
            path: &QString,
            x: i32,
            y: i32,
            width: i32,
            height: i32,
        ) -> QImage;
        /// The one-pixel composite below the adjustment, or transparent if unavailable.
        fn adjustment_input_argb(view: &PictureView, path: &QString, x: i32, y: i32) -> u32;
        fn adjustment_input_histogram(source: &AutoCorrectionSource, channel: i32) -> Vec<u32>;
        fn adjustment_auto_block(
            source: &AutoCorrectionSource,
            opening: &[u8],
            settings: &AutoCorrectionSettings,
        ) -> Vec<u8>;
        fn image_auto_configured(
            view: Pin<&mut PictureView>,
            kind: &QString,
            settings: &AutoCorrectionSettings,
        ) -> bool;

        /// The Properties page for the adjustment layer at `path`, one tab-separated row each: `title`, optional `threshold-histogram` marker, `note`, `groups` (`|`-joined), `curves`, then a `slider` (key, label, group, value, default, min, max, decimals), `check` / `color` (key, label, group, value, default), or `choice` (… options `|`-joined) per control; group -1 shows in every group. Empty for anything else.
        fn adjustment_page(view: &PictureView, path: &QString) -> QStringList;

        /// The adjustment layer at `path`'s block (the 4-byte key then the payload), or empty for anything else.
        fn adjustment_block(view: &PictureView, path: &QString) -> Vec<u8>;

        /// Replace the adjustment layer at `path` with `block` and recomposite, without a history state. False when the block does not decode to the same kind.
        fn adjustment_set_block(view: Pin<&mut PictureView>, path: &QString, block: &[u8]) -> bool;

        /// Set parameter `key` of the adjustment at `path` and recomposite, without a history state. False when refused.
        fn adjustment_set(
            view: Pin<&mut PictureView>,
            path: &QString,
            key: &QString,
            value: f64,
        ) -> bool;

        /// A Curves layer's `channel` (0 composite, 1-3 red, green, blue) points as `"x,y x,y …"`, or empty.
        fn adjustment_curve(view: &PictureView, path: &QString, channel: i32) -> QString;

        /// Replace a Curves layer's `channel` points (`"x,y x,y …"`) and recomposite, without a history state.
        fn adjustment_set_curve(
            view: Pin<&mut PictureView>,
            path: &QString,
            channel: i32,
            points: &QString,
        ) -> bool;

        /// Every parameter of the adjustment at `path` back to its default, without a history state.
        fn adjustment_reset(view: Pin<&mut PictureView>, path: &QString) -> bool;

        /// Record the edits since the last state as one "Modify `title` Layer" state.
        fn adjustment_commit(view: Pin<&mut PictureView>, title: &QString);

        /// Abandon a live adjustment preview and restore the pre-gesture display.
        fn adjustment_cancel(view: Pin<&mut PictureView>);

        /// Whether an Image > Adjustments dialog is previewing or a Properties adjustment edit is live.
        fn adjustment_preview_active(view: &PictureView) -> bool;

        /// The mean of the picture's `size`×`size` box centred on `(x, y)` before and after the live adjustment, as two ARGB values; empty without one or outside the document.
        fn adjustment_preview_argb(view: &PictureView, x: i32, y: i32, size: i32) -> Vec<u32>;

        /// As `adjustment_preview_argb` in 32-bit scene values: RGBA before, then RGBA after. Also empty when the document has no scene values.
        fn adjustment_preview_scene(view: &PictureView, x: i32, y: i32, size: i32) -> Vec<f64>;

        /// Create an adjustment layer of `kind` with the New Layer dialog's
        /// options, as `add_adjustment` does otherwise. An empty `name` keeps
        /// the kind's layer name; `color` is the label byte (0-7); `opacity` is
        /// 0-255. A non-empty `block` replaces the kind's default adjustment
        /// block when it decodes to the same kind. One history state; false
        /// when refused.
        #[allow(clippy::too_many_arguments)]
        fn add_adjustment_layer(
            view: Pin<&mut PictureView>,
            kind: &QString,
            name: &QString,
            color: i32,
            blend_key: &QString,
            opacity: i32,
            clipping: bool,
            block: &[u8],
        ) -> bool;
    }
}
