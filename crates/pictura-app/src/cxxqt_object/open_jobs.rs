//! Document opens off the GUI thread (#729).
//!
//! The open entry points used to read, decode, composite, and capture history on
//! the GUI thread. This module splits each open into a pure half that runs on a
//! worker and an apply half that runs on the GUI thread when the worker queues
//! its result. The worker never touches the view; cancellation is the view's
//! flag (checked in the queued closure) or the view's destruction (the queue
//! fails).
//!
//! The synchronous `open` / `open_image` / `open_as_smart_object` / `pdf_open`
//! and the import bridges share the decode helpers, so Revert, Edit Contents,
//! the self-test, and the existing tests keep their behaviour.

pub(super) mod compatibility;
mod hdr_merge;
mod imp;
mod picture_package;
mod picture_package_layout;
mod raw_open;
use raw_open::{image_processor_raw_preview_start, image_processor_raw_validate};
pub(in crate::cxxqt_object) use raw_open::{load_bounded_processor_raw, BoundedRawSource};

use super::contact_sheet_bridge::*;
use super::pdf_export::import::ffi::ImportTarget;
use super::qobject::PictureView;
pub use super::stack_files::load_files_into_stack;
pub use compatibility::{
    compatibility_preview_available, compatibility_reason, native_save_warning,
    save_compatibility_copy,
};
pub use hdr_merge::*;
pub use imp::*;
use picture_package::*;
pub(super) use raw_open::PendingRaw;
pub use raw_open::{
    open_raw_develop_start, open_raw_smart_object_start, open_raw_start, raw_as_shot_temperature,
    raw_as_shot_tint, raw_can_export_settings, raw_dng_default_path, raw_has_saved_edits,
    raw_preset_from_xmp, raw_preset_to_xmp, raw_preview, raw_preview_cancel,
    raw_preview_detail_crop, raw_preview_detail_new, raw_preview_dimensions, raw_preview_display,
    raw_preview_display_crop, raw_preview_histogram, raw_preview_image, raw_preview_ready,
    raw_preview_size, raw_preview_submit, raw_preview_tile_size, raw_preview_tile_submit,
    raw_save_dng_cancel, raw_save_dng_finish, raw_save_dng_progress, raw_save_dng_running,
    raw_save_dng_start, raw_save_rendered_start, raw_save_settings, raw_seed_settings,
    raw_set_workflow, raw_smart_object_preview_start, raw_smart_object_suffix, raw_sniff_path,
    raw_source_is_dng, raw_start_settings_update, RawPreviewDetail,
};

#[cxx_qt::bridge]
pub mod ffi {
    #[namespace = "pictura"]
    struct ContactSheetConfig {
        width: u32,
        height: u32,
        ppi: f64,
        columns: u32,
        rows: u32,
        horizontal_gap: f64,
        vertical_gap: f64,
        caption_height: f64,
        down_first: bool,
        rotate: bool,
        captions: bool,
        font: String,
        font_size: f64,
        mode: i32,
        flatten: bool,
    }

    #[namespace = "pictura"]
    struct PackageConfig {
        layout: String,
        source: String,
        folder: String,
        label_text: String,
        font: String,
        ppi: u32,
        font_size: u32,
        label_mode: u8,
        mode: u8,
        rotate: bool,
        flatten: bool,
    }

    #[namespace = "pictura"]
    struct PackageLayoutInfo {
        name: String,
        text: String,
        width: u32,
        height: u32,
        regions: Vec<u32>,
        error: String,
    }

    unsafe extern "C++" {
        include!("cxx-qt-lib/qstring.h");
        type QString = cxx_qt_lib::QString;

        include!("cxx-qt-lib/qimage.h");
        type QImage = cxx_qt_lib::QImage;

        include!("cxx-qt-lib/qstringlist.h");
        type QStringList = cxx_qt_lib::QStringList;

        include!("pictura_app/src/cxxqt_object.cxxqt.h");
        #[namespace = "pictura"]
        type PictureView = super::PictureView;

        include!("pictura_app/src/cxxqt_object/pdf_export/import.cxxqt.h");
        #[namespace = "pictura"]
        type ImportTarget = super::ImportTarget;
    }

    #[namespace = "pictura"]
    extern "Rust" {
        type ContactSheetBridge;
        fn contact_sheet_start(
            view: &PictureView,
            paths: &QStringList,
            config: &ContactSheetConfig,
        ) -> Box<ContactSheetBridge>;
        fn contact_sheet_running(job: &ContactSheetBridge) -> bool;
        fn contact_sheet_progress(job: &ContactSheetBridge) -> u32;
        fn contact_sheet_admission_request(job: &ContactSheetBridge) -> i32;
        fn contact_sheet_answer_admission(job: &ContactSheetBridge, admitted: bool) -> bool;
        fn contact_sheet_cancel(job: &ContactSheetBridge);
        fn contact_sheet_finish(job: &mut ContactSheetBridge) -> bool;
        fn contact_sheet_error(job: &ContactSheetBridge) -> QString;
        fn contact_sheet_page_count(job: &ContactSheetBridge) -> u32;
        fn contact_sheet_install(
            job: &mut ContactSheetBridge,
            index: u32,
            view: Pin<&mut PictureView>,
        ) -> bool;

        type PackageJob;
        fn package_builtin_layout(index: u8) -> PackageLayoutInfo;
        fn package_check_layout(text: &QString) -> PackageLayoutInfo;
        fn package_load_layout(path: &QString) -> PackageLayoutInfo;
        fn package_start(
            view: &PictureView,
            config: &PackageConfig,
            assigned: &QStringList,
        ) -> Box<PackageJob>;
        fn package_running(job: &PackageJob) -> bool;
        fn package_cancel(job: &PackageJob);
        fn package_cancelled(job: &PackageJob) -> bool;
        fn package_progress(job: &PackageJob) -> u32;
        fn package_finish(job: &mut PackageJob) -> QString;
        fn package_page_count(job: &PackageJob) -> u32;
        fn package_install(job: &mut PackageJob, index: u32, view: Pin<&mut PictureView>) -> bool;

        type HdrBracket;
        type HdrResult;
        type RawPreviewDetail;

        fn hdr_bracket_open(paths: &QStringList) -> Box<HdrBracket>;
        fn hdr_bracket_error(bracket: &HdrBracket) -> QString;
        fn hdr_bracket_exposures(bracket: &HdrBracket) -> Vec<f64>;
        fn hdr_bracket_base(exposures: &[f64]) -> i32;
        fn hdr_bracket_thumbnail(bracket: &HdrBracket, index: u32) -> QImage;
        fn hdr_bracket_merge(
            bracket: &HdrBracket,
            ev100: &[f64],
            included: &[u32],
            align: bool,
            ghost_base: i32,
            curve: &[f64],
        ) -> Box<HdrResult>;
        fn hdr_bracket_install_stack(
            view: Pin<&mut PictureView>,
            bracket: &HdrBracket,
            paths: &QStringList,
        ) -> bool;
        fn hdr_result_tone(
            bracket: &HdrBracket,
            result: &HdrResult,
            controls: &[f64],
            tone_lut: &[f64],
        ) -> Box<HdrResult>;
        fn hdr_result_error(result: &HdrResult) -> QString;
        fn hdr_result_curve(result: &HdrResult) -> Vec<f64>;
        fn hdr_result_preview(
            bracket: &HdrBracket,
            result: &HdrResult,
            controls: &[f64],
            tone_lut: &[f64],
            ev: f64,
            max_edge: i32,
            histogram: &mut [i32],
        ) -> QImage;
        fn hdr_result_install(
            view: Pin<&mut PictureView>,
            bracket: &HdrBracket,
            result: Box<HdrResult>,
        ) -> bool;
        fn output_path_protected(path: &QString) -> bool;
        fn compatibility_reason(view: &PictureView) -> QString;
        fn compatibility_preview_available(view: &PictureView) -> bool;
        fn save_compatibility_copy(
            view: Pin<&mut PictureView>,
            path: &QString,
            confirmed: bool,
        ) -> QString;
        fn native_save_warning(view: &PictureView) -> QString;

        /// Why the image at `path` cannot be imported; empty when its decoder
        /// gives no reason.
        fn image_refusal(path: &QString) -> QString;

        /// Start opening `path` as a PSD/PSB on a worker. The view's
        /// `open_finished` signal reports `"ok"` or `"error"`.
        fn open_psd_start(view: Pin<&mut PictureView>, path: &QString, panic_for_test: bool);

        /// Start opening `path` as a raster import on a worker.
        fn open_image_start(view: Pin<&mut PictureView>, path: &QString);

        /// Start opening `path` as a smart-object document on a worker.
        fn open_smart_object_start(view: Pin<&mut PictureView>, path: &QString);

        /// Start probing and decoding `path` as a Photoshop PDF on a worker.
        /// `open_detected` fires when it carries editing data; `open_finished`
        /// reports `"ok"`, `"none"`, `"password"`, or `"wrongpassword"`.
        fn open_pdf_start(view: Pin<&mut PictureView>, path: &QString, password: &QString);

        /// Start rendering PDF page `page` (1-based) cropped to `area` on a
        /// worker, then install it as an untitled document.
        fn open_pdf_page_start(
            view: Pin<&mut PictureView>,
            path: &QString,
            password: &QString,
            page: i32,
            area: &QString,
            target: &ImportTarget,
        );

        /// Start rendering embedded PDF image `index` on a worker.
        fn open_pdf_image_start(
            view: Pin<&mut PictureView>,
            path: &QString,
            password: &QString,
            index: i32,
            target: &ImportTarget,
        );

        /// Start rasterizing an EPS's bounding box on a worker.
        fn open_eps_start(view: Pin<&mut PictureView>, path: &QString, target: &ImportTarget);

        /// Start importing the SVG `path` as an untitled layered document on a
        /// worker. `open_finished` reports `"ok"` with one warning per kind of
        /// skipped content, or `"error:<reason>"`.
        fn open_svg_start(view: Pin<&mut PictureView>, path: &QString);

        // Camera raw opens (#400), `raw_open.rs`.
        /// Whether `path` holds a camera raw container (DNG, CR2, CR3, NEF, ARW, ORF, RW2 or RAF),
        /// from its signature; the extension is not consulted.
        fn raw_sniff_path(path: &QString) -> bool;
        fn raw_has_saved_edits(path: &QString, store: i32) -> bool;
        fn raw_preset_from_xmp(xmp: &QString) -> QString;
        fn raw_preset_to_xmp(settings: &QString) -> QString;
        fn raw_set_workflow(view: Pin<&mut PictureView>, json: &QString) -> bool;
        fn raw_save_rendered_start(
            view: Pin<&mut PictureView>,
            target: &QString,
            settings: &QString,
        ) -> bool;

        /// Start decoding the raw file `path` on a worker, seeding from its
        /// settings record with `store` (0 database, 1 sidecar) read first.
        /// `open_finished` reports `"raw"` with the source kept on the view,
        /// or `"error:<reason>"`.
        fn open_raw_start(
            view: Pin<&mut PictureView>,
            path: &QString,
            store: i32,
            ignore_dng_sidecar: bool,
        );

        /// Decode a bounded Camera Raw preview for transient Image Processor settings.
        fn image_processor_raw_preview_start(
            view: Pin<&mut PictureView>,
            path: &QString,
            store: i32,
        );
        /// Validate settings accepted from the kept Image Processor Raw preview.
        fn image_processor_raw_validate(view: &PictureView, settings: &QString) -> QString;

        /// Start developing the kept source with `settings` (Pictura Raw text)
        /// on a worker; `open_finished` reports `"ok"` with the document
        /// installed, or `"error:<reason>"`.
        fn open_raw_develop_start(view: Pin<&mut PictureView>, settings: &QString);

        // Raw Smart Objects (#1466), `raw_open/smart_object.rs`.
        /// Like `open_raw_develop_start`, but the document is 8-bit and its
        /// layer a Smart Object embedding the raw file, with `settings` as its
        /// Camera Raw smart filter.
        fn open_raw_smart_object_start(view: Pin<&mut PictureView>, settings: &QString);

        /// Start decoding the raw file embedded in `origin`'s layer at `path`
        /// onto `view`, seeded from the layer's stored settings;
        /// `open_finished` reports `"raw"` or `"error:<reason>"`.
        fn raw_smart_object_preview_start(
            view: Pin<&mut PictureView>,
            origin: &PictureView,
            path: &QString,
        );

        /// The extension of the raw file the layer at `path` embeds; empty
        /// when it embeds none.
        fn raw_smart_object_suffix(view: &PictureView, path: &QString) -> QString;

        /// The kept source's seed settings as Pictura Raw text; empty without
        /// one.
        fn raw_seed_settings(view: &PictureView) -> QString;

        /// Save `settings` (Pictura Raw text) as the kept source's settings
        /// record in `store` (0 database, 1 sidecar, #401): `"sidecar"`,
        /// `"database"`, `"fallback:<reason>"` (the sidecar could not be
        /// written; the database holds it), or `"error:<reason>"`.
        fn raw_save_settings(view: &PictureView, settings: &QString, store: i32) -> QString;

        fn raw_source_is_dng(view: &PictureView) -> bool;
        fn raw_can_export_settings(view: &PictureView) -> bool;
        /// Starts an update through the DNG save job. Action 0 saves settings,
        /// 1 exports the database record, and 2 regenerates the DNG previews.
        fn raw_start_settings_update(
            view: Pin<&mut PictureView>,
            settings: &QString,
            action: i32,
        ) -> bool;

        /// The kept source's as-shot temperature (kelvin) and tint, rounded;
        /// 0 without one.
        fn raw_as_shot_temperature(view: &PictureView) -> i32;
        fn raw_as_shot_tint(view: &PictureView) -> i32;

        /// The kept source developed with `settings` with its long side at most
        /// `max_dim`; a null image without a source or when it cannot develop.
        fn raw_preview(view: &PictureView, settings: &QString, max_dim: i32) -> QImage;
        fn raw_preview_dimensions(detail: &RawPreviewDetail, settings: &QString) -> Vec<i32>;
        fn raw_preview_detail_new(
            view: &PictureView,
            path: &QString,
            raw: bool,
        ) -> Box<RawPreviewDetail>;
        fn raw_preview_cancel(detail: &mut RawPreviewDetail);
        /// Positive max_dim requests a coarse frame. Otherwise develop mip level.
        /// Flags are shadow (1), highlight (2), patterned (4), visualize spots (8).
        fn raw_preview_submit(
            detail: &mut RawPreviewDetail,
            settings: &QString,
            generation: u64,
            max_dim: i32,
            level: u32,
            flags: i32,
        );
        /// Poll until 1 (ready) or -1 (failed or retired).
        fn raw_preview_ready(detail: &mut RawPreviewDetail, generation: u64) -> i32;
        fn raw_preview_tile_size(
            detail: &RawPreviewDetail,
            settings: &QString,
            level: u32,
        ) -> Vec<i32>;
        fn raw_preview_tile_submit(
            detail: &mut RawPreviewDetail,
            settings: &QString,
            generation: u64,
            level: u32,
            x: i32,
            y: i32,
            width: i32,
            height: i32,
            flags: i32,
        );
        fn raw_preview_size(detail: &RawPreviewDetail) -> Vec<i32>;
        /// Four 256-bin planes ordered red, green, blue and Qt luminance.
        fn raw_preview_histogram(detail: &RawPreviewDetail) -> Vec<u32>;
        fn raw_preview_image(detail: &RawPreviewDetail) -> QImage;
        fn raw_preview_display(detail: &RawPreviewDetail) -> QImage;
        fn raw_preview_display_crop(
            detail: &mut RawPreviewDetail,
            x: i32,
            y: i32,
            width: i32,
            height: i32,
        ) -> QImage;
        fn raw_preview_detail_crop(
            detail: &mut RawPreviewDetail,
            x: i32,
            y: i32,
            width: i32,
            height: i32,
        ) -> QImage;

        // Save Image (#402), `raw_open/save_dng.rs`.
        /// The kept source's default DNG path: `<stem>.dng` beside it, or
        /// `<stem>-<n>.dng` when taken; empty without a source.
        fn raw_dng_default_path(view: &PictureView) -> QString;

        /// Start writing the kept source as a DNG at `target` with
        /// `settings` (Pictura Raw text) on a worker. `compatibility` 0–4 is
        /// Camera Raw 2.4 … 6.6 and later; `preview` 0 None, 1 Medium Size,
        /// 2 Full Size. `false` without a source or while a save runs.
        fn raw_save_dng_start(
            view: Pin<&mut PictureView>,
            target: &QString,
            settings: &QString,
            compatibility: i32,
            preview: i32,
            embed_original: bool,
            linear: bool,
            lossy: bool,
        ) -> bool;
        fn raw_save_dng_running(view: &PictureView) -> bool;
        /// 0–1000; -1 without a save.
        fn raw_save_dng_progress(view: &PictureView) -> i32;
        fn raw_save_dng_cancel(view: &PictureView);
        /// Wait for the save: `"ok"`, `"cancelled"`, or `"error:<reason>"`.
        fn raw_save_dng_finish(view: Pin<&mut PictureView>) -> QString;

        /// Mark a started open cancelled; the queued result is dropped.
        fn open_cancel(view: Pin<&mut PictureView>);

        /// Hold a started open's completion for `ms` milliseconds (test seam).
        fn open_set_delay(view: Pin<&mut PictureView>, ms: u64);

        /// `File > Revert`: reload `path` in place, preserving history and
        /// named snapshots and appending one `Revert` state; `false` without
        /// mutating on any decode failure.
        fn revert(view: Pin<&mut PictureView>, path: &QString) -> bool;

        /// `File > Scripts > Load Files into Stack`: build `view`'s document
        /// from `paths`, one native-size raster layer per decodable file on a
        /// canvas sized to the largest, optionally auto-aligned and combined
        /// into one embedded smart object. Returns the files that could not be
        /// loaded.
        fn load_files_into_stack(
            view: Pin<&mut PictureView>,
            paths: &QStringList,
            align: bool,
            smart_object: bool,
        ) -> QStringList;
    }
}
