//! Incremental detached canvas snapshots for workspace previews.

#![allow(clippy::linkedlist)]

use std::collections::LinkedList;
use std::sync::{Mutex, OnceLock};

use super::canvas::{Canvas, Rect};
use super::editor::VpEditor;

/// Identity and revision of a detached workspace snapshot.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct SnapshotStamp {
    identity: u64,
    revision: u64,
}

/// A bounded copy of the active layer's intersection with one requested rect.
pub struct CanvasSnapshotBuilder {
    identity: u64,
    revision: u64,
    rect: Rect,
    chunks: LinkedList<Vec<u8>>,
    copied: usize,
    length: usize,
}

/// Detached bytes which can be materialized on a cancellable worker.
pub struct CanvasSnapshot {
    rect: Rect,
    chunks: LinkedList<Vec<u8>>,
    length: usize,
}

impl VpEditor {
    /// Whether a detached preview still describes this editor's current pixels.
    pub fn snapshot_is_current(&self, stamp: SnapshotStamp) -> bool {
        self.preview_identity == stamp.identity && self.preview_revision == stamp.revision
    }

    /// Begin capturing a detached crop. Edits invalidate the builder.
    pub fn begin_canvas_snapshot(&self, requested: Rect) -> Option<CanvasSnapshotBuilder> {
        let retouch = self.retouch.as_ref()?;
        let rect = requested.intersect(retouch.canvas.bounds());
        let length = rect.width().checked_mul(rect.height())?.checked_mul(4)?;
        Some(CanvasSnapshotBuilder {
            identity: self.preview_identity,
            revision: self.preview_revision,
            rect,
            chunks: LinkedList::new(),
            copied: 0,
            length,
        })
    }
}

impl CanvasSnapshotBuilder {
    /// Copy at most `max_bytes` (and at most 4096); `None` means invalidated.
    pub fn step(&mut self, editor: &VpEditor, max_bytes: usize) -> Option<bool> {
        if editor.preview_identity != self.identity || editor.preview_revision != self.revision {
            return None;
        }
        let canvas = &editor.retouch.as_ref()?.canvas;
        let mut remaining = max_bytes
            .min(4096)
            .min(self.length.saturating_sub(self.copied));
        let mut chunk = Vec::with_capacity(remaining);
        let row_bytes = self.rect.width().checked_mul(4)?;
        while remaining > 0 {
            let row = self.copied / row_bytes;
            let col = self.copied % row_bytes;
            let count = remaining.min(row_bytes - col);
            let x = usize::try_from(self.rect.x0 - canvas.ox).ok()?;
            let y = usize::try_from(self.rect.y0 - canvas.oy)
                .ok()?
                .checked_add(row)?;
            let start = y
                .checked_mul(canvas.width)?
                .checked_add(x)?
                .checked_mul(4)?
                .checked_add(col)?;
            chunk.extend_from_slice(canvas.rgba.get(start..start.checked_add(count)?)?);
            self.copied += count;
            remaining -= count;
        }
        if !chunk.is_empty() {
            self.chunks.push_back(chunk);
        }
        (editor.preview_identity == self.identity && editor.preview_revision == self.revision)
            .then_some(self.copied == self.length)
    }

    /// Identity and revision to verify again before publishing a worker result.
    pub fn stamp(&self) -> SnapshotStamp {
        SnapshotStamp {
            identity: self.identity,
            revision: self.revision,
        }
    }

    /// Bytes copied so far, for scheduling and progress.
    pub fn copied(&self) -> usize {
        self.copied
    }

    /// Return the detached crop only if capture completed without an edit.
    pub fn finish(mut self, editor: &VpEditor) -> Option<CanvasSnapshot> {
        if editor.preview_identity != self.identity
            || editor.preview_revision != self.revision
            || self.copied != self.length
        {
            return None;
        }
        Some(CanvasSnapshot {
            rect: self.rect,
            chunks: std::mem::take(&mut self.chunks),
            length: self.length,
        })
    }
}

impl CanvasSnapshot {
    /// Materialize on a worker; no partial canvas is returned on cancellation.
    pub fn into_canvas_cancellable(mut self) -> Option<Canvas> {
        let job = crate::cancel::current();
        let mut bytes = Vec::with_capacity(self.length);
        let mut chunks = std::mem::take(&mut self.chunks);
        while !chunks.is_empty() {
            if (!bytes.is_empty()
                && crate::cancel::checkpoint(job.as_ref(), "vp-snapshot-copy", bytes.len() as u64))
                || crate::cancel::cancelled(job.as_ref())
            {
                retire(&mut chunks);
                return None;
            }
            let chunk = chunks.pop_front().expect("nonempty snapshot");
            bytes.extend_from_slice(&chunk);
        }
        if crate::cancel::cancelled(job.as_ref()) {
            return None;
        }
        Canvas::new(
            self.rect.width(),
            self.rect.height(),
            self.rect.x0,
            self.rect.y0,
            bytes,
        )
    }
}

fn retired() -> &'static Mutex<LinkedList<LinkedList<Vec<u8>>>> {
    static RETIRED: OnceLock<Mutex<LinkedList<LinkedList<Vec<u8>>>>> = OnceLock::new();
    RETIRED.get_or_init(|| Mutex::new(LinkedList::new()))
}

fn retire(chunks: &mut LinkedList<Vec<u8>>) {
    if !chunks.is_empty() {
        retired()
            .lock()
            .unwrap_or_else(|e| e.into_inner())
            .push_back(std::mem::take(chunks));
    }
}

impl Drop for CanvasSnapshotBuilder {
    fn drop(&mut self) {
        retire(&mut self.chunks);
    }
}

impl Drop for CanvasSnapshot {
    fn drop(&mut self) {
        retire(&mut self.chunks);
    }
}

/// Release at most `max_chunks` retired snapshot chunks; returns true when empty.
type RetiredPlanes = LinkedList<LinkedList<super::planes::PlaneChunk>>;

fn retired_planes() -> &'static Mutex<RetiredPlanes> {
    static RETIRED: OnceLock<Mutex<RetiredPlanes>> = OnceLock::new();
    RETIRED.get_or_init(|| Mutex::new(LinkedList::new()))
}

pub(super) fn retire_planes(chunks: &mut LinkedList<super::planes::PlaneChunk>) {
    if !chunks.is_empty() {
        retired_planes()
            .lock()
            .unwrap_or_else(|e| e.into_inner())
            .push_back(std::mem::take(chunks));
    }
}

pub fn reap_canvas_snapshots(max_chunks: usize) -> bool {
    let mut pixels = retired().lock().unwrap_or_else(|e| e.into_inner());
    let mut planes = retired_planes().lock().unwrap_or_else(|e| e.into_inner());
    let (pixels_empty, used) = reap_chunks(&mut pixels, max_chunks);
    let (planes_empty, _) = reap_chunks(&mut planes, max_chunks.saturating_sub(used));
    pixels_empty && planes_empty
}

pub(super) fn reap_chunks<T>(
    list: &mut LinkedList<LinkedList<T>>,
    max_chunks: usize,
) -> (bool, usize) {
    let mut used = 0;
    for _ in 0..max_chunks {
        let Some(chunks) = list.front_mut() else {
            break;
        };
        let _ = chunks.pop_front();
        used += 1;
        if chunks.is_empty() {
            list.pop_front();
        }
    }
    (list.is_empty(), used)
}

/// Incremental capture of the pixels and presentation state needed by one preview.
pub struct PreviewSnapshotBuilder {
    stamp: SnapshotStamp,
    requested: Rect,
    canvas: CanvasSnapshotBuilder,
    planes: super::planes::PlaneSnapshotBuilder,
    planes_done: bool,
    floating: Option<super::float::Floating>,
    marquee: Option<super::float::Marquee>,
    options: super::tools::MarqueeOptions,
    backdrop: Option<std::sync::Arc<Vec<u8>>>,
}

/// Detached preview state, ready for worker-side materialization.
pub struct PreviewSnapshot {
    stamp: SnapshotStamp,
    requested: Rect,
    canvas: CanvasSnapshot,
    planes: super::planes::PlaneSnapshot,
    floating: Option<super::float::Floating>,
    marquee: Option<super::float::Marquee>,
    options: super::tools::MarqueeOptions,
    backdrop: Option<std::sync::Arc<Vec<u8>>>,
}

impl VpEditor {
    /// Begin capturing a dirty preview region without detaching live edits.
    pub fn begin_preview_snapshot(&self, requested: Rect) -> Option<PreviewSnapshotBuilder> {
        let retouch = self.retouch.as_ref()?;
        let canvas = self.begin_canvas_snapshot(requested)?;
        Some(PreviewSnapshotBuilder {
            stamp: canvas.stamp(),
            requested,
            canvas,
            planes: self.state.planes.begin_snapshot(),
            planes_done: false,
            floating: self.state.float.clone(),
            marquee: self.state.marquee,
            options: retouch.marquee,
            backdrop: retouch.backdrop.clone(),
        })
    }
}

impl PreviewSnapshotBuilder {
    /// Copy at most 32 planes or 4096 pixel bytes; `None` means invalidated.
    pub fn step(&mut self, editor: &VpEditor, max_bytes: usize) -> Option<bool> {
        if !editor.snapshot_is_current(self.stamp) {
            return None;
        }
        if !self.planes_done {
            self.planes_done = self.planes.step(&editor.state.planes, 32)?;
            if !editor.snapshot_is_current(self.stamp) {
                return None;
            }
            return Some(false);
        }
        self.canvas.step(editor, max_bytes)
    }

    pub fn stamp(&self) -> SnapshotStamp {
        self.stamp
    }

    pub fn finish(self, editor: &VpEditor) -> Option<PreviewSnapshot> {
        if !editor.snapshot_is_current(self.stamp) || !self.planes_done {
            return None;
        }
        let Self {
            stamp,
            requested,
            canvas,
            planes,
            floating,
            marquee,
            options,
            backdrop,
            ..
        } = self;
        Some(PreviewSnapshot {
            stamp,
            requested,
            canvas: canvas.finish(editor)?,
            planes: planes.finish()?,
            floating,
            marquee,
            options,
            backdrop,
        })
    }
}

impl PreviewSnapshot {
    pub fn stamp(&self) -> SnapshotStamp {
        self.stamp
    }

    /// Rebuild a preview-only editor on the worker, without copying its backdrop.
    pub fn into_editor_cancellable(self) -> Option<(VpEditor, Rect)> {
        let Self {
            requested,
            canvas,
            planes,
            floating,
            marquee,
            options,
            backdrop,
            ..
        } = self;
        let planes = planes.into_planes_cancellable()?;
        let canvas = canvas.into_canvas_cancellable()?;
        let mut editor = VpEditor::new(planes);
        editor.state.float = floating;
        editor.state.marquee = marquee;
        editor.attach_preview_snapshot(canvas, backdrop, options);
        Some((editor, requested))
    }
}
