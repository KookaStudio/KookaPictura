//! The Photoshop PDF bridge (`interop/pdf-export`): save the document through
//! `pictura_codec::pdf` with JPEG encoded at the Qt boundary, reopen a
//! Pictura Photoshop PDF from its embedded PSD, and the option, preset, and
//! `.joboptions` helpers the Save Adobe PDF dialog edits through. Options
//! travel as canonical `.joboptions` text (design D3). Free functions over a
//! [`PictureView`] (their own bridge, so the `PictureView` list does not grow).
//!
//! [`PictureView`]: super::qobject::PictureView

mod imp;
pub(super) mod import;
pub(super) mod vector_geometry;

use super::pdf_presentation_bridge::*;
use super::qobject::PictureView;
pub use imp::*;

#[cxx_qt::bridge]
pub mod ffi {
    unsafe extern "C++" {
        include!("cxx-qt-lib/qstring.h");
        type QString = cxx_qt_lib::QString;
        include!("cxx-qt-lib/qstringlist.h");
        type QStringList = cxx_qt_lib::QStringList;

        include!("encode_image.h");
        /// Encode interleaved 8-bit samples (1 gray, 3 RGB, 4 CMYK) as a JPEG at `quality` 0–100; empty on failure.
        fn encode_jpeg(
            samples: &[u8],
            width: i32,
            height: i32,
            components: i32,
            quality: i32,
        ) -> Vec<u8>;

        include!("pictura_app/src/cxxqt_object.cxxqt.h");
        #[namespace = "pictura"]
        type PictureView = super::PictureView;
    }

    #[namespace = "pictura"]
    struct PdfPresentationConfig {
        slideshow: bool,
        advance_seconds: i32,
        transition: i32,
    }

    #[namespace = "pictura"]
    extern "Rust" {
        type PdfPresentationBridge;
        fn pdf_presentation_start(
            path: &QString,
            paths: &QStringList,
            protected_paths: &QStringList,
            context: &PictureView,
            config: &PdfPresentationConfig,
        ) -> Box<PdfPresentationBridge>;
        fn pdf_presentation_running(job: &PdfPresentationBridge) -> bool;
        fn pdf_presentation_progress(job: &PdfPresentationBridge) -> u32;
        fn pdf_presentation_current(job: &PdfPresentationBridge) -> i32;
        fn pdf_presentation_source_request(job: &mut PdfPresentationBridge) -> i32;
        fn pdf_presentation_pending_index(job: &PdfPresentationBridge) -> i32;
        fn pdf_presentation_estimate_open(
            job: &mut PdfPresentationBridge,
            view: &PictureView,
        ) -> bool;
        fn pdf_presentation_answer_admission(
            job: &mut PdfPresentationBridge,
            admitted: bool,
        ) -> bool;
        fn pdf_presentation_load_open(job: &mut PdfPresentationBridge, view: &PictureView) -> bool;
        fn pdf_presentation_refuse_source(job: &mut PdfPresentationBridge) -> bool;
        fn pdf_presentation_cancel(job: &PdfPresentationBridge);
        fn pdf_presentation_finish(job: &mut PdfPresentationBridge) -> bool;
        fn pdf_presentation_error(job: &PdfPresentationBridge) -> QString;
        /// Write the document to `path` as a Photoshop PDF with the canonical `options` text; on success record the path, clear the modified state, and remember the options. Returns an empty string on success, else the reason.
        fn pdf_save(view: Pin<&mut PictureView>, path: &QString, options: &QString) -> QString;

        /// Write a PDF copy at `path` without recording the path or clearing the modified state.
        fn pdf_save_copy(view: Pin<&mut PictureView>, path: &QString, options: &QString)
            -> QString;

        /// The font family of every type layer, one per line, for the shell to register before a save sets them as live text.
        fn pdf_type_fonts(view: &PictureView) -> QString;

        /// The options this document was last saved to PDF with; empty when never.
        fn pdf_view_options(view: &PictureView) -> QString;

        /// Whether the document's source depth is 16-bit, so the PDF dialog can
        /// gate JPEG 2000 without guessing from the 16→8 option.
        fn pdf_document_is_16bit(view: &PictureView) -> bool;

        /// The document's spot-channel count, so the dialog can enable Spot Colors only when it can carry them.
        fn pdf_spot_channel_count(view: &PictureView) -> i32;

        /// Whether the document's source mode is 8-bit continuous tone (not Bitmap or Indexed).
        fn pdf_document_is_continuous_tone(view: &PictureView) -> bool;

        /// Whether the document's source mode is Bitmap.
        fn pdf_document_is_bitmap(view: &PictureView) -> bool;

        /// Open a Photoshop PDF with its layers (Pictura's embedded PSD, or Photoshop's own editing data rebuilt into a PSD) into the view, decrypting it with `password` (empty: the password this view last opened it with, else none). `ok`; else, the view unchanged, `none` (no editing data: import it), `password` (needs one), or `wrongpassword`.
        fn pdf_open(view: Pin<&mut PictureView>, path: &QString, password: &QString) -> QString;

        /// `[Photoshop Default]` as canonical options text.
        fn pdf_default_options() -> QString;

        /// One field of `options` as text (enums as their list index); empty for an unknown field.
        fn pdf_option(options: &QString, field: &QString) -> QString;

        /// `options` with `field` set to `value` and the gating re-applied; unchanged on refusal.
        fn pdf_set_option(options: &QString, field: &QString, value: &QString) -> QString;

        /// Whether the standard or compatibility level forces `field`.
        fn pdf_option_locked(options: &QString, field: &QString) -> bool;

        /// The Summary page text: one setting or warning per line.
        fn pdf_summary(options: &QString) -> QString;

        /// The built-in preset names, one per line.
        fn pdf_builtin_presets() -> QString;

        /// A built-in preset as canonical options text; empty for an unknown name.
        fn pdf_builtin_preset(name: &QString) -> QString;

        /// Parse a `.joboptions` file into canonical options text; empty when it holds no parameters.
        fn pdf_parse_joboptions(text: &QString) -> QString;

        /// The `.joboptions` text a preset file stores (no Save options, no Security).
        fn pdf_preset_text(options: &QString) -> QString;

        /// Whether two option texts agree on every preset setting.
        fn pdf_same_preset(a: &QString, b: &QString) -> bool;
    }
}
