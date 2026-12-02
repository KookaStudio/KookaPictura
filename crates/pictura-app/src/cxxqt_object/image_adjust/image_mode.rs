//! Image ▸ Mode: the color-mode and bit-depth conversions, the Indexed Color
//! dialog's live preview, and the menu's enabled/checked state. Free functions
//! over a [`PictureView`] (their own bridge). Ported from photorust's
//! `setColorMode` / `convertToIndexed` / `setBitDepth` bridge.
//!
//! Every conversion records one `Convert Mode` state (inferred CS6 label).
//!
//! [`PictureView`]: super::super::qobject::PictureView

mod duotone;
mod imp;

use super::super::qobject::PictureView;
use duotone::*;
pub(crate) use imp::*;

#[cxx_qt::bridge]
pub mod ffi {
    unsafe extern "C++" {
        include!("cxx-qt-lib/qstring.h");
        type QString = cxx_qt_lib::QString;

        include!("cxx-qt-lib/qbytearray.h");
        type QByteArray = cxx_qt_lib::QByteArray;

        include!("pictura_app/src/cxxqt_object.cxxqt.h");
        #[namespace = "pictura"]
        type PictureView = super::PictureView;
    }

    /// The active document as the menu enablement matrix reads it: the mode
    /// and depth as the catalogue's enablement bits (0 without a document).
    #[namespace = "pictura"]
    struct EnablementState {
        mode: u8,
        depth: u8,
        selection: bool,
        layers: i32,
    }

    #[namespace = "pictura"]
    extern "Rust" {
        /// The menu enablement matrix's snapshot of `view`, read once per
        /// menu refresh.
        fn enablement_state(view: &PictureView) -> EnablementState;

        /// The document's mode as the user sees it (`bitmap`, `grayscale`,
        /// `duotone`, `indexed`, `rgb`, `cmyk`, `lab`, `multichannel`); empty
        /// without a document.
        fn image_mode(view: &PictureView) -> QString;

        /// Metadata and transparency a raw JPEG 2000 codestream cannot carry.
        fn jpeg2000_raw_loss_flags(view: &PictureView) -> u8;

        /// The document's bits per channel as the user sees it (1 for Bitmap);
        /// 0 without a document.
        fn image_depth_bits(view: &PictureView) -> i32;

        /// The document's resolution for the Properties panel, e.g. `"72
        /// pixels/inch"`; empty without a document.
        fn image_resolution(view: &PictureView) -> QString;

        /// Whether Image ▸ Mode ▸ `mode` is available (an `image_mode` name).
        fn image_mode_available(view: &PictureView, mode: &QString) -> bool;

        fn duotone_options_available(view: &PictureView) -> bool;
        fn duotone_default_settings(plates: i32) -> QString;
        fn duotone_document_settings(view: &PictureView) -> QString;
        fn duotone_decode_preset(bytes: &QByteArray) -> QString;
        fn duotone_encode_preset(settings: &QString) -> QByteArray;
        fn preview_duotone_options(view: Pin<&mut PictureView>, settings: &QString) -> bool;
        fn commit_duotone_options(view: Pin<&mut PictureView>, bytes: &QByteArray) -> bool;

        /// Whether Image ▸ Mode ▸ `bits` Bits/Channel is available.
        fn image_depth_available(view: &PictureView, bits: i32) -> bool;

        /// Convert to `grayscale`, `rgb`, `cmyk`, or `lab`. One "Convert Mode"
        /// state; false (nothing recorded) when the conversion is refused.
        fn convert_image_mode(view: Pin<&mut PictureView>, mode: &QString) -> bool;

        /// Convert between 8, 16, and 32 bits per channel (a 32-bit source
        /// goes through `convert_depth`'s HDR toning instead). One "Convert
        /// Mode" state; false when refused.
        fn convert_image_depth(view: Pin<&mut PictureView>, bits: i32) -> bool;

        /// Whether the image has at most 256 colors (the Exact palette).
        fn indexed_exact_available(view: &PictureView) -> bool;

        /// Image ▸ Mode ▸ Indexed Color. `palette`: 0 Exact, 1 Web, 2 Local
        /// (Perceptual), 3 Local (Selective), 4 Local (Adaptive); `dither`: 0
        /// None, 1 Diffusion, 2 Pattern, 3 Noise; `amount` 0–100. Flattens.
        /// Ends any preview; one "Convert Mode" state; false when refused.
        fn convert_to_indexed(
            view: Pin<&mut PictureView>,
            palette: i32,
            colors: i32,
            dither: i32,
            amount: i32,
        ) -> bool;

        /// Show the Indexed Color conversion on the canvas without recording
        /// history; each call converts the pre-preview document again.
        fn preview_indexed(
            view: Pin<&mut PictureView>,
            palette: i32,
            colors: i32,
            dither: i32,
            amount: i32,
        ) -> bool;

        fn indexed_exact_available_with_options(
            view: &PictureView,
            transparency: bool,
            forced_rgb: &QByteArray,
        ) -> bool;

        fn convert_to_indexed_with_options(
            view: Pin<&mut PictureView>,
            palette: i32,
            colors: i32,
            dither: i32,
            amount: i32,
            transparency: bool,
            forced_rgb: &QByteArray,
        ) -> bool;

        fn preview_indexed_with_options(
            view: Pin<&mut PictureView>,
            palette: i32,
            colors: i32,
            dither: i32,
            amount: i32,
            transparency: bool,
            forced_rgb: &QByteArray,
        ) -> bool;

        // Color Table uses tightly packed RGBA entries with at most one clear entry.
        fn indexed_color_table(view: &PictureView) -> QByteArray;
        fn indexed_color_table_minimum(view: &PictureView) -> i32;
        fn apply_indexed_color_table(view: Pin<&mut PictureView>, rgba: &QByteArray) -> bool;
        fn decode_indexed_act(bytes: &QByteArray) -> QByteArray;
        fn encode_indexed_act(rgba: &QByteArray) -> QByteArray;

        /// Show the GIF save preview: quantize the writer's 8-bit sRGB snapshot
        /// with the same palette settings the GIF encoder will use. Each call
        /// starts from the pre-preview document.
        fn preview_gif_indexed(
            view: Pin<&mut PictureView>,
            palette: i32,
            colors: i32,
            dither: i32,
            amount: i32,
        ) -> bool;

        /// Restore the document from before `preview_indexed`; false when no
        /// preview is shown.
        fn cancel_mode_preview(view: Pin<&mut PictureView>) -> bool;

        /// Image ▸ Mode ▸ Bitmap from 8-bit Grayscale. `method`: 0 50%
        /// Threshold, 1 Pattern Dither, 2 Diffusion Dither. Flattens to a flat
        /// image; one "Convert Mode" state; false when refused.
        fn convert_to_bitmap(view: Pin<&mut PictureView>, method: i32) -> bool;

        /// A physical halftone screen at the unchanged document resolution.
        fn convert_to_bitmap_halftone(
            view: Pin<&mut PictureView>,
            frequency: f64,
            per_cm: bool,
            angle: f64,
            shape: i32,
        ) -> bool;

        /// Screen through an embedded or built-in pattern, or through the
        /// recorded native snapshot of an imported preset.
        fn convert_to_bitmap_pattern(
            view: Pin<&mut PictureView>,
            pattern_id: &QString,
            native: &QByteArray,
        ) -> bool;
    }
}
