//! Colour Settings and picker services. Free functions over a `PictureView`
//! (their own bridge) so the central qobject declaration list stays under its
//! size cap.

mod books;
mod bridge;
mod gray_profiles;
mod imp;
mod profiles;
mod settings_file;

pub use books::*;
pub use bridge::*;
pub use gray_profiles::*;

use super::hdr_preview::{
    hdr_canvas_image, hdr_preview_options, hdr_scene_mean, hdr_scene_pixel, hdr_swatch_argb,
    set_hdr_preview_options,
};
use super::qobject::PictureView;
use super::tiles::quick_compare::{
    quick_compare_available, quick_compare_crop, quick_compare_height, quick_compare_width,
};
pub use imp::*;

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
    struct ColorProfileRow {
        id: QString,
        name: QString,
        installed: bool,
        /// 0 RGB, 1 CMYK, 2 Gray, 3 Spot.
        space: i32,
    }

    #[namespace = "pictura"]
    struct ColorSettingsCsf {
        rgb_profile: QString,
        cmyk_profile: QString,
        gray_profile: QString,
        spot_profile: QString,
        rgb_policy: i32,
        cmyk_policy: i32,
        gray_policy: i32,
        render_intent: i32,
        bpc: bool,
        dither: bool,
        ask_mismatch_open: bool,
        ask_missing_open: bool,
        text_gamma_enabled: bool,
        text_gamma: f64,
        error: QString,
        unsupported: QStringList,
    }

    #[namespace = "pictura"]
    struct ColorBookRow {
        id: i32,
        name: QString,
        description: QString,
        entry_count: i32,
        spot: bool,
    }

    #[namespace = "pictura"]
    struct ColorBookEntry {
        ink_number: QString,
        name: QString,
        /// 0x00RRGGBB after converting the book's Lab value to sRGB.
        rgb: u32,
    }

    #[namespace = "pictura"]
    struct ColorBookLoadResult {
        index: i32,
        error: QString,
    }

    #[namespace = "pictura"]
    extern "Rust" {
        /// The loaded color books: the bundled independently authored samples
        /// first, then imported `.acb` books.
        fn color_books() -> Vec<ColorBookRow>;

        /// The entries of book `index`, in file order; empty out of range.
        fn color_book_entries(index: i32) -> Vec<ColorBookEntry>;

        /// The entry in book `index` nearest to sRGB `(r, g, b)`, or -1.
        fn color_book_nearest(index: i32, r: i32, g: i32, b: i32) -> i32;

        /// Import an Adobe Color Book `.acb` file into the registry. An
        /// identical book with the same title replaces the existing one in
        /// place; a different book with that title gets a numeric suffix.
        fn color_book_load(path: &QString) -> ColorBookLoadResult;

        /// Test seam: remove every color book from the registry.
        fn color_book_clear_for_test();

        /// Test seam: restore the bundled color books.
        fn color_book_restore_for_test();

        /// The working-profile choices for a space: 0 RGB, 1 CMYK, 2 Gray,
        /// 3 Spot; `-1` returns every space. Installed profiles appear when
        /// `include_installed` is true.
        fn color_profile_choices(space: i32, include_installed: bool) -> Vec<ColorProfileRow>;

        /// The display name of a built-in or file profile id, or empty.
        fn color_profile_name(id: &QString) -> QString;

        /// Write the dialog's values as a `.csf`; empty on success, else error.
        fn color_settings_csf_save(path: &QString, values: &ColorSettingsCsf) -> QString;

        /// Read a `.csf` into Color Settings values; `error` is set on failure.
        fn color_settings_csf_load(path: &QString) -> ColorSettingsCsf;

        /// Store the working-profile selections and Gray policy on the view.
        fn set_color_settings_profiles(
            view: Pin<&mut PictureView>,
            cmyk_policy: i32,
            gray_policy: i32,
            working_cmyk: &QString,
            working_gray: &QString,
            working_spot: &QString,
            intent: i32,
            bpc: bool,
            dither: bool,
            ask_mismatch: bool,
            ask_missing: bool,
        );
        fn gray_policy(view: &PictureView) -> i32;

        /// The descriptions of the working Gray and Spot profiles registered
        /// with the codec for display and ink previews, `[gray, spot]`; empty
        /// strings when none is registered.
        fn registered_working_spaces() -> QStringList;
        fn hdr_preview_options(view: &PictureView) -> Vec<f64>;
        fn set_hdr_preview_options(
            view: Pin<&mut PictureView>,
            method: i32,
            exposure: f64,
            gamma: f64,
            mode: i32,
        ) -> bool;
        fn hdr_scene_pixel(view: &PictureView, x: i32, y: i32) -> Vec<f64>;
        /// The mean scene-linear RGBA of the `size`×`size` box centred on `(x, y)`; empty without scene values there.
        fn hdr_scene_mean(view: &PictureView, x: i32, y: i32, size: i32) -> Vec<f64>;
        fn hdr_canvas_image(
            view: &PictureView,
            level: i32,
            x: i32,
            y: i32,
            w: i32,
            h: i32,
            offset: i32,
        ) -> QImage;
        fn hdr_swatch_argb(method: i32, exposure: f64, gamma: f64, r: f64, g: f64, b: f64) -> u32;

        /// Quick Compare (#1515): whether the view holds a baseline to compare
        /// against, and its size in pixels (0 without one).
        fn quick_compare_available(view: &PictureView) -> bool;
        fn quick_compare_width(view: &PictureView) -> i32;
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

        /// Store the Color Settings values on the view. Codes follow the
        /// session schema: policy 0/1/2, intent 0/1/2/3, working CMYK 0.
        fn set_color_settings(
            view: Pin<&mut PictureView>,
            cmyk_policy: i32,
            working_cmyk: i32,
            intent: i32,
            bpc: bool,
            dither: bool,
            ask_mismatch: bool,
            ask_missing: bool,
        );
        fn cmyk_policy(view: &PictureView) -> i32;
        fn render_intent(view: &PictureView) -> i32;
        fn black_point_compensation(view: &PictureView) -> bool;
        fn use_dither(view: &PictureView) -> bool;
        fn ask_mismatch_open(view: &PictureView) -> bool;
        fn ask_missing_open(view: &PictureView) -> bool;
        fn set_picker_choice(view: Pin<&mut PictureView>, choice: i32);
        fn picker_choice(view: &PictureView) -> i32;

        /// Convert the active RGB document to a built-in destination with
        /// explicit options and optional flattening; one history state.
        fn convert_profile_with_options(
            view: Pin<&mut PictureView>,
            profile_index: i32,
            intent: i32,
            bpc: bool,
            dither: bool,
            flatten: bool,
        ) -> bool;

        /// Preview the same conversion without history.
        fn preview_convert_profile(
            view: Pin<&mut PictureView>,
            profile_index: i32,
            intent: i32,
            bpc: bool,
            dither: bool,
            flatten: bool,
        ) -> bool;

        /// Restore the pre-preview document.
        fn cancel_convert_preview(view: Pin<&mut PictureView>) -> bool;

        /// Assign Profile for a Grayscale document by profile-catalogue id;
        /// an empty id is Don't Color Manage. One history state.
        fn assign_profile_id(view: Pin<&mut PictureView>, id: &QString) -> bool;

        /// Convert to Profile for a Grayscale document to a Gray profile by
        /// catalogue id, with options and optional flattening; one state.
        fn convert_profile_id_with_options(
            view: Pin<&mut PictureView>,
            id: &QString,
            intent: i32,
            bpc: bool,
            dither: bool,
            flatten: bool,
        ) -> bool;

        /// Preview the same Grayscale conversion without history.
        fn preview_convert_profile_id(
            view: Pin<&mut PictureView>,
            id: &QString,
            intent: i32,
            bpc: bool,
            dither: bool,
            flatten: bool,
        ) -> bool;

        /// The working-CMYK projection of an sRGB colour as C,M,Y,K percentages.
        fn picker_cmyk(r: i32, g: i32, b: i32) -> Vec<i32>;

        /// The sRGB colour for C,M,Y,K percentages, as `0x00RRGGBB`.
        fn picker_rgb(c: i32, m: i32, y: i32, k: i32) -> u32;

        /// Whether the sRGB colour is outside the working-CMYK gamut.
        fn picker_in_gamut(r: i32, g: i32, b: i32) -> bool;

        /// The closest printable sRGB colour, as `0x00RRGGBB`.
        fn picker_closest_rgb(r: i32, g: i32, b: i32) -> u32;

        /// Probe a PSD/PSB or raster file's embedded profile. Returns
        /// `[kind, description]`, kind `missing` / `malformed` / `srgb` /
        /// `mismatch`.
        fn probe_file_profile(path: &QString) -> QStringList;

        /// The document's working-profile description, or `sRGB IEC61966-2.1`.
        fn document_profile_name(view: &PictureView) -> QString;

        /// The saved Embed Color Profile choice: -1 unset, 0 off, 1 on.
        fn save_embed_profile(view: &PictureView) -> i32;

        /// Remember the Save As Embed Color Profile choice for this document.
        fn set_save_embed_profile(view: Pin<&mut PictureView>, on: bool);

        /// Whether native saves of this document write a thumbnail: -1 unset
        /// (as the file had it), 0 off, 1 on.
        fn save_image_preview(view: &PictureView) -> i32;

        /// Choose whether native saves of this document write a thumbnail.
        fn set_save_image_preview(view: Pin<&mut PictureView>, on: bool);

        /// The default Embed Color Profile choice for `native` (PSD/PSB).
        fn default_save_embed_profile(view: &PictureView, native: bool) -> bool;

        fn pcx_requires_white_matte(view: Pin<&mut PictureView>) -> bool;

        /// Whether an RGB document has more than 256 colors for IFF output.
        fn iff_requires_quantization(view: Pin<&mut PictureView>) -> bool;

        /// A built-in profile's ICC bytes: 0 sRGB, 1 Adobe RGB, 2 ProPhoto RGB.
        fn builtin_profile_icc(index: i32) -> Vec<u8>;

        /// Override the incoming policy for the next open only (0/1/2).
        fn set_open_policy_override(view: Pin<&mut PictureView>, code: i32);
    }
}
