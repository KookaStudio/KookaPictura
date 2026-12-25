use super::*;

mod workspace;
pub(in crate::cxxqt_object) use workspace::*;

use std::collections::VecDeque;
use std::sync::{Arc, LazyLock, Mutex};

use cxx_qt::CxxQtType;
use cxx_qt_lib::{QImage, QImageFormat, QString};
use pictura_core::{PixelBuffer, PsdRect};
use pictura_filters::{LiquifyBrush, LiquifyMesh, LiquifySource, LiquifyTool};
use pictura_select::Selection;

use super::super::super::hit_testing::mask_editing;
use super::super::super::image_view::rgba_image;
use super::super::super::layer_codec::active_pixel_layer;
use super::super::hidden_layer_region;
use super::super::jobs::{
    commit_source_state, filter_display_buffer, workspace_preview_checkpoint,
    workspace_preview_hold, SourceState,
};
use super::super::workspace_render::{Frame, Queue};
use pictura_render::planar::layer_buffer_within;

/// ponytail: the eight most recent meshes stay in memory for the process; a
/// Last Filter that names an older one is refused, and none survive a
/// restart unless Save Mesh wrote them to a file.
pub(super) const KEPT: usize = 8;

/// CS6's default History States: how many Liquify actions the dialog can undo.
pub(super) const UNDO_LIMIT: usize = 20;

pub(super) struct Store {
    next: u32,
    last: u32,
    meshes: VecDeque<(u32, Arc<LiquifyMesh>)>,
}

pub(super) static STORE: Mutex<Store> = Mutex::new(Store {
    next: 1,
    last: 0,
    meshes: VecDeque::new(),
});

pub(super) fn store() -> std::sync::MutexGuard<'static, Store> {
    STORE.lock().unwrap_or_else(|e| e.into_inner())
}

pub(super) fn register(mesh: LiquifyMesh) -> u32 {
    let mut store = store();
    let id = store.next;
    store.next = store.next.wrapping_add(1).max(1);
    if store.meshes.len() == KEPT {
        store.meshes.pop_front();
    }
    store.meshes.push_back((id, Arc::new(mesh)));
    store.last = id;
    id
}

/// The mesh `id` names. Id 0 — a dialog's default — is an identity mesh; an
/// id no longer kept is `None`.
pub(in crate::cxxqt_object) fn liquify_mesh(id: u32) -> Option<Arc<LiquifyMesh>> {
    if id == 0 {
        return Some(Arc::new(LiquifyMesh::new(1, 1)));
    }
    store()
        .meshes
        .iter()
        .find(|(kept, _)| *kept == id)
        .map(|(_, mesh)| mesh.clone())
}

/// The dialog's undo and redo stacks, each entry a whole mesh (distortion and
/// freeze mask).
#[derive(Default)]
pub(super) struct History {
    past: VecDeque<LiquifyMesh>,
    future: Vec<LiquifyMesh>,
}

impl History {
    /// Record the mesh as it was before an action; a new action drops the
    /// redo path.
    fn record(&mut self, mesh: LiquifyMesh) {
        self.past.push_back(mesh);
        if self.past.len() > UNDO_LIMIT {
            self.past.pop_front();
        }
        self.future.clear();
    }

    fn undo(&mut self, current: &mut LiquifyMesh) -> bool {
        let Some(previous) = self.past.pop_back() else {
            return false;
        };
        let now = std::mem::replace(current, previous);
        self.future.push(now);
        true
    }

    fn redo(&mut self, current: &mut LiquifyMesh) -> bool {
        let Some(next) = self.future.pop() else {
            return false;
        };
        let now = std::mem::replace(current, next);
        self.past.push_back(now);
        true
    }
}

pub(super) struct Session {
    mesh: LiquifyMesh,
    source: Arc<Mutex<LiquifySource>>,
    brush: LiquifyBrush,
    last: Option<[f64; 3]>,
    mask: Option<[u8; 3]>,
    /// The selection's bounding rectangle in layer coordinates, or `None`
    /// without a selection: the dialog's preview frame and the mesh's clip.
    clip: Option<PsdRect>,
    history: History,
    /// The mesh as it was when the current stroke began; the first dab that
    /// changes anything records it, so a whole stroke is one undo step.
    stroke_base: Option<LiquifyMesh>,
    /// The mesh the open Revert Reconstruction prompt previews from.
    reconstruct_base: Option<LiquifyMesh>,
}

pub(super) static SESSION: Mutex<Option<Session>> = Mutex::new(None);
static VIEWPORT: LazyLock<Mutex<Queue>> = LazyLock::new(|| Mutex::new(Queue::default()));
static GRID: LazyLock<Mutex<Queue<Vec<f64>>>> = LazyLock::new(|| Mutex::new(Queue::default()));
struct Backdrop {
    state: SourceState,
    target: String,
    frame: Frame,
}

static BACKDROP: LazyLock<Mutex<Queue<Backdrop>>> = LazyLock::new(|| Mutex::new(Queue::default()));

pub(super) fn with_session<R>(default: R, f: impl FnOnce(&mut Session) -> R) -> R {
    let mut guard = SESSION.lock().unwrap_or_else(|e| e.into_inner());
    guard.as_mut().map_or(default, f)
}

pub(super) fn rect_vec(r: Option<PsdRect>) -> Vec<i32> {
    r.map_or_else(Vec::new, |r| vec![r.left, r.top, r.width(), r.height()])
}

/// Record `before` when the action changed the mesh.
fn record_change(s: &mut Session, before: LiquifyMesh) {
    if s.mesh != before {
        s.history.record(before);
    }
}

/// The first change in a stroke commits the mesh as it was when the stroke
/// began; later dabs of the same stroke are the same undo step.
fn record_stroke(s: &mut Session) {
    if let Some(before) = s.stroke_base.take() {
        record_change(s, before);
    }
}

/// Run a whole-mesh action as one undo step.
fn edit_mesh(s: &mut Session, edit: impl FnOnce(&mut LiquifyMesh)) {
    s.stroke_base = None;
    let before = s.mesh.clone();
    edit(&mut s.mesh);
    record_change(s, before);
}

/// The session's processing rectangle in layer coordinates. `Ok(None)` is the
/// whole layer (no selection); `Ok(Some(rect))` is the selection's bounding
/// rectangle inside the layer; `Err(())` when a selection misses the layer or
/// covers nothing.
fn session_clip(selection: Option<&Selection>, layer: PsdRect) -> Result<Option<PsdRect>, ()> {
    let Some(selection) = selection else {
        return Ok(None);
    };
    let bounds = selection.bounds().ok_or(())?;
    let left = bounds.left.max(layer.left);
    let top = bounds.top.max(layer.top);
    let right = bounds.right.min(layer.right);
    let bottom = bounds.bottom.min(layer.bottom);
    if left >= right || top >= bottom {
        return Err(());
    }
    Ok(Some(PsdRect {
        left: left - layer.left,
        top: top - layer.top,
        right: right - layer.left,
        bottom: bottom - layer.top,
    }))
}

pub(super) const TOOLS: [LiquifyTool; 10] = [
    LiquifyTool::ForwardWarp,
    LiquifyTool::Reconstruct,
    LiquifyTool::Twirl,
    LiquifyTool::Pucker,
    LiquifyTool::Bloat,
    LiquifyTool::PushLeft,
    LiquifyTool::Mirror,
    LiquifyTool::Turbulence,
    LiquifyTool::Freeze,
    LiquifyTool::Thaw,
];

pub(super) fn liquify_begin(view: &PictureView) -> bool {
    let rust = view.rust();
    if mask_editing(rust) && !quick_mask_layer_target(rust) {
        return false;
    }
    let Some(doc) = rust.session.doc.as_ref() else {
        return false;
    };
    let Some(layer) = active_pixel_layer(doc, rust.layer_target.single()) else {
        return false;
    };
    let (w, h) = (layer.rect.width(), layer.rect.height());
    if w <= 0 || h <= 0 {
        return false;
    }
    let clip = match session_clip(rust.session.selection.as_ref(), layer.rect) {
        Ok(clip) => clip,
        Err(()) => return false,
    };
    let plane = w as usize * h as usize;
    // Planes are shared, not copied: the modal dialog never edits the layer.
    let channel = |id: i16| {
        layer
            .channels()
            .iter()
            .find(|c| c.id == id && c.data.len() == plane)
            .map(|c| c.data.clone())
    };
    let Some(c0) = channel(0) else {
        return false;
    };
    // A Grayscale layer carries one colour plane.
    let color = [
        c0.clone(),
        channel(1).unwrap_or_else(|| c0.clone()),
        channel(2).unwrap_or(c0),
    ];
    let mut mesh = LiquifyMesh::new(w as u32, h as u32);
    mesh.set_clip(clip);
    let session = Session {
        mesh,
        source: Arc::new(Mutex::new(LiquifySource::new(
            w as u32,
            h as u32,
            color,
            channel(-1),
        ))),
        brush: LiquifyBrush::new(LiquifyTool::ForwardWarp, 100.0),
        last: None,
        mask: None,
        clip,
        history: History::default(),
        stroke_base: None,
        reconstruct_base: None,
    };
    *SESSION.lock().unwrap_or_else(|e| e.into_inner()) = Some(session);
    true
}

pub(super) fn liquify_geometry() -> Vec<i32> {
    with_session(Vec::new(), |s| match s.clip {
        Some(c) => vec![c.width(), c.height()],
        None => vec![s.mesh.width() as i32, s.mesh.height() as i32],
    })
}

pub(super) fn liquify_origin() -> Vec<i32> {
    with_session(Vec::new(), |s| match s.clip {
        Some(c) => vec![c.left, c.top],
        None => vec![0, 0],
    })
}

pub(super) fn liquify_render_start(x: f64, y: f64, zoom: f64, w: i32, h: i32) -> bool {
    if w <= 0 || h <= 0 || !(zoom.is_finite() && zoom > 0.0) {
        return false;
    }
    let Some((source, mesh, mask)) =
        with_session(None, |s| Some((s.source.clone(), s.mesh.clone(), s.mask)))
    else {
        return false;
    };
    VIEWPORT
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .request(Box::new(move |job| {
            let mut frame = Frame::allocate(w, h, job)?;
            source
                .lock()
                .unwrap_or_else(|e| e.into_inner())
                .render_cancellable(
                    &mesh,
                    [x, y],
                    zoom,
                    (w as usize, h as usize),
                    &mut frame.rgba,
                    mask,
                )?;
            Some(frame)
        }))
}

pub(super) fn liquify_render_take() -> QImage {
    let frame = VIEWPORT.lock().unwrap_or_else(|e| e.into_inner()).poll();
    let Some(Frame {
        width,
        height,
        rgba,
    }) = frame
    else {
        return QImage::default();
    };
    // SAFETY: Frame::allocate supplies width*height premultiplied RGBA8888 bytes.
    unsafe {
        QImage::from_raw_bytes(
            rgba,
            width,
            height,
            QImageFormat::Format_RGBA8888_Premultiplied,
        )
    }
}

pub(super) fn liquify_render_busy() -> bool {
    VIEWPORT.lock().unwrap_or_else(|e| e.into_inner()).busy()
}

pub(super) fn liquify_grid_start(
    x0: f64,
    y0: f64,
    x1: f64,
    y1: f64,
    spacing: f64,
    step: f64,
) -> bool {
    let Some(mesh) = with_session(None, |s| Some(s.mesh.clone())) else {
        return false;
    };
    GRID.lock()
        .unwrap_or_else(|e| e.into_inner())
        .request(Box::new(move |job| {
            let points = mesh.grid_lines_cancellable([x0, y0, x1, y1], spacing, step)?;
            let mut result = Vec::new();
            result
                .try_reserve_exact(points.len().checked_mul(2)?)
                .ok()?;
            for chunk in points.chunks(512) {
                if job.cancelled() {
                    return None;
                }
                result.extend(chunk.iter().flatten().copied());
            }
            Some(result)
        }))
}

pub(super) fn liquify_grid_take() -> Vec<f64> {
    GRID.lock()
        .unwrap_or_else(|e| e.into_inner())
        .poll()
        .unwrap_or_default()
}

pub(super) fn liquify_grid_busy() -> bool {
    GRID.lock().unwrap_or_else(|e| e.into_inner()).busy()
}

pub(super) fn liquify_grid_cancel() {
    GRID.lock().unwrap_or_else(|e| e.into_inner()).cancel();
}

pub(super) fn liquify_backdrop_start(view: &PictureView, path: &QString) -> bool {
    let rust = view.rust();
    let Some(active) = rust.layer_target.single().map(str::to_string) else {
        return false;
    };
    let Some(mut doc) = rust.session.doc.snapshot() else {
        return false;
    };
    let Some(frame) = active_pixel_layer(&doc, Some(&active)).map(|l| l.rect) else {
        return false;
    };
    // The dialog shows the session's frame: the whole layer, or the active
    // selection's bounding rectangle inside it.
    let frame = match with_session(None, |s| s.clip) {
        Some(c) => PsdRect {
            left: frame.left + c.left,
            top: frame.top + c.top,
            right: frame.left + c.right,
            bottom: frame.top + c.bottom,
        },
        None => frame,
    };
    let state = commit_source_state(rust);
    let hold = workspace_preview_hold(view);
    let path = path.to_string();
    BACKDROP
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .request(Box::new(move |job| {
            let _hold = hold.as_ref().map(|hold| hold.worker(job));
            let picture = if path.is_empty() {
                hidden_layer_region(&mut doc, &active, frame)
                    .map(|(base, at)| (base, at.left, at.top))
            } else {
                active_pixel_layer(&doc, Some(&path)).and_then(|layer| {
                    let clipped = layer.rect.intersect(frame)?;
                    Some((
                        layer_buffer_within(layer, clipped)?,
                        clipped.left,
                        clipped.top,
                    ))
                })
            };
            let (buffer, left, top) = picture?;
            if job.cancelled() {
                return None;
            }
            let buffer = if path.is_empty() {
                filter_display_buffer(&doc, &buffer).ok()?
            } else {
                buffer
            };
            let mut output = Frame::allocate(frame.width(), frame.height(), job)?;
            place_in_frame(
                &buffer,
                left - frame.left,
                top - frame.top,
                frame,
                &mut output.rgba,
            )?;
            workspace_preview_checkpoint(job, "preview-filtered");
            (!job.cancelled()).then_some(Backdrop {
                state,
                target: active,
                frame: output,
            })
        }))
}

pub(super) fn liquify_backdrop_take(view: &PictureView) -> QImage {
    let result = BACKDROP.lock().unwrap_or_else(|e| e.into_inner()).poll();
    let Some(Backdrop {
        state,
        target,
        frame,
    }) = result
    else {
        return QImage::default();
    };
    let rust = view.rust();
    if state != commit_source_state(rust) || rust.layer_target.single() != Some(target.as_str()) {
        return QImage::default();
    }
    rgba_image(frame.rgba, frame.width, frame.height)
}

pub(super) fn liquify_backdrop_busy() -> bool {
    BACKDROP.lock().unwrap_or_else(|e| e.into_inner()).busy()
}

pub(super) fn liquify_backdrop_cancel() {
    BACKDROP.lock().unwrap_or_else(|e| e.into_inner()).cancel();
}

/// `buffer` (gray, gray+alpha, RGB or RGBA planes) placed at `(dx, dy)` in a
/// clear straight-alpha RGBA8 image the size of `frame`.
fn place_in_frame(
    buffer: &PixelBuffer,
    dx: i32,
    dy: i32,
    frame: PsdRect,
    out: &mut [u8],
) -> Option<()> {
    let (fw, fh) = (
        frame.width().max(0) as usize,
        frame.height().max(0) as usize,
    );
    let (bw, bh) = (buffer.width as usize, buffer.height as usize);
    let n = bw * bh;
    let channels = buffer.channels as usize;
    let job = pictura_core::job::current();
    for y in 0..fh {
        if job.as_ref().is_some_and(|job| job.cancelled()) {
            return None;
        }
        let sy = y as i64 - i64::from(dy);
        if sy < 0 || sy >= bh as i64 {
            continue;
        }
        for x in 0..fw {
            if x % 256 == 0 && job.as_ref().is_some_and(|job| job.cancelled()) {
                return None;
            }
            let sx = x as i64 - i64::from(dx);
            if sx < 0 || sx >= bw as i64 {
                continue;
            }
            let i = sy as usize * bw + sx as usize;
            let plane = |c: usize| buffer.data.sample(c * n + i).unwrap_or(0);
            let px = match channels {
                1 => [plane(0), plane(0), plane(0), 255],
                2 => [plane(0), plane(0), plane(0), plane(1)],
                3 => [plane(0), plane(1), plane(2), 255],
                _ => [plane(0), plane(1), plane(2), plane(3)],
            };
            out[(y * fw + x) * 4..(y * fw + x) * 4 + 4].copy_from_slice(&px);
        }
    }
    Some(())
}

#[allow(clippy::too_many_arguments)]
pub(super) fn liquify_set_brush(
    tool: i32,
    size: f64,
    density: f64,
    pressure: f64,
    rate: f64,
    jitter: f64,
    reverse: bool,
    pin_edges: bool,
) {
    with_session((), |s| {
        s.brush = LiquifyBrush {
            tool: TOOLS[(tool.max(0) as usize).min(TOOLS.len() - 1)],
            size,
            density,
            pressure,
            rate,
            jitter,
            reverse,
            pin_edges,
        };
    });
}

pub(super) fn liquify_stroke_begin(x: f64, y: f64, pressure: f64) -> Vec<i32> {
    with_session(Vec::new(), |s| {
        let p = [x, y, pressure];
        s.stroke_base = Some(s.mesh.clone());
        s.last = Some(p);
        let dirty = s.mesh.stroke_begin(&s.brush, p);
        if dirty.is_some() {
            record_stroke(s);
        }
        rect_vec(dirty)
    })
}

pub(super) fn liquify_stroke_to(x: f64, y: f64, pressure: f64) -> Vec<i32> {
    with_session(Vec::new(), |s| {
        let b = [x, y, pressure];
        let dirty = s.last.and_then(|a| s.mesh.stroke_to(&s.brush, a, b));
        s.last = Some(b);
        if dirty.is_some() {
            record_stroke(s);
        }
        rect_vec(dirty)
    })
}

pub(super) fn liquify_hold() -> Vec<i32> {
    with_session(Vec::new(), |s| {
        let dirty = s.last.and_then(|p| s.mesh.hold(&s.brush, p));
        if dirty.is_some() {
            record_stroke(s);
        }
        rect_vec(dirty)
    })
}

pub(super) fn liquify_undo() -> bool {
    with_session(false, |s| {
        s.stroke_base = None;
        s.history.undo(&mut s.mesh)
    })
}

pub(super) fn liquify_redo() -> bool {
    with_session(false, |s| {
        s.stroke_base = None;
        s.history.redo(&mut s.mesh)
    })
}

pub(super) fn liquify_restore_all() {
    with_session((), |s| edit_mesh(s, LiquifyMesh::restore_all));
}

pub(super) fn liquify_mask(op: i32) {
    with_session((), |s| {
        edit_mesh(s, |mesh| match op {
            0 => mesh.thaw_all(),
            1 => mesh.freeze_all(),
            _ => mesh.invert_freeze(),
        });
    });
}

pub(super) fn liquify_set_mask_overlay(show: bool, r: i32, g: i32, b: i32) {
    let byte = |v: i32| v.clamp(0, 255) as u8;
    with_session((), |s| s.mask = show.then(|| [byte(r), byte(g), byte(b)]));
}

pub(super) fn liquify_distorted() -> bool {
    with_session(false, |s| !s.mesh.is_identity())
}

pub(super) fn liquify_last_mesh_id() -> i32 {
    let id = store().last;
    if id != 0 && liquify_mesh(id).is_some() {
        id as i32
    } else {
        0
    }
}

/// Replace the session's distortion with `kept`, stretched to fit the layer.
/// The freeze mask stays.
fn install_mesh(s: &mut Session, kept: &LiquifyMesh, record: bool) -> bool {
    let mut mesh = kept.scaled_to(s.mesh.width(), s.mesh.height());
    mesh.copy_freeze_from(&s.mesh);
    // The session's selection decides where the mesh may act, not the one
    // the kept mesh was committed under.
    mesh.set_clip(s.clip);
    if record {
        edit_mesh(s, |current| *current = mesh);
    } else {
        // The dialog's initial mesh is where undo starts, not an action.
        s.stroke_base = None;
        s.history = History::default();
        s.mesh = mesh;
    }
    true
}

pub(super) fn liquify_load_mesh(id: i32, record: bool) -> bool {
    let kept = match u32::try_from(id) {
        Ok(id) if id != 0 => liquify_mesh(id),
        _ => None,
    };
    let Some(kept) = kept else {
        return false;
    };
    with_session(false, |s| install_mesh(s, &kept, record))
}

pub(super) fn liquify_finish(keep: bool) -> i32 {
    liquify_backdrop_cancel();
    liquify_grid_cancel();
    VIEWPORT.lock().unwrap_or_else(|e| e.into_inner()).cancel();
    let session = SESSION.lock().unwrap_or_else(|e| e.into_inner()).take();
    match session {
        Some(s) if keep && !s.mesh.is_identity() => register(s.mesh) as i32,
        _ => 0,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_backdrop_sits_at_its_offset_in_the_active_layers_frame() {
        let mut buffer = PixelBuffer::new(2, 1, 3);
        buffer.data.copy_from_slice(&[10, 20, 30, 40, 50, 60]);
        let frame = PsdRect {
            left: 0,
            top: 0,
            right: 3,
            bottom: 2,
        };
        let mut rgba = vec![0u8; 3 * 2 * 4];
        place_in_frame(&buffer, 1, 1, frame, &mut rgba).unwrap();
        // Row 0 and column 0 are clear; the two pixels land at (1,1), (2,1).
        assert!(rgba[..12].iter().all(|&v| v == 0));
        assert_eq!(&rgba[12..16], &[0, 0, 0, 0]);
        assert_eq!(&rgba[16..24], &[10, 30, 50, 255, 20, 40, 60, 255]);
    }

    #[test]
    fn kept_meshes_are_found_by_id_and_zero_is_identity() {
        assert!(liquify_mesh(0).unwrap().is_identity());
        let mut mesh = LiquifyMesh::new(10, 10);
        mesh.stroke_to(
            &LiquifyBrush::new(LiquifyTool::ForwardWarp, 8.0),
            [3.0, 5.0, 1.0],
            [7.0, 5.0, 1.0],
        );
        let id = register(mesh.clone());
        assert_eq!(*liquify_mesh(id).unwrap(), mesh);
        assert_eq!(liquify_last_mesh_id(), id as i32);
        for _ in 0..KEPT {
            register(LiquifyMesh::new(2, 2));
        }
        assert!(liquify_mesh(id).is_none(), "the oldest mesh is dropped");
    }

    fn layer(left: i32, top: i32, w: i32, h: i32) -> PsdRect {
        PsdRect {
            left,
            top,
            right: left + w,
            bottom: top + h,
        }
    }

    #[test]
    fn session_clip_refuses_a_selection_off_the_layer() {
        let layer_rect = layer(20, 10, 40, 30);
        // No selection: the whole layer.
        assert_eq!(session_clip(None, layer_rect), Ok(None));
        // A selection wider than an offset layer is its intersection, in layer
        // coordinates.
        let covering = Selection::rect(100, 100, 0, 0, 100, 100);
        assert_eq!(
            session_clip(Some(&covering), layer_rect),
            Ok(Some(layer(0, 0, 40, 30)))
        );
        // A selection inside an offset layer moves with the layer origin.
        let inner = Selection::rect(100, 100, 30, 20, 10, 5);
        assert_eq!(
            session_clip(Some(&inner), layer_rect),
            Ok(Some(layer(10, 10, 10, 5)))
        );
        // A selection that misses the layer, or covers nothing, refuses.
        let off = Selection::rect(100, 100, 70, 60, 10, 10);
        assert_eq!(session_clip(Some(&off), layer_rect), Err(()));
        let empty = Selection::none(100, 100);
        assert_eq!(session_clip(Some(&empty), layer_rect), Err(()));
    }

    #[test]
    fn history_undoes_and_redoes_one_action_at_a_time() {
        let identity = LiquifyMesh::new(8, 8);
        let mut frozen = identity.clone();
        frozen.freeze_all();
        let mut history = History::default();
        history.record(identity.clone());
        let mut current = frozen.clone();
        assert!(history.undo(&mut current));
        assert_eq!(current, identity);
        assert!(history.redo(&mut current));
        assert_eq!(current, frozen);
        assert!(!history.redo(&mut current));
        // A new action after undo drops the redo path.
        assert!(history.undo(&mut current));
        history.record(frozen.clone());
        assert!(!history.redo(&mut current));
    }

    #[test]
    fn history_keeps_a_bounded_undo_stack() {
        let mut history = History::default();
        for _ in 0..UNDO_LIMIT + 5 {
            history.record(LiquifyMesh::new(2, 2));
        }
        assert_eq!(history.past.len(), UNDO_LIMIT);
        let mut current = LiquifyMesh::new(2, 2);
        for _ in 0..UNDO_LIMIT {
            assert!(history.undo(&mut current));
        }
        assert!(!history.undo(&mut current));
    }
}
