//! Process-wide GPU selection and logging, including startup before QApplication.

mod gpu_probe;
mod logging;

use crate::cxxqt_object::qobject::PictureView;
use crate::cxxqt_object::script_host::{script_document_state, script_publish};
use crate::plugin_bridge::{
    plugin_about, plugin_configure, plugin_dispatch, plugin_fixture_path, plugin_format_filters,
    plugin_reload, plugin_set_enabled, plugin_snapshot,
};
use gpu_probe::*;
use logging::*;
use pictura_script::script_host::run_helper as script_helper_child;

mod browser;
use browser::*;

#[cxx_qt::bridge]
pub mod ffi {
    unsafe extern "C++" {
        include!("cxx-qt-lib/qstring.h");
        type QString = cxx_qt_lib::QString;
        include!("cxx-qt-lib/qstringlist.h");
        type QStringList = cxx_qt_lib::QStringList;
        include!("cxx-qt-lib/qimage.h");
        type QImage = cxx_qt_lib::QImage;

        include!("pictura_app/src/cxxqt_object.cxxqt.h");
        #[namespace = "pictura"]
        type PictureView = super::PictureView;
    }

    #[namespace = "pictura"]
    struct GpuProbeReply {
        code: i32,
        detail: String,
    }

    #[namespace = "pictura"]
    extern "Rust" {
        /// Parent side: spawn `child_command --gpu-probe <backend>`, wait up
        /// to 10 s, and return the outcome code (0 ok, 1 no adapter/clean
        /// failure, 2 validation failure, crash, or timeout) with its
        /// diagnostic detail.
        fn gpu_probe(kind: i32, child_command: &str) -> GpuProbeReply;
        /// Child side: pin the backend, create the device, and run the CPU
        /// oracle validation. 0 on success, 1 when no adapter exists, 2 when a
        /// device exists but fails validation. Prints the detail line.
        fn gpu_probe_child(kind: i32) -> i32;
        /// Pin the process to one backend. False when a different pin already
        /// resolved or the code is unknown.
        fn gpu_set_backend(kind: i32) -> bool;
        /// Mark the GPU path blocked (chain exhausted or validation failed).
        fn gpu_set_safe_mode(active: bool);
        /// The ordered candidate list for this launch, after the environment
        /// override and the compiled-backend intersection.
        fn gpu_candidates() -> Vec<i32>;
        /// The five-state status label for the status bar and About.
        fn gpu_active_backend_label(gpu_compute: bool) -> String;

        /// Name the global rayon pool's workers; call once before any parallel work.
        fn worker_threads_init();

        fn script_helper_child() -> i32;
        fn script_document_state(view: &PictureView) -> QString;
        fn script_publish(
            view: Pin<&mut PictureView>,
            label: &QString,
            state: &QString,
            response: &QString,
        ) -> QString;

        fn diagnostics_start(path: &QString, stall_for_test: bool);
        fn diagnostics_stop();
        fn diagnostics_qt(level: i32, category: &str, fatal: bool);
        fn diagnostics_outcome(event: &str, success: bool);
        fn diagnostics_dependency_for_test(message: &str);
        fn history_log_configure(enabled: bool, destination: i32, verbosity: i32, path: &QString);
        fn history_log_start();
        fn history_log_document(view: Pin<&mut PictureView>, name: &QString, opened: bool);
        fn history_log_close(name: &QString);
        fn history_log_quit();
        fn history_log_shutdown();
        fn history_log_take_notice() -> QString;
        fn history_log_stall_for_test(stalled: bool);

        fn plugin_configure(root: &str, additional: &str, disabled: &str) -> String;
        fn plugin_snapshot() -> String;
        fn plugin_reload() -> String;
        fn plugin_set_enabled(id: &str, enabled: bool) -> String;
        fn plugin_about(id: &str) -> String;
        fn plugin_dispatch(id: &str, route: &str, x: i32, y: i32, w: i32, h: i32) -> String;
        fn plugin_format_filters() -> Vec<String>;
        fn plugin_fixture_path(name: &str) -> String;

        /// A reduced-size RGBA thumbnail of the file at `path` (long edge at
        /// most `max_side`), or a null image when the file cannot be decoded.
        fn browser_thumbnail(path: &QString, max_side: i32) -> QImage;

        /// Read-only metadata rows for the file at `path`, as
        /// `"Label\tValue"` strings.
        fn browser_metadata(path: &QString) -> QStringList;
    }
}
