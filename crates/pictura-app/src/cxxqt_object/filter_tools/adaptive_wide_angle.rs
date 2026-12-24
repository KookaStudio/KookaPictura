//! Filter ▸ Adaptive Wide Angle (#346, #891): the workspace's editing
//! session and its kept constraint sets. The dialog edits the correction and
//! constraints here and asks for its view rendered at screen resolution; OK
//! keeps the constraints and the `adaptive-wide-angle` kind's slots name them
//! by id, so the commit, Last Filter and Last Filter Settings run the
//! ordinary filter path, as Liquify's mesh does. On a Smart Object the
//! session reads the object's source through the filters below, and the
//! commit stores the constraints in the Smart Filter record (`smart_apply`).
//! Free functions (their own bridge); the
//! dialog is modal, so one session at a time. Points cross the bridge in
//! layer pixels; "display" points are output pixels with Preview on and
//! layer pixels with it off.

mod imp;
mod worker;
mod worker_hold;

use super::super::qobject::PictureView;
pub(in crate::cxxqt_object) use imp::*;

#[cxx_qt::bridge]
pub mod ffi {
    unsafe extern "C++" {
        include!("cxx-qt-lib/qimage.h");
        type QImage = cxx_qt_lib::QImage;

        include!("cxx-qt-lib/qstring.h");
        type QString = cxx_qt_lib::QString;

        include!("pictura_app/src/cxxqt_object.cxxqt.h");
        #[namespace = "pictura"]
        type PictureView = super::PictureView;
    }

    #[namespace = "pictura"]
    extern "Rust" {
        /// Open a session over the active layer. False when the document is
        /// not one the filter takes or there is no unmasked pixel layer with
        /// colour data.
        fn awa_begin(view: &PictureView) -> bool;

        /// The session's layer size, `[width, height]`; empty with no session.
        fn awa_geometry() -> Vec<i32>;

        /// The lens EXIF gives, `[focal length, crop factor]` in the
        /// dialog's ranges; empty when the image has no focal length.
        fn awa_exif_lens() -> Vec<f64>;

        /// Whether the session's layer is the 2:1 panorama Full Spherical
        /// needs.
        fn awa_full_spherical_allowed() -> bool;

        /// The session's `[focal length, crop factor]`.
        fn awa_lens_settings() -> Vec<f64>;

        /// The Focal Length field's `[minimum, maximum]` at `crop`.
        fn awa_focal_range(crop: f64) -> Vec<f64>;

        /// EXIF Make and Model, or empty.
        fn awa_camera_model() -> QString;

        /// EXIF Lens Model, or empty.
        fn awa_lens_model() -> QString;

        /// The lens profile Auto corrects with (the installed profile the
        /// EXIF matched, or the one loaded slots name), or empty.
        fn awa_auto_profile() -> QString;

        /// Whether Correction offers Auto: a profile matched, or loaded slots
        /// asked for Auto.
        fn awa_auto_available() -> bool;

        /// Set Correction (0 Fisheye, 1 Perspective, 2 Full Spherical, 3
        /// Auto), Scale (%), Focal Length (mm) and Crop Factor, and re-solve.
        fn awa_set_lens(correction: i32, scale: f64, focal: f64, crop: f64);

        /// The Move tool's offset, in layer pixels.
        fn awa_set_offset(x: f64, y: f64);
        fn awa_offset() -> Vec<f64>;

        /// Add a line from layer point `(ax, ay)` to `(bx, by)`; `orientation`
        /// is 0 Unfixed, 1 Horizontal, 2 Vertical. Returns its index.
        fn awa_add_line(ax: f64, ay: f64, bx: f64, by: f64, orientation: i32) -> i32;

        /// Add a polygon through flattened layer points. Returns its index,
        /// or -1 with fewer than three corners.
        fn awa_add_polygon(points: &[f64]) -> i32;

        /// Set constraint `index`'s orientation: 0 Unfixed, 1 Horizontal,
        /// 2 Vertical, 3 Arbitrary (fixed at its current output angle).
        fn awa_set_orientation(index: i32, orientation: i32) -> bool;

        /// Move point `point` of constraint `index` to layer point `(x, y)`.
        fn awa_move_point(index: i32, point: i32, x: f64, y: f64) -> bool;

        fn awa_remove(index: i32) -> bool;

        /// A rotation handle drag: fix line `index` at `angle` radians
        /// (output pixels, y down), or with `snap` make it Horizontal or
        /// Vertical, whichever is nearer. False for a polygon or no such line.
        fn awa_rotate(index: i32, angle: f64, snap: bool) -> bool;

        /// Save Constraints: the constraints as the Pictura text file.
        fn awa_constraints_text() -> QString;

        /// Load Constraints: replace the constraints with the file text's.
        /// False, changing nothing, when the text is malformed.
        fn awa_load_constraints_text(text: &QString) -> bool;
        fn awa_constraint_count() -> i32;

        /// 0 Unfixed, 1 Horizontal, 2 Vertical, 3 Fixed, 4 invalid; -1 when
        /// there is no such constraint.
        fn awa_constraint_state(index: i32) -> i32;

        fn awa_constraint_polygon(index: i32) -> bool;

        /// Constraint `index`'s points (its handles) in display pixels.
        fn awa_constraint_points(index: i32, preview: bool) -> Vec<f64>;

        /// The traced great circle between two layer points, in display
        /// pixels; empty when it cannot be computed.
        fn awa_arc(ax: f64, ay: f64, bx: f64, by: f64, preview: bool) -> Vec<f64>;

        fn awa_worker_hold_for_test(stage: i32) -> u64;
        fn awa_worker_hold_reached_for_test(id: u64) -> bool;
        fn awa_worker_hold_stopped_for_test(id: u64) -> bool;
        fn awa_worker_hold_release_for_test(id: u64);
        #[allow(clippy::too_many_arguments)]
        fn awa_selection_start(
            x: f64,
            y: f64,
            preview: bool,
            selected: i32,
            show: bool,
            path_tolerance: f64,
            handle_tolerance: f64,
        ) -> u64;
        fn awa_selection_status(id: u64) -> i32;
        fn awa_input_cancel(id: u64);
        fn awa_selection_take(id: u64) -> Vec<i32>;
        fn awa_hit_start(x: f64, y: f64, preview: bool) -> u64;
        fn awa_hit_status(id: u64) -> i32;
        fn awa_hit_take(id: u64) -> Vec<f64>;
        fn awa_workspace_poll();
        fn awa_workspace_busy() -> bool;
        fn awa_workspace_ready() -> bool;
        fn awa_workspace_failed() -> bool;
        fn awa_workspace_reap() -> bool;
        #[allow(clippy::too_many_arguments)]
        fn awa_render_start(
            surface: i32,
            x: f64,
            y: f64,
            zoom: f64,
            w: i32,
            h: i32,
            preview: bool,
            show_mesh: bool,
        ) -> bool;
        fn awa_workspace_present() -> bool;
        fn awa_workspace_mesh_take() -> Vec<f64>;
        fn awa_workspace_geometry_take() -> Vec<f64>;
        fn awa_render_take(surface: i32) -> QImage;

        /// Restore committed slots (Last Filter Settings, a Smart Filter
        /// re-edit): the lens, Auto's profile, offset and constraints. False
        /// for a wrong count, a constraint set no longer kept, or Full
        /// Spherical on a layer that is not 2:1.
        fn awa_load(values: &[f64]) -> bool;

        /// End the session. With `keep`, keep the constraints and return the
        /// kind's slots; otherwise empty.
        fn awa_finish(keep: bool) -> Vec<f64>;
    }
}
