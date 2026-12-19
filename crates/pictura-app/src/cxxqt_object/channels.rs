//! The Channels panel's document queries and edits: the colour mode its rows
//! follow (the opened file's mode, which the working RGB / Gray data stands
//! in for), and the document's alpha channels (saved selections, named
//! "Alpha 1", "Alpha 2", … by position) — their thumbnails, New Channel, and
//! Delete Channel. Free functions over a [`PictureView`] (their own bridge).
//!
//! [`PictureView`]: super::qobject::PictureView

mod imp;

use super::qobject::PictureView;
pub(super) use super::quick_mask::{
    quick_mask_active, quick_mask_color, quick_mask_coverage, quick_mask_grayscale,
    quick_mask_opacity, quick_mask_selected_areas, quick_mask_set, quick_mask_set_grayscale,
    quick_mask_set_options, quick_mask_thumbnail,
};
pub(super) use imp::*;

#[cxx_qt::bridge]
pub mod ffi {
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
        fn quick_mask_active(view: &PictureView) -> bool;
        fn quick_mask_coverage(view: &PictureView, x: i32, y: i32) -> i32;
        fn quick_mask_set(view: Pin<&mut PictureView>, active: bool) -> bool;
        fn quick_mask_selected_areas(view: &PictureView) -> bool;
        fn quick_mask_color(view: &PictureView) -> u32;
        fn quick_mask_opacity(view: &PictureView) -> i32;
        fn quick_mask_set_options(
            view: Pin<&mut PictureView>,
            selected: bool,
            color: u32,
            opacity: i32,
        ) -> bool;
        fn quick_mask_grayscale(view: &PictureView) -> bool;
        fn quick_mask_set_grayscale(view: Pin<&mut PictureView>, gray: bool) -> bool;
        fn quick_mask_thumbnail(view: &PictureView, side: i32) -> QImage;

        /// The mode the Channels panel lists: `"rgb"`, `"grayscale"`, `"cmyk"`, `"lab"`, `"multichannel"`, `"indexed"`, `"bitmap"`, or `"duotone"` — the opened file's mode when it was converted for editing. Empty without a document.
        fn channels_mode(view: &PictureView) -> QString;
        fn channels_multichannel_plates(view: &PictureView) -> bool;

        /// Alpha channel `index` scaled to fit `max_side` (one byte a pixel, row-major), its size in `width` / `height`; empty for a bad index.
        fn channels_alpha_thumbnail(
            view: &PictureView,
            index: i32,
            max_side: i32,
            width: &mut i32,
            height: &mut i32,
        ) -> Vec<u8>;

        /// The document channel limit shared with the PSD codec.
        fn channels_max() -> i32;

        /// Whether the document has room for another extra channel (the 56-channel budget).
        fn channels_can_add(view: &PictureView) -> bool;

        /// Add an alpha channel, black (all masked) as CS6's New Channel makes it; one "New Channel" state. Returns its index, or -1 without a document or at the cap.
        fn channels_new_alpha(view: Pin<&mut PictureView>) -> i32;

        /// Add an alpha channel with its display options (name, colour indication, RGB colour, opacity) and make it the action edit target. Returns its index, or -1.
        #[allow(clippy::too_many_arguments)]
        fn channels_new_alpha_with_options(
            view: Pin<&mut PictureView>,
            name: &QString,
            selected_areas: bool,
            red: i32,
            green: i32,
            blue: i32,
            opacity: i32,
        ) -> i32;

        /// The extra channel the action edit target names, or -1 for the composite/layer target.
        fn channels_active_index(view: &PictureView) -> i32;

        /// Select the composite (`"rgb"`) or the named alpha channel as the action edit target. False when the channel is missing.
        fn channels_select(view: Pin<&mut PictureView>, name: &QString) -> bool;

        /// Duplicate the selected alpha channel as a new named alpha channel and select it; one "Duplicate Channel" state.
        fn channels_duplicate_active(view: Pin<&mut PictureView>, name: &QString) -> bool;

        /// Move the selected alpha channel's pixels by `(dx, dy)`; one "Transform Channel" state.
        fn channels_translate_active(view: Pin<&mut PictureView>, dx: i32, dy: i32) -> bool;

        /// Delete alpha channel `index`; one "Delete Channel" state. False for a bad index.
        fn channels_delete_alpha(view: Pin<&mut PictureView>, index: i32) -> bool;

        /// Load colour channel row `row` (0 = the composite) as the selection; `mask` is the visible RGB channels (bit 0 red, 1 green, 2 blue). `mode` is `new`, `add`, `subtract`, or `intersect`. False for a row outside the mode's colour rows.
        fn channels_load_color_selection(
            view: Pin<&mut PictureView>,
            row: i32,
            mask: i32,
            invert: bool,
            mode: &QString,
        ) -> bool;

        /// Display names for every extra channel, falling back to `Alpha N`.
        fn channels_alpha_names(view: &PictureView) -> QStringList;

        /// Display name for extra channel `index`, or empty for a bad index.
        fn channels_alpha_name(view: &PictureView, index: i32) -> QString;

        /// Whether extra channel `index` is `Selected Areas`; a missing entry and a spot channel are `Masked Areas`.
        fn channels_selected_areas(view: &PictureView, index: i32) -> bool;

        /// Whether extra channel `index` is a spot channel from the PSD DisplayInfo.
        fn channels_alpha_is_spot(view: &PictureView, index: i32) -> bool;

        /// Set extra channel `index` to `Selected Areas` when `selected`, else `Masked Areas`. The plane is complemented so the loaded selection is unchanged; one `Channel Options` state. False for a bad index, a spot channel, or no change.
        fn channels_set_sense(view: Pin<&mut PictureView>, index: i32, selected: bool) -> bool;

        /// The active layer's raster-mask channel name (`"<layer name> Mask"`), or
        /// empty when the active layer carries no raster mask.
        fn channels_active_mask_name(view: &PictureView) -> QString;

        /// The active layer's raster-mask coverage scaled to fit `max_side` (one
        /// byte a pixel, row-major), its size in `width` / `height`; empty without
        /// a mask. A disabled mask still shows its stored coverage.
        fn channels_active_mask_thumbnail(
            view: &PictureView,
            max_side: i32,
            width: &mut i32,
            height: &mut i32,
        ) -> Vec<u8>;
    }
}
