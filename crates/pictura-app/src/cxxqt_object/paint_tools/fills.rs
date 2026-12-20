//! The fill tool bridges: the Gradient and the Paint Bucket. Free functions
//! over a [`PictureView`], as in the parent module. One gesture is one edit,
//! so each applies it through the selection, recomposites, and records its own
//! history state (`"Gradient"`, `"Paint Bucket"`). The shape tools' Fill
//! Pixels mode shares [`apply`].
//!
//! [`PictureView`]: super::super::qobject::PictureView

mod imp;

use super::super::helpers::memory_gate::{
    edit_refused_for_memory, edit_refused_for_scratch, edit_refused_for_scratch_full,
    set_available_memory_for_test, set_scratch_available_for_test,
};
use super::super::helpers::memory_report::{
    cache_levels, fail_next_plane_for_test, history_states, inject_scratch_fault_for_test,
    memory_refused_by_setting, memory_status_json, memory_usage_percent, open_refused_for_memory,
    scratch_volumes, set_cache_levels, set_history_states, set_memory_cgroup_for_test,
    set_memory_host_for_test, set_memory_usage_percent, set_scratch_volumes, start_memory_eviction,
};
use super::super::qobject::PictureView;
pub(crate) use imp::*;

#[cxx_qt::bridge]
pub mod ffi {
    unsafe extern "C++" {
        include!("cxx-qt-lib/qstring.h");
        type QString = cxx_qt_lib::QString;

        include!("pictura_app/src/cxxqt_object.cxxqt.h");
        #[namespace = "pictura"]
        type PictureView = super::PictureView;
    }

    /// Why a gated edit was refused. One typed reason, so a presenter never
    /// re-derives which message applies.
    #[namespace = "pictura"]
    #[repr(u8)]
    enum Refusal {
        /// The last edit was admitted: nothing to present.
        None,
        /// The governor's room could not hold the edit.
        Memory,
        /// The edit needed tiles that could not be read back from the scratch
        /// disk.
        ScratchUnreadable,
        /// The spillable output did not fit the room plus the scratch disks.
        ScratchFull,
    }

    #[namespace = "pictura"]
    extern "Rust" {
        /// Why the last gated edit (a fill, a Move or Free Transform, or a path
        /// the memory benchmark drives, #1211) was refused, or `None` when it
        /// was admitted or made no admission call. A refusal the governor
        /// recorded past the gate reads as `Memory`.
        fn last_refusal() -> Refusal;

        /// The number of built-in gradients.
        fn gradient_preset_count() -> i32;

        /// Built-in gradient `index`'s name, or empty out of range.
        fn gradient_preset_name(index: i32) -> QString;

        /// Built-in gradient `index` between `foreground` and `background`
        /// (`0xAARRGGBB`) as a horizontal strip, packed straight RGBA8888
        /// `width` × `height`; empty out of range.
        fn gradient_preset_strip(
            index: i32,
            foreground: u32,
            background: u32,
            width: i32,
            height: i32,
        ) -> Vec<u8>;

        /// Gradient tool: draw the edited solid ramp `stops` — or built-in
        /// gradient `preset` when `stops` is empty — over the active pixel
        /// layer along the drag from `(x0, y0)` to `(x1, y1)` (document space),
        /// inside the selection when there is one. `stops` is
        /// `"at:RRGGBB[AA][:mid] …|at:opacity[:mid] …"`. `style` 0 Linear /
        /// 1 Radial / 2 Angle / 3 Reflected / 4 Diamond; `mode` is a Brush mode
        /// (`"normal"`, …); `opacity` 0–100 %; `transparency` honours the
        /// gradient's own alpha. One "Gradient" state; false when nothing
        /// changed (a drag with no length), without a visible lone pixel
        /// layer, when its pixels are locked, or mid-stroke.
        fn draw_gradient(
            view: Pin<&mut PictureView>,
            preset: i32,
            stops: &QString,
            foreground: u32,
            background: u32,
            style: i32,
            mode: &QString,
            opacity: i32,
            reverse: bool,
            dither: bool,
            transparency: bool,
            x0: f64,
            y0: f64,
            x1: f64,
            y1: f64,
        ) -> bool;

        /// Paint Bucket: fill the pixels that match the one at document point
        /// `(x, y)` — `tolerance` 0–255 per channel, `contiguous`, read from
        /// the active layer or with `all_layers` the composite — with
        /// `foreground` (`0xAARRGGBB`), or built-in pattern `pattern` when it
        /// is not negative, at `opacity` 0–100 % in Brush mode `mode`, with a
        /// softened edge when `antialias`, inside the selection when there is
        /// one. One "Paint Bucket" state; false as for `draw_gradient`, for a
        /// point off the canvas, or for an unknown pattern.
        fn bucket_fill_at(
            view: Pin<&mut PictureView>,
            x: i32,
            y: i32,
            foreground: u32,
            pattern: i32,
            mode: &QString,
            opacity: i32,
            tolerance: i32,
            antialias: bool,
            contiguous: bool,
            all_layers: bool,
        ) -> bool;

        /// Paint Bucket with a native pattern preset snapshot.
        fn bucket_fill_preset(
            view: Pin<&mut PictureView>,
            x: i32,
            y: i32,
            preset: &[u8],
            mode: &QString,
            opacity: i32,
            tolerance: i32,
            antialias: bool,
            contiguous: bool,
            all_layers: bool,
        ) -> bool;

        /// `Edit ▸ Fill…`: fill the active pixel layer (its selection when there
        /// is one) with `foreground` (`0xAARRGGBB`), or built-in pattern
        /// `pattern` when it is not negative, at `opacity` 0–100 % in Brush mode
        /// `mode`. `preserve_transparency` confines the fill to pixels that are
        /// already opaque. One "Fill" state; false without a visible lone pixel
        /// layer, when its pixels are locked, or when nothing changed.
        fn edit_fill(
            view: Pin<&mut PictureView>,
            foreground: u32,
            pattern: i32,
            mode: &QString,
            opacity: i32,
            preserve_transparency: bool,
        ) -> bool;

        /// `Edit ▸ Fill…` ignoring the active selection: fill the whole active
        /// pixel layer (used by default actions that build a backdrop under a
        /// feathered selection). One "Fill" state.
        fn edit_fill_whole_layer(
            view: Pin<&mut PictureView>,
            foreground: u32,
            pattern: i32,
            mode: &QString,
            opacity: i32,
            preserve_transparency: bool,
        ) -> bool;

        /// Materialize a native pattern preset into a portable pixel snapshot.
        fn pattern_preset_snapshot(preset: &[u8]) -> Vec<u8>;

        /// Fill with a native pattern preset snapshot and optional scripted layout.
        fn edit_fill_preset(
            view: Pin<&mut PictureView>,
            preset: &[u8],
            script: i32,
            mode: &QString,
            opacity: i32,
            preserve_transparency: bool,
        ) -> bool;

        /// `Edit ▸ Fill…` with History: fill the active pixel layer (its
        /// selection when there is one) from the History Brush's source state
        /// at `opacity` 0–100 % in Brush mode `mode`. One "Fill" state; false
        /// for a mask or Quick Mask target or when the source lacks the layer.
        fn edit_fill_history(
            view: Pin<&mut PictureView>,
            mode: &QString,
            opacity: i32,
            preserve_transparency: bool,
        ) -> bool;

        /// `Edit ▸ Stroke…`: outline the active selection on the active pixel
        /// layer with a solid `color` (`0xAARRGGBB`) band `width` px wide,
        /// `position` 0 Inside / 1 Center / 2 Outside, at `opacity` 0–100 % in
        /// Brush mode `mode`. One "Stroke" state; false without a pixel
        /// selection, without a visible lone pixel layer, or when nothing
        /// changed.
        fn edit_stroke(
            view: Pin<&mut PictureView>,
            color: u32,
            width: i32,
            position: i32,
            mode: &QString,
            opacity: i32,
        ) -> bool;

        /// Whether the last gated edit (a fill, a Move or Free Transform, or a
        /// path the memory benchmark drives, #1211) was refused because its
        /// estimated peak did not fit the memory governor's room, rather than
        /// for its layer or its input.
        fn edit_refused_for_memory() -> bool;

        /// Test hook: pin this thread's host to `bytes` of available memory and
        /// nothing else; a negative value reads the host again.
        fn set_available_memory_for_test(bytes: i64);

        /// Memory Usage, in percent of the host's memory (5–100, default 60).
        fn memory_usage_percent() -> i32;

        /// Set Memory Usage; clamped to 5–100.
        fn set_memory_usage_percent(percent: i32);

        /// History States: the most undo states a document keeps (1–1000,
        /// default 20, #636).
        fn history_states() -> i32;

        /// Set History States; clamped to 1–1000. Open documents trim when
        /// `apply_history_states` runs on them.
        fn set_history_states(states: i32);

        /// Cache Levels: the most levels a view's tile pyramid has (2–8,
        /// default 8, #636).
        fn cache_levels() -> i32;

        /// Set Cache Levels; clamped to 2–8. Each view rebuilds its pyramid at
        /// its next paint.
        fn set_cache_levels(levels: i32);

        /// The governor now, as the JSON object of `status.memory`: `ceiling`,
        /// `used`, `reserved`, `room` (bytes, `null` when unknown),
        /// `pressure` and `usage_percent`.
        fn memory_status_json() -> QString;

        /// Whether the last PSD open was refused because its decode did not fit
        /// the governor's room.
        fn open_refused_for_memory() -> bool;

        /// Whether this thread's last refusal was the governor refusing bytes
        /// that would fit at 100 % Memory Usage (#1820).
        fn memory_refused_by_setting() -> bool;

        /// Test hook: pin this thread's host to a cgroup limited to `max` bytes
        /// with `current` in use; a negative `max` reads the host again.
        fn set_memory_cgroup_for_test(max: i64, current: i64);

        /// Test hook: pin this thread's host to `total` bytes of memory, `rss`
        /// in use and `available` free, with no cgroup; a negative `total`
        /// reads the host again.
        fn set_memory_host_for_test(total: i64, rss: i64, available: i64);

        /// Test hook: fail the next fallible plane allocation on this thread.
        fn fail_next_plane_for_test();

        /// Whether the last gated edit or save was refused because it needed
        /// tiles that could not be read back from the scratch disk (#1217).
        fn edit_refused_for_scratch() -> bool;

        /// Whether the last gated edit was refused because the scratch disks'
        /// free space could not hold its spillable output (#1290).
        fn edit_refused_for_scratch_full() -> bool;

        /// Test hook: pin this thread's scratch disks to `bytes` free; a
        /// negative value reads them again.
        fn set_scratch_available_for_test(bytes: i64);

        /// Turn tile eviction on and start its thread (#1217).
        fn start_memory_eviction();

        /// The scratch volumes the user configured, one path a line; empty
        /// while the default is in use.
        fn scratch_volumes() -> QString;

        /// Use the scratch volumes in `paths` (one a line, at most four); an
        /// empty list restores `$XDG_CACHE_HOME/kooka-pictura/scratch`.
        fn set_scratch_volumes(paths: &QString);

        /// Test hook: arm a scratch fault (0 full, 1 read error, 2 corrupt,
        /// 3 removed volume, at `volume`); any other kind clears them.
        fn inject_scratch_fault_for_test(kind: i32, volume: i32);
    }
}
