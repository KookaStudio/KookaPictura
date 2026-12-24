use super::*;

use std::collections::VecDeque;
use std::sync::{Arc, Mutex};

use core::pin::Pin;
use cxx_qt::CxxQtType;
use pictura_core::{Document, PsdRect};
use pictura_filters::{
    VpDragMode, VpEdit, VpEditor, VpPart, VpPlanes, VpPreviewSnapshotBuilder, VpRect,
    VpSnapshotStamp, VP_DEFAULT_GRID,
};

use super::super::super::helpers::active_pixel_layer;
use super::super::document_supported;
use super::super::jobs::{workspace_preview_checkpoint, workspace_preview_hold};
use super::lifecycle::{self, Finish, Open, Poll, Stamp};

mod float_edit;
pub(super) use float_edit::{vp_float_edit_poll, vp_float_edit_start};

/// ponytail: the eight most recent edits stay in memory for the process; a
/// Last Filter that names an older one is refused.
pub(super) const KEPT: usize = 8;

pub(super) struct Kept {
    id: u32,
    edit: Arc<VpEdit>,
    planes: Arc<VpPlanes>,
    origin: Option<Stamp>,
    planes_changed: bool,
}

pub(super) struct Store {
    next: u32,
    kept: VecDeque<Kept>,
}

pub(super) static STORE: Mutex<Store> = Mutex::new(Store {
    next: 1,
    kept: VecDeque::new(),
});

pub(super) fn store() -> std::sync::MutexGuard<'static, Store> {
    STORE.lock().unwrap_or_else(|e| e.into_inner())
}

#[cfg(test)]
fn register(edit: VpEdit, planes: VpPlanes) -> u32 {
    register_prepare(edit, Arc::new(planes), None, false)
}

fn register_prepare(
    edit: VpEdit,
    planes: Arc<VpPlanes>,
    origin: Option<Stamp>,
    planes_changed: bool,
) -> u32 {
    let mut store = store();
    let id = store.next;
    store.next = store.next.wrapping_add(1).max(1);
    let retired = if store.kept.len() == KEPT {
        store.kept.pop_front()
    } else {
        None
    };
    store.kept.push_back(Kept {
        id,
        edit: Arc::new(edit),
        planes,
        origin,
        planes_changed,
    });
    drop(store);
    if let Some(retired) = retired {
        lifecycle::retire(move || drop(retired));
    }
    id
}

/// The edit `id` names. Id 0 — the descriptor's default — draws nothing; an
/// id no longer kept is `None`.
pub(in crate::cxxqt_object) fn vp_edit(id: u32) -> Option<Arc<VpEdit>> {
    if id == 0 {
        return Some(Arc::new(VpEdit::default()));
    }
    store()
        .kept
        .iter()
        .find(|k| k.id == id)
        .map(|k| k.edit.clone())
}

pub(in crate::cxxqt_object::filter_tools) struct Session {
    pub(in crate::cxxqt_object::filter_tools) editor: VpEditor,
    /// The active layer's rect: the edit is kept in its pixels.
    frame: PsdRect,
    origin: Option<Stamp>,
    preview: super::worker::Scheduler,
    preview_builder: Option<VpPreviewSnapshotBuilder>,
    preview_rect: Option<VpRect>,
    preview_ready: Option<super::worker::Frame>,
    preview_taken_rect: Option<VpRect>,
    preview_merging: Option<VpSnapshotStamp>,
    preview_capture_failed: bool,
}

pub(super) static SESSION: Mutex<Option<Session>> = Mutex::new(None);

pub(in crate::cxxqt_object::filter_tools) fn with_session<R>(
    default: R,
    f: impl FnOnce(&mut Session) -> R,
) -> R {
    let mut guard = SESSION.lock().unwrap_or_else(|e| e.into_inner());
    guard.as_mut().map_or(default, f)
}

pub(super) fn pairs(points: &[f64]) -> Option<[(f64, f64); 4]> {
    (points.len() == 8 && points.iter().all(|v| v.is_finite()))
        .then(|| std::array::from_fn(|k| (points[2 * k], points[2 * k + 1])))
}

pub(in crate::cxxqt_object::filter_tools) fn flat(points: &[(f64, f64)]) -> Vec<f64> {
    points.iter().flat_map(|p| [p.0, p.1]).collect()
}

pub(super) fn plane_index(editor: &VpEditor, index: i32) -> Option<usize> {
    usize::try_from(index)
        .ok()
        .filter(|&i| i < editor.planes().len())
}

type OpenInput = (Stamp, Document, Option<Arc<VpPlanes>>);

fn open_input(view: &PictureView) -> Option<OpenInput> {
    let stamp = Stamp::capture(view)?;
    let rust = view.rust();
    let doc = rust
        .session
        .doc
        .as_ref()
        .filter(|doc| document_supported(doc))?;
    let frame = active_pixel_layer(doc, Some(&stamp.path))?.rect;
    if doc.width == 0 || doc.height == 0 || frame.width() <= 0 || frame.height() <= 0 {
        return None;
    }
    Some((
        stamp,
        rust.session.doc.snapshot()?,
        rust.session.vanishing_planes.clone(),
    ))
}

fn install_open(prepared: Open) {
    let old = SESSION
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .replace(Session {
            editor: prepared.editor,
            frame: prepared.frame,
            origin: Some(prepared.stamp),
            preview: super::worker::Scheduler::default(),
            preview_builder: None,
            preview_rect: None,
            preview_ready: None,
            preview_taken_rect: None,
            preview_merging: None,
            preview_capture_failed: false,
        });
    if let Some(old) = old {
        lifecycle::retire(move || drop(old));
    }
}

// Synchronous entry point used by the direct bridge tests.
pub(super) fn vp_begin(mut view: Pin<&mut PictureView>) -> bool {
    view.as_mut().settle_pending_composite();
    let Some((stamp, doc, kept)) = open_input(&view) else {
        return false;
    };
    let token = pictura_core::job::JobProgress::new();
    let Some((editor, frame)) = super::preparation::prepare(doc, &stamp.path, kept, &token) else {
        return false;
    };
    install_open(Open {
        stamp,
        editor,
        frame,
    });
    true
}

pub(super) fn vp_begin_start(view: &PictureView) -> bool {
    begin_workspace(view, None)
}

pub(super) fn vp_begin_settings_start(view: &PictureView, id: i32) -> bool {
    let Some(planes) = kept_planes(id) else {
        return false;
    };
    begin_workspace(view, Some(planes))
}

fn begin_workspace(view: &PictureView, preset: Option<Arc<VpPlanes>>) -> bool {
    let mut opening = lifecycle::OPEN.lock().unwrap_or_else(|e| e.into_inner());
    if !opening.ready_to_start()
        || !lifecycle::FINISH
            .lock()
            .unwrap_or_else(|e| e.into_inner())
            .ready_to_start()
        || !float_edit::idle()
        || SESSION.lock().unwrap_or_else(|e| e.into_inner()).is_some()
    {
        return false;
    }
    let Some((stamp, doc, kept)) = open_input(view) else {
        return false;
    };
    if preset
        .as_ref()
        .is_some_and(|planes| planes.size() != (doc.width, doc.height))
    {
        return false;
    }
    let kept = preset.or(kept);
    let hold = workspace_preview_hold(view);
    opening.start(Box::new(move |job| {
        let _profile = pictura_core::job::profile::worker("vp-open", job);
        let _hold = hold.as_ref().map(|hold| hold.worker(job));
        let (editor, frame) = super::preparation::prepare(doc, &stamp.path, kept, job)?;
        workspace_preview_checkpoint(job, "preview-filtered");
        Some(Open {
            stamp,
            editor,
            frame,
        })
    }));
    true
}

pub(super) fn vp_begin_poll(view: &PictureView) -> i32 {
    let result = lifecycle::OPEN
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .poll();
    match result {
        Poll::Pending => 0,
        Poll::Refused => -1,
        Poll::Ready(prepared) if prepared.stamp.current(view) => {
            install_open(prepared);
            1
        }
        Poll::Ready(stale) => {
            lifecycle::retire(move || drop(stale));
            -1
        }
    }
}

pub(super) fn vp_finish_start(view: &PictureView, render_grids: bool) -> bool {
    let mut job = lifecycle::FINISH.lock().unwrap_or_else(|e| e.into_inner());
    if !job.ready_to_start() {
        return false;
    }
    let Some(session) = SESSION.lock().unwrap_or_else(|e| e.into_inner()).take() else {
        return false;
    };
    if !session
        .origin
        .as_ref()
        .is_some_and(|stamp| stamp.current(view))
    {
        lifecycle::retire(move || drop(session));
        return false;
    }
    let Session {
        editor,
        frame,
        origin,
        preview,
        preview_builder,
        preview_ready,
        ..
    } = session;
    lifecycle::retire(move || drop((preview, preview_builder, preview_ready)));
    let stamp = origin.expect("workspace has an origin");
    let previous_planes = view.rust().session.vanishing_planes.clone();
    let hold = workspace_preview_hold(view);
    job.start(Box::new(move |job| {
        let _profile = pictura_core::job::profile::worker("vp-finish", job);
        let _hold = hold.as_ref().map(|hold| hold.worker(job));
        let (edit, planes) = super::preparation::finish(editor, frame, render_grids, job)?;
        let planes_changed = planes_changed(previous_planes.as_deref(), &planes)?;
        workspace_preview_checkpoint(job, "preview-filtered");
        Some(Finish {
            stamp,
            edit,
            planes: Arc::new(planes),
            planes_changed,
        })
    }));
    true
}

pub(super) fn vp_finish_poll(mut view: Pin<&mut PictureView>) -> i32 {
    let result = lifecycle::FINISH
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .poll();
    match result {
        Poll::Pending => -2,
        Poll::Refused => -1,
        Poll::Ready(prepared) if prepared.stamp.current(&view) => {
            if prepared.edit.is_empty() {
                if prepared.planes_changed {
                    publish_planes(&mut view.as_mut().rust_mut(), prepared.planes);
                } else {
                    lifecycle::retire(move || drop(prepared));
                }
                0
            } else {
                register_prepare(
                    prepared.edit,
                    prepared.planes,
                    Some(prepared.stamp),
                    prepared.planes_changed,
                ) as i32
            }
        }
        Poll::Ready(stale) => {
            lifecycle::retire(move || drop(stale));
            -1
        }
    }
}

pub(super) fn vp_lifecycle_cancel() {
    float_edit::cancel();
    lifecycle::OPEN
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .cancel();
    lifecycle::FINISH
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .cancel();
    let session = SESSION.lock().unwrap_or_else(|e| e.into_inner()).take();
    if let Some(session) = session {
        lifecycle::retire(move || drop(session));
    }
}

pub(super) fn vp_lifecycle_reap() -> bool {
    let lifecycle_idle = lifecycle::reap();
    let previews_idle = super::worker::reap();
    lifecycle_idle && previews_idle
}

fn kept_planes(id: i32) -> Option<Arc<VpPlanes>> {
    let id = u32::try_from(id).ok().filter(|&id| id != 0)?;
    store()
        .kept
        .iter()
        .find(|item| item.id == id)
        .map(|item| item.planes.clone())
}

pub(super) fn vp_load(id: i32) -> bool {
    let Some(planes) = kept_planes(id) else {
        return false;
    };
    with_session(false, |s| {
        if planes.size() != s.editor.planes().size() {
            return false;
        }
        s.editor.reset_planes((*planes).clone());
        true
    })
}

pub(super) fn vp_preview_hold_for_test() -> u64 {
    with_session(0, |session| session.preview.hold_for_test(1))
}

pub(super) fn vp_preview_hold_reached_for_test(id: u64) -> bool {
    super::worker_hold::reached(id)
}
pub(super) fn vp_preview_hold_stopped_for_test(id: u64) -> bool {
    super::worker_hold::stopped(id)
}
pub(super) fn vp_preview_hold_release_for_test(id: u64) {
    super::worker_hold::release(id);
}

pub(super) fn vp_preview_request(x: i32, y: i32, w: i32, h: i32) -> bool {
    if w <= 0 || h <= 0 {
        return false;
    }
    let (Some(x1), Some(y1)) = (x.checked_add(w), y.checked_add(h)) else {
        return false;
    };
    with_session(false, |session| {
        let requested = VpRect {
            x0: x,
            y0: y,
            x1,
            y1,
        };
        let rect = session
            .preview_rect
            .map_or(requested, |old| old.union(requested));
        session.preview.cancel();
        if let Some(stale) = session.preview_ready.take() {
            lifecycle::retire(move || drop(stale));
        }
        session.preview_merging = None;
        session.preview_rect = Some(rect);
        session.preview_builder = session.editor.begin_preview_snapshot(rect);
        session.preview_capture_failed = session.preview_builder.is_none();
        !session.preview_capture_failed
    })
}

pub(super) fn vp_preview_capture_pending_for_test() -> bool {
    with_session(false, |session| session.preview_builder.is_some())
}

/// Return whether another capture batch is needed before the worker can start.
pub(super) fn vp_preview_poll() -> bool {
    with_session(false, |session| {
        if let Some(frame) = session.preview.poll() {
            if session.editor.snapshot_is_current(frame.stamp) {
                if let Some(stale) = session.preview_ready.replace(frame) {
                    lifecycle::retire(move || drop(stale));
                }
            } else {
                lifecycle::retire(move || drop(frame));
                if let Some(rect) = session.preview_rect {
                    session.preview_builder = session.editor.begin_preview_snapshot(rect);
                    session.preview_capture_failed = session.preview_builder.is_none();
                }
            }
        }
        // Cap each event-loop turn at 512 KiB, retaining per-chunk revision checks.
        for _ in 0..128 {
            let Some(builder) = session.preview_builder.as_mut() else {
                break;
            };
            match builder.step(&session.editor, 4096) {
                Some(false) => {}
                Some(true) => {
                    let builder = session.preview_builder.take().expect("preview builder");
                    if let Some(snapshot) = builder.finish(&session.editor) {
                        session.preview.request(snapshot);
                    } else if let Some(rect) = session.preview_rect {
                        session.preview_builder = session.editor.begin_preview_snapshot(rect);
                        session.preview_capture_failed = session.preview_builder.is_none();
                    }
                    break;
                }
                None => {
                    session.preview_builder = session
                        .preview_rect
                        .and_then(|rect| session.editor.begin_preview_snapshot(rect));
                    session.preview_capture_failed = session.preview_builder.is_none();
                    break;
                }
            }
        }
        session.preview_builder.is_some()
    })
}

pub(super) fn vp_preview_busy() -> bool {
    with_session(false, |session| {
        session.preview_builder.is_some() || session.preview.busy()
    })
}

pub(super) fn vp_preview_failed() -> bool {
    with_session(false, |session| {
        session.preview_capture_failed || session.preview.failed()
    })
}

pub(super) fn vp_preview_ready() -> bool {
    with_session(false, |session| session.preview_ready.is_some())
}

impl Session {
    fn take_preview(&mut self) -> Option<super::worker::Frame> {
        let frame = self.preview_ready.take()?;
        if !self.editor.snapshot_is_current(frame.stamp) {
            lifecycle::retire(move || drop(frame));
            self.preview_builder = self
                .preview_rect
                .and_then(|rect| self.editor.begin_preview_snapshot(rect));
            self.preview_capture_failed = self.preview_builder.is_none();
            return None;
        }
        self.preview_merging = Some(frame.stamp);
        self.preview_taken_rect = Some(frame.rect);
        Some(frame)
    }
}

pub(super) fn vp_preview_take() -> cxx_qt_lib::QImage {
    with_session(cxx_qt_lib::QImage::default(), |session| {
        let Some(frame) = session.take_preview() else {
            return cxx_qt_lib::QImage::default();
        };
        let (Ok(w), Ok(h)) = (
            i32::try_from(frame.rect.width()),
            i32::try_from(frame.rect.height()),
        ) else {
            return cxx_qt_lib::QImage::default();
        };
        super::super::super::helpers_composite::rgba_image(frame.rgba, w, h)
    })
}

pub(super) fn vp_preview_taken_rect() -> Vec<i32> {
    with_session(Vec::new(), |session| {
        session
            .preview_taken_rect
            .take()
            .map_or_else(Vec::new, |r| {
                vec![r.x0, r.y0, r.width() as i32, r.height() as i32]
            })
    })
}

pub(super) fn vp_preview_present() -> bool {
    with_session(false, |session| {
        let Some(stamp) = session.preview_merging.take() else {
            return false;
        };
        if !session.editor.snapshot_is_current(stamp) {
            if let Some(rect) = session.preview_rect {
                session.preview_builder = session.editor.begin_preview_snapshot(rect);
                session.preview_capture_failed = session.preview_builder.is_none();
            }
            return false;
        }
        session.preview_rect = None;
        true
    })
}

pub(super) fn vp_preview_reap() -> bool {
    super::worker::reap()
}

pub(super) fn vp_geometry() -> Vec<i32> {
    with_session(Vec::new(), |s| {
        let (w, h) = s.editor.planes().size();
        vec![w as i32, h as i32]
    })
}

pub(super) fn vp_plane_count() -> i32 {
    with_session(0, |s| s.editor.planes().len() as i32)
}

pub(super) fn vp_plane_corners(index: i32) -> Vec<f64> {
    with_session(Vec::new(), |s| {
        plane_index(&s.editor, index).map_or_else(Vec::new, |i| flat(&s.editor.planes().corners(i)))
    })
}

pub(super) fn vp_plane_edge_nodes(index: i32) -> Vec<f64> {
    with_session(Vec::new(), |s| {
        plane_index(&s.editor, index)
            .map_or_else(Vec::new, |i| flat(&s.editor.planes().edge_nodes(i)))
    })
}

pub(super) fn vp_plane_validity(index: i32) -> i32 {
    with_session(1, |s| {
        plane_index(&s.editor, index).map_or(1, |i| s.editor.planes().validity(i).code())
    })
}

pub(super) fn vp_plane_grid_lines(index: i32) -> Vec<f64> {
    with_session(Vec::new(), |s| {
        plane_index(&s.editor, index).map_or_else(Vec::new, |i| {
            s.editor
                .planes()
                .grid_lines(i)
                .iter()
                .flat_map(|[a, b]| [a.0, a.1, b.0, b.1])
                .collect()
        })
    })
}

pub(super) fn vp_quad_validity(points: &[f64]) -> i32 {
    let Some(q) = pairs(points) else {
        return 1;
    };
    with_session(1, |s| s.editor.planes().quad_validity(&q).code())
}

pub(super) fn vp_create(points: &[f64]) -> i32 {
    let Some(q) = pairs(points) else {
        return -1;
    };
    with_session(-1, |s| s.editor.create(q) as i32)
}

pub(super) fn vp_active() -> i32 {
    with_session(-1, |s| s.editor.active().map_or(-1, |i| i as i32))
}

pub(super) fn vp_set_active(index: i32) {
    with_session((), |s| {
        let i = plane_index(&s.editor, index);
        s.editor.set_active(i);
    });
}

pub(super) fn vp_hit(x: f64, y: f64, tolerance: f64) -> Vec<i32> {
    with_session(Vec::new(), |s| {
        s.editor
            .hit((x, y), tolerance)
            .map_or_else(Vec::new, |(i, part)| {
                let (code, node) = match part {
                    VpPart::Corner(k) => (0, k as i32),
                    VpPart::Edge(k) => (1, k as i32),
                    VpPart::Inside => (2, -1),
                };
                vec![i as i32, code, node]
            })
    })
}

pub(super) fn vp_cycle(x: f64, y: f64) -> i32 {
    with_session(-1, |s| s.editor.cycle((x, y)).map_or(-1, |i| i as i32))
}

pub(super) fn vp_drag_begin(index: i32, part: i32, node: i32, mode: i32, x: f64, y: f64) -> bool {
    let k = usize::try_from(node).unwrap_or(0) % 4;
    let part = match part {
        0 => VpPart::Corner(k),
        1 => VpPart::Edge(k),
        _ => VpPart::Inside,
    };
    let mode = match mode {
        1 => VpDragMode::TearOff,
        2 => VpDragMode::Angle,
        _ => VpDragMode::Normal,
    };
    with_session(false, |s| {
        plane_index(&s.editor, index).is_some_and(|i| s.editor.begin(i, part, mode, (x, y)))
    })
}

pub(super) fn vp_drag_to(x: f64, y: f64) {
    with_session((), |s| s.editor.drag_to((x, y)));
}

pub(super) fn vp_drag_end() {
    with_session((), |s| s.editor.end());
}

pub(super) fn vp_grid_size() -> f64 {
    with_session(VP_DEFAULT_GRID, |s| {
        s.editor
            .active()
            .map_or(VP_DEFAULT_GRID, |i| s.editor.planes().grid(i))
    })
}

pub(super) fn vp_set_grid_size(size: f64) {
    if size.is_finite() {
        with_session((), |s| s.editor.set_grid(size));
    }
}

pub(super) fn vp_angle() -> f64 {
    with_session(0.0, |s| {
        s.editor
            .active()
            .and_then(|i| s.editor.planes().angle(i))
            .unwrap_or(0.0)
    })
}

pub(super) fn vp_angle_editable() -> bool {
    with_session(false, |s| {
        s.editor
            .active()
            .is_some_and(|i| s.editor.planes().angle_editable(i))
    })
}

pub(super) fn vp_set_angle(degrees: f64) -> bool {
    with_session(false, |s| s.editor.set_angle(degrees))
}

pub(super) fn vp_delete_active() -> bool {
    with_session(false, |s| s.editor.delete_active())
}

pub(super) fn vp_undo() -> bool {
    with_session(false, |s| s.editor.undo())
}

pub(super) fn vp_redo() -> bool {
    with_session(false, |s| s.editor.redo())
}

// Synchronous entry point used by direct bridge tests.
pub(super) fn vp_finish(mut view: Pin<&mut PictureView>, keep: bool, render_grids: bool) -> i32 {
    let session = SESSION.lock().unwrap_or_else(|e| e.into_inner()).take();
    let Some(Session { editor, frame, .. }) = session.filter(|_| keep) else {
        return 0;
    };
    let job = pictura_core::job::JobProgress::new();
    let Some((edit, planes)) = super::preparation::finish(editor, frame, render_grids, &job) else {
        return 0;
    };
    let planes = Arc::new(planes);
    if planes_changed(view.rust().session.vanishing_planes.as_deref(), &planes) == Some(true) {
        publish_planes(&mut view.as_mut().rust_mut(), planes.clone());
    }
    if edit.is_empty() {
        0
    } else {
        register_prepare(edit, planes, None, false) as i32
    }
}

fn planes_changed(previous: Option<&VpPlanes>, planes: &VpPlanes) -> Option<bool> {
    match previous {
        Some(previous) => previous.equals_cancellable(planes).map(|same| !same),
        None => Some(!planes.is_empty()),
    }
}

pub(in crate::cxxqt_object) struct PendingPlanes {
    pub metadata_revision: u64,
    pub planes: Arc<VpPlanes>,
}

pub(in crate::cxxqt_object) fn take_pending_planes(
    view: &PictureView,
    edit: &Arc<VpEdit>,
) -> Result<Option<PendingPlanes>, ()> {
    let mut store = store();
    let Some(kept) = store
        .kept
        .iter_mut()
        .find(|item| Arc::ptr_eq(&item.edit, edit))
    else {
        return Ok(None);
    };
    let Some(origin) = kept.origin.as_ref() else {
        return Ok(None);
    };
    if !origin.current(view) {
        return Err(());
    }
    let metadata_revision = origin.metadata_revision;
    kept.origin = None;
    Ok(kept.planes_changed.then(|| PendingPlanes {
        metadata_revision,
        planes: kept.planes.clone(),
    }))
}

pub(in crate::cxxqt_object) fn publish_planes(
    rust: &mut crate::cxxqt_object::state::PictureViewRust,
    planes: Arc<VpPlanes>,
) {
    let session = &mut rust.session;
    let old = session.vanishing_planes.replace(planes);
    if let Some(old) = old {
        lifecycle::retire(move || drop(old));
    }
    session.persisted_metadata_changed();
}

#[cfg(test)]
mod tests {
    use super::super::super::depth_refusal;
    use super::*;
    use pictura_core::{BitDepth, ColorMode, Document};
    use pictura_filters::VpCanvas;

    #[test]
    fn vp_stale_ready_restarts_capture() {
        let mut editor = VpEditor::new(VpPlanes::new(16, 16));
        editor.attach(
            VpCanvas::new(16, 16, 0, 0, vec![0; 16 * 16 * 4]).unwrap(),
            None,
            false,
        );
        let rect = VpRect {
            x0: 0,
            y0: 0,
            x1: 16,
            y1: 16,
        };
        let stamp = editor.begin_preview_snapshot(rect).unwrap().stamp();
        editor.invalidate();
        let mut session = Session {
            editor,
            frame: PsdRect {
                left: 0,
                top: 0,
                right: 16,
                bottom: 16,
            },
            origin: None,
            preview: super::super::worker::Scheduler::default(),
            preview_builder: None,
            preview_rect: Some(rect),
            preview_ready: Some(super::super::worker::Frame {
                stamp,
                rect,
                rgba: vec![0; 16 * 16 * 4],
            }),
            preview_taken_rect: None,
            preview_merging: None,
            preview_capture_failed: false,
        };
        assert!(session.take_preview().is_none());
        assert!(session.preview_builder.is_some());
        assert!(!session.preview_capture_failed);
        assert_eq!(session.preview_rect, Some(rect));
    }

    #[test]
    fn kept_edits_are_found_by_id_and_zero_draws_nothing() {
        assert!(vp_edit(0).unwrap().is_empty());
        let mut planes = VpPlanes::new(100, 100);
        planes.add([(10.0, 10.0), (90.0, 10.0), (90.0, 90.0), (10.0, 90.0)]);
        let lines = planes.rendered_grid(0.0, 0.0);
        let id = register(
            VpEdit {
                patch: None,
                lines: lines.clone(),
            },
            planes,
        );
        assert_eq!(vp_edit(id).unwrap().lines, lines);
        for _ in 0..KEPT {
            register(VpEdit::default(), VpPlanes::new(1, 1));
        }
        assert!(vp_edit(id).is_none(), "an evicted edit is refused");
    }

    #[test]
    fn commits_are_refused_off_eight_bit_rgb_and_gray() {
        let rgb8 = Document::new(4, 4, ColorMode::Rgb, BitDepth::Eight);
        let gray8 = Document::new(4, 4, ColorMode::Grayscale, BitDepth::Eight);
        let rgb16 = Document::new(4, 4, ColorMode::Rgb, BitDepth::Sixteen);
        let cmyk8 = Document::new(4, 4, ColorMode::Cmyk, BitDepth::Eight);
        for kind in ["adaptive-wide-angle", "vanishing-point"] {
            assert!(depth_refusal(kind, Some(&rgb8)).is_none());
            assert!(depth_refusal(kind, Some(&gray8)).is_none());
            assert!(depth_refusal(kind, Some(&rgb16)).is_some());
            assert!(depth_refusal(kind, Some(&cmyk8)).is_some());
            assert!(depth_refusal(kind, None).is_some());
        }
        assert!(depth_refusal("liquify", Some(&rgb16)).is_none());
        // Lens Correction also takes 16-bit, but not 32-bit, CMYK, or Lab.
        let gray16 = Document::new(4, 4, ColorMode::Grayscale, BitDepth::Sixteen);
        let rgb32 = Document::new(4, 4, ColorMode::Rgb, BitDepth::ThirtyTwo);
        let lab8 = Document::new(4, 4, ColorMode::Lab, BitDepth::Eight);
        let mut read16 = rgb8.clone();
        read16
            .source
            .set_native(Some(BitDepth::Sixteen), read16.source.planes().clone())
            .expect("valid source depth");
        let mut read32 = rgb8.clone();
        read32
            .source
            .set_native(Some(BitDepth::ThirtyTwo), read32.source.planes().clone())
            .expect("valid source depth");
        // A CMYK conversion keeps RGB working planes.
        let mut converted = rgb8.clone();
        converted
            .source
            .set_encoding(Some(ColorMode::Cmyk), None)
            .expect("valid source encoding");
        assert!(depth_refusal("adaptive-wide-angle", Some(&converted)).is_some());
        // Source depth without retained planes is a notice, not the current depth.
        for ok in [&rgb8, &gray8, &rgb16, &gray16, &read16, &read32] {
            assert!(depth_refusal("lens-correction", Some(ok)).is_none());
        }
        for refused in [&rgb32, &cmyk8, &lab8, &converted] {
            let reason = depth_refusal("lens-correction", Some(refused)).unwrap();
            assert!(reason.contains("8- or 16-bit"), "{reason}");
        }
        assert!(depth_refusal("lens-correction", None).is_some());
    }
}
