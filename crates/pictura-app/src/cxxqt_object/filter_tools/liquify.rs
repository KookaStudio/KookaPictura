//! Filter ▸ Liquify (#348): the dialog's editing session and its finished
//! meshes. The dialog edits a mesh over the active layer here and asks for
//! its view rendered at screen resolution; OK keeps the mesh and the
//! `liquify` kind's one slot names it by id, so the commit, Fade and Last
//! Filter run the ordinary filter path, as Displace's map does. Free
//! functions (their own bridge); the dialog is modal, so one session at a
//! time.

mod imp;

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
        /// Open a session over the active layer. False when there is no
        /// unmasked pixel layer with colour data.
        fn liquify_begin(view: &PictureView) -> bool;

        /// The session's preview size, `[width, height]` — the whole layer, or
        /// the active selection's bounding rectangle inside it; empty with no
        /// session.
        fn liquify_geometry() -> Vec<i32>;

        /// The preview's top-left in the layer's own coordinates, `[x, y]`;
        /// empty with no session.
        fn liquify_origin() -> Vec<i32>;

        /// A `w`×`h` premultiplied view of the distorted layer whose pixel
        /// `(i, j)` shows layer point `(x + (i + 0.5) / zoom, y + (j + 0.5) /
        /// zoom)`, clear off the layer; null with no session.
        fn liquify_render_start(x: f64, y: f64, zoom: f64, w: i32, h: i32) -> bool;
        fn liquify_render_take() -> QImage;
        fn liquify_render_busy() -> bool;

        /// Show Mesh: the source grid `spacing` layer pixels apart as the
        /// distortion draws it, traced where it can show inside the layer
        /// rectangle `(x0, y0)–(x1, y1)` and sampled every `step`. Flattened
        /// `x, y` pairs; a NaN pair ends each line.
        fn liquify_grid_start(x0: f64, y0: f64, x1: f64, y1: f64, spacing: f64, step: f64) -> bool;
        fn liquify_grid_take() -> Vec<f64>;
        fn liquify_grid_busy() -> bool;
        fn liquify_grid_cancel();

        /// Show Backdrop's picture in the active layer's frame (its size, laid
        /// over it): an empty `path` is All Layers (the document with the
        /// active layer hidden), otherwise the layer at `path`. Null when
        /// unavailable.
        fn liquify_backdrop_start(view: &PictureView, path: &QString) -> bool;
        fn liquify_backdrop_take(view: &PictureView) -> QImage;
        fn liquify_backdrop_busy() -> bool;
        fn liquify_backdrop_cancel();

        /// The brush the following strokes use. `tool` indexes Forward Warp,
        /// Reconstruct, Twirl, Pucker, Bloat, Push Left, Mirror, Turbulence,
        /// Freeze Mask, Thaw Mask. `pin_edges` holds the preview frame's
        /// border pixels in place.
        #[allow(clippy::too_many_arguments)]
        fn liquify_set_brush(
            tool: i32,
            size: f64,
            density: f64,
            pressure: f64,
            rate: f64,
            jitter: f64,
            reverse: bool,
            pin_edges: bool,
        );

        /// Start a stroke at layer point `(x, y)` with stylus `pressure`
        /// (0..1). Each stroke call returns the layer rectangle it changed,
        /// `[x, y, w, h]`, or empty when nothing changed.
        fn liquify_stroke_begin(x: f64, y: f64, pressure: f64) -> Vec<i32>;

        /// Continue the stroke to `(x, y)`.
        fn liquify_stroke_to(x: f64, y: f64, pressure: f64) -> Vec<i32>;

        /// One Brush Rate tick with the brush held at the stroke's last point.
        fn liquify_hold() -> Vec<i32>;

        /// Undo the last Liquify action (a stroke, a whole-mesh mask or
        /// reconstruct action, or Load Last Mesh). False when there is nothing
        /// to undo.
        fn liquify_undo() -> bool;

        /// Redo the last undone Liquify action. False when there is nothing to
        /// redo.
        fn liquify_redo() -> bool;

        /// The Reconstruct button's prompt: show unfrozen areas restored by
        /// `amount` percent of the mesh the prompt opened on.
        fn liquify_reconstruct_preview(amount: f64);

        /// Close the prompt: keep the previewed amount as one undo step, or
        /// put the mesh back.
        fn liquify_reconstruct_finish(keep: bool);

        /// Restore All: drop every distortion, frozen areas included.
        fn liquify_restore_all();

        /// Mask None (0), Mask All (1), Invert All (2).
        fn liquify_mask(op: i32);

        /// Whether the document has mask `source`: Selection (0), Layer Mask
        /// (1), Transparency (2), Quick Mask (3).
        fn liquify_mask_source_available(view: &PictureView, source: i32) -> bool;

        /// Combine mask `source` with the freeze mask: Replace (0), Add To
        /// (1), Subtract From (2), Intersect With (3), Invert (4). False when
        /// the document does not have the source.
        fn liquify_mask_from(view: &PictureView, source: i32, combine: i32) -> bool;

        /// The document's guides as `[vertical (1 or 0), position]` pairs in
        /// the active layer's coordinates.
        fn liquify_guides(view: &PictureView) -> Vec<f64>;

        /// Tint frozen areas with `(r, g, b)` in the view, or not.
        fn liquify_set_mask_overlay(show: bool, r: i32, g: i32, b: i32);

        /// Whether the mesh moves anything.
        fn liquify_distorted() -> bool;

        /// The id of the mesh the last OK kept (Load Last Mesh), or 0 when
        /// none is kept any more.
        fn liquify_last_mesh_id() -> i32;

        /// Replace the session's distortion with kept mesh `id`, stretched to
        /// fit this layer; the session's freeze mask stays. `record` puts the
        /// load in the undo history; the dialog's initial mesh is the session's
        /// baseline and is not recorded. False when the id is not kept.
        fn liquify_load_mesh(id: i32, record: bool) -> bool;

        /// Save Mesh: write the distortion to `path`. False when it could not
        /// be written.
        fn liquify_save_mesh(path: &QString) -> bool;

        /// Load Mesh: replace the distortion with the file's, stretched to fit,
        /// as one undo step. 0 when loaded; otherwise unreadable (1), not a
        /// Pictura mesh (2), a newer version (3), or damaged (4).
        fn liquify_open_mesh(path: &QString) -> i32;

        /// End the session. With `keep` and a mesh that moves something, keep
        /// it (and remember it for Load Last Mesh) and return its id for the
        /// `liquify` slot; otherwise 0.
        fn liquify_finish(keep: bool) -> i32;
    }
}
