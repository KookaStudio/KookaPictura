//! The composite of a large Move commit, built off the GUI thread while the
//! canvas keeps presenting the drag preview (#1157).

use super::super::super::document_session::RepeatTransform;
use super::super::super::edit::Edit;
use super::super::super::helpers::layer_has_effects;
use super::super::super::helpers_composite::{composite_regions, RegionComposite};
use super::super::super::qobject::PictureView;
use super::super::super::{metrics, qobject, PictureViewRust};
use crate::cxxqt_object::pdf_export::import::ffi::VectorPlaceResult;
use crate::layer_target::LayerTarget;
use core::pin::Pin;
use cxx_qt::{CxxQtType, Threading};
use pictura_core::job::{self, JobProgress};
use pictura_core::{Document, PsdRect};
use std::sync::Arc;
use std::thread::JoinHandle;
use std::time::Duration;

/// The document and dirty-union size at which a Move commit leaves its
/// composite to a worker. Mirrors the deferred-pyramid threshold.
pub(in crate::cxxqt_object) const DEFERRED_MOVE_PIXELS: u64 = 16_000_000;

/// A Move commit's composite waiting for its worker.
#[derive(Clone, Debug, PartialEq, Eq)]
pub(in crate::cxxqt_object) struct DeferredComposite {
    pub(in crate::cxxqt_object) generation: u64,
    pub(in crate::cxxqt_object) label: String,
    pub(in crate::cxxqt_object) hint: Option<Vec<PsdRect>>,
    pub(in crate::cxxqt_object) rects: Vec<PsdRect>,
    pub(in crate::cxxqt_object) target: LayerTarget,
}

/// What a worker needs: the generation it answers, the document it reads, and
/// the dirty rectangles.
pub(in crate::cxxqt_object) struct CompositeJob {
    pub(in crate::cxxqt_object) generation: u64,
    pub(in crate::cxxqt_object) doc: Document,
    pub(in crate::cxxqt_object) rects: Vec<PsdRect>,
    pub(in crate::cxxqt_object) gpu_compute: bool,
    pub(in crate::cxxqt_object) delay_ms: u64,
}

/// The engine call and layer extents a deferred transform needs.
#[derive(Clone)]
pub(in crate::cxxqt_object) struct TransformSpec {
    /// Every layer the transform acts on (one, or a linked set).
    pub(in crate::cxxqt_object) paths: Vec<String>,
    pub(in crate::cxxqt_object) orig_rect: PsdRect,
    pub(in crate::cxxqt_object) apply: std::sync::Arc<dyn Fn(&mut Document) -> bool + Send + Sync>,
}

/// A transform engine running on a worker as a cancellable job (#1278). The
/// transform session stays live until the job lands, so a cancel resumes it.
pub(in crate::cxxqt_object) struct DeferredTransform {
    pub(in crate::cxxqt_object) label: String,
    pub(in crate::cxxqt_object) spec: TransformSpec,
    /// A lifted selection: the landing installs the whole merged document.
    pub(in crate::cxxqt_object) lifted: bool,
    pub(in crate::cxxqt_object) repeat: Option<RepeatTransform>,
    progress: Arc<JobProgress>,
    worker: Option<JoinHandle<Option<Document>>>,
}

impl Drop for DeferredTransform {
    fn drop(&mut self) {
        self.progress.cancel();
    }
}

/// Hold a finished engine for the test seam, ending early on a cancel.
fn hold_for_test(progress: &JobProgress, ms: u64) {
    let held = std::time::Instant::now();
    while held.elapsed() < Duration::from_millis(ms) && !progress.cancelled() {
        std::thread::sleep(Duration::from_millis(1));
    }
}

/// The blit a settle or a landing owes the shell. A blit over stale tiles
/// makes the canvas ask for the visible ones, which land on a worker.
pub(in crate::cxxqt_object) struct SettledMove {
    blit: Option<PsdRect>,
}

impl PictureViewRust {
    /// The dirty area of a Move commit on a large document, or `None` when the
    /// display is busy or the edit is not a bounded or full Move.
    fn large_move_area(&self, edit: &Edit) -> Option<u64> {
        let doc = self.session.doc.as_ref()?;
        if self.has_active_session()
            || self.session.pending_previews.any()
            || self.layers.solo().is_some()
        {
            return None;
        }
        let canvas = u64::from(doc.width) * u64::from(doc.height);
        let area = match edit {
            Edit::Regions { rects, .. } => rects.iter().map(rect_area).sum(),
            Edit::Full | Edit::Structural { damage: None } => canvas,
            _ => return None,
        };
        (canvas >= DEFERRED_MOVE_PIXELS && area > 0).then_some(area)
    }

    /// Whether a Move commit may leave its display tiles stale instead of
    /// compositing: a layered RGB document keeps no stored composite, so the
    /// visible tiles rebuild from the moved layers. Any area counts, because
    /// the display refresh leaves a region over its repair budget stale well
    /// below the deferred-composite threshold; a commit whose tiles stay
    /// current ends the wait at once. A test delay forces the deferred path so
    /// its pending-state behaviour stays covered.
    pub(in crate::cxxqt_object) fn should_leave_tiles(&self, edit: &Edit) -> bool {
        let Some(doc) = self.session.doc.as_ref() else {
            return false;
        };
        self.large_move_area(edit).is_some()
            && !doc.composite_is_authoritative()
            && self.injection.move_composite_delay() == 0
    }

    /// Whether a Move commit's composite should leave the GUI thread.
    pub(in crate::cxxqt_object) fn should_defer_move(&self, edit: &Edit) -> bool {
        if self.should_leave_tiles(edit) {
            return false;
        }
        self.large_move_area(edit)
            .is_some_and(|area| area >= DEFERRED_MOVE_PIXELS)
    }

    /// Leave the already-translated layer's composite to a worker. The job is
    /// parked on the view for the QObject to spawn after the transaction
    /// returns.
    pub(in crate::cxxqt_object) fn defer_move_composite(
        &mut self,
        label: &str,
        edit: &Edit,
    ) -> bool {
        let rects = match edit {
            Edit::Regions { rects, .. } => rects.clone(),
            Edit::Full | Edit::Structural { damage: None } => vec![self.canvas_rect()],
            _ => return false,
        };
        let Some(doc) = self.session.doc.snapshot() else {
            return false;
        };
        let hint = edit.history_hint().map(<[PsdRect]>::to_vec);
        let generation = self.deferred.composite_generation.wrapping_add(1);
        self.deferred.composite_generation = generation;
        // The move is committed even though its composite is not current yet.
        self.session.dirty = true;
        self.deferred.composite = Some(DeferredComposite {
            generation,
            label: label.to_string(),
            hint,
            rects: rects.clone(),
            target: self.layer_target.clone(),
        });
        self.deferred.pending_move_job = Some(CompositeJob {
            generation,
            doc,
            rects,
            gpu_compute: self.gpu_compute,
            delay_ms: self.injection.move_composite_delay(),
        });
        true
    }

    /// Start a transform engine on a worker; the session stays live until
    /// [`qobject::PictureView::transform_commit_finish`] lands or drops it.
    pub(in crate::cxxqt_object) fn defer_transform(
        &mut self,
        label: &str,
        spec: TransformSpec,
        lifted: bool,
        repeat: Option<RepeatTransform>,
    ) -> bool {
        let Some(mut doc) = self.session.doc.snapshot() else {
            return false;
        };
        let progress = JobProgress::new();
        progress.set_stages(spec.paths.len() as u64);
        let delay = self.injection.transform_delay();
        let worker = {
            let (progress, apply) = (progress.clone(), spec.apply.clone());
            std::thread::spawn(move || {
                job::run(&progress, || {
                    let applied = (apply)(&mut doc);
                    hold_for_test(&progress, delay);
                    applied
                })
                .ok()
                .filter(|applied| *applied)
                .map(|_| doc)
            })
        };
        self.deferred.transform = Some(DeferredTransform {
            label: label.to_string(),
            spec,
            lifted,
            repeat,
            progress,
            worker: Some(worker),
        });
        true
    }

    /// Whether a transform job is in flight or waiting to land.
    pub(in crate::cxxqt_object) fn transform_pending(&self) -> bool {
        self.deferred.transform.is_some()
    }

    /// Whether a transform job's worker is still running.
    pub(in crate::cxxqt_object) fn transform_commit_running(&self) -> bool {
        self.deferred
            .transform
            .as_ref()
            .and_then(|job| job.worker.as_ref())
            .is_some_and(|worker| !worker.is_finished())
    }

    /// Join a transform job and install its result, reporting the edit to
    /// commit; `None` after a cancel or an engine refusal, which leave the
    /// document and the session as they were.
    pub(in crate::cxxqt_object) fn land_transform(&mut self) -> Option<(String, Edit)> {
        let mut job = self.deferred.transform.take()?;
        let done = job.worker.take()?.join().ok().flatten()?;
        // Committed: the session ends without restoring a lift's `before`.
        drop(self.session.live.take_transform());
        self.session.last_transform = job.repeat.take();
        if job.lifted {
            self.session.doc.set(Some(done));
            // ponytail: CS6 carries the selection border through the
            // transform; it is dropped rather than left outlining old pixels.
            self.session.set_selection_in_place(None);
            return Some((job.label.clone(), Edit::Full));
        }
        let mut dirty = job.spec.orig_rect;
        {
            let doc = self.session.doc.as_mut()?;
            for path in &job.spec.paths {
                let layer = pictura_render::resolve_path(&done, path)?.clone();
                dirty = dirty.union(layer.rect);
                *pictura_render::resolve_path_mut(doc, path)? = layer;
            }
        }
        let edit = transform_edit(self, &job.spec.paths, dirty);
        Some((job.label.clone(), edit))
    }

    /// Patch a stored composite and fold each region into the display tiles
    /// and the damage account, returning their bounding box. With `defer`, a
    /// whole-document region on a large document leaves the tiles stale
    /// instead: repairing every cached level from it would stall the GUI
    /// thread, and only the visible tiles need rebuilding.
    fn apply_composite_regions(
        &mut self,
        regions: Vec<RegionComposite>,
        defer: bool,
    ) -> Option<PsdRect> {
        let large = self.session.doc.as_ref().is_some_and(|doc| {
            u64::from(doc.width) * u64::from(doc.height) > super::super::super::tiles::SYNC_PIXELS
        });
        let mut union: Option<PsdRect> = None;
        for mut region in regions {
            let whole = self
                .session
                .doc
                .as_ref()
                .is_some_and(|doc| region.is_whole(doc));
            if let Some(doc) = self.session.doc.as_mut() {
                let mut cache = pictura_render::DocumentComposite::new(doc);
                if whole {
                    cache.store(&region.raw);
                } else {
                    cache.patch(&region.raw, region.x0, region.y0);
                }
            }
            if defer && whole && large {
                self.invalidate_tiles();
                self.damage.mark(region.clipped);
                self.canvas_revision = self.canvas_revision.wrapping_add(1);
                self.sync_mask_solo_region(region.clipped);
            } else if let Some(srgb) = self.session.doc.as_ref().map(|doc| region.take_srgb(doc)) {
                self.apply_refreshed_region(region.x0, region.y0, region.clipped, srgb);
            }
            union = Some(union.map_or(region.clipped, |u| u.union(region.clipped)));
        }
        union
    }

    fn finish_move_composite(
        &mut self,
        pending: DeferredComposite,
        regions: Vec<RegionComposite>,
        defer_pyramid: bool,
    ) -> SettledMove {
        let blit = self.apply_composite_regions(regions, defer_pyramid);
        let target = pending.target;
        self.session.capture_move_without_bookkeeping(
            &target,
            &pending.label,
            pending.hint.as_deref(),
        );
        metrics::mark_composited();
        metrics::end_edit();
        SettledMove { blit }
    }

    /// Finish a pending Move composite synchronously, before a reader or
    /// writer runs.
    pub(in crate::cxxqt_object) fn settle_move_composite(&mut self) -> Option<SettledMove> {
        let pending = self.deferred.composite.take()?;
        self.deferred.pending_move_job = None;
        let Some(regions) = self
            .session
            .doc
            .as_ref()
            .map(|doc| composite_regions(doc, &pending.rects, self.gpu_compute))
        else {
            metrics::cancel_edit();
            return None;
        };
        Some(self.finish_move_composite(pending, regions, false))
    }

    /// Install a worker's result unless a settle or a later commit superseded
    /// it.
    pub(in crate::cxxqt_object) fn land_move_composite(
        &mut self,
        generation: u64,
        regions: Vec<RegionComposite>,
    ) -> Option<SettledMove> {
        if self.deferred.composite.as_ref().map(|d| d.generation) != Some(generation) {
            return None;
        }
        if self.session.doc.is_none() {
            self.cancel_move_composite();
            return None;
        }
        let pending = self.deferred.composite.take()?;
        Some(self.finish_move_composite(pending, regions, true))
    }

    /// Drop a pending Move composite or transform: its document is going away.
    pub(in crate::cxxqt_object) fn cancel_move_composite(&mut self) {
        self.deferred.pending_move_job = None;
        self.deferred.transform = None;
        self.drop_document_job();
        self.movement.set_lazy_pending(false);
        if self.deferred.composite.take().is_some() {
            metrics::cancel_edit();
        }
    }

    /// Whether a Move preview is still waiting for its composite or display
    /// tiles.
    pub(in crate::cxxqt_object) fn move_composite_pending(&self) -> bool {
        self.deferred.composite.is_some() || self.movement.lazy_pending()
    }

    /// A pending move is an undoable state even though its history entry has
    /// not been captured yet.
    pub(in crate::cxxqt_object) fn can_undo(&self) -> bool {
        if self.session.read_only() && !self.session.recheck_compatibility_on_restore {
            return false;
        }
        let pending = self.deferred.composite.is_some() || self.deferred.transform.is_some();
        self.session.history.can_undo() || (pending && self.session.history.count() > 0)
    }

    /// A new capture would truncate redo, so redo is unavailable while a move
    /// or transform is pending.
    pub(in crate::cxxqt_object) fn can_redo(&self) -> bool {
        (!self.session.read_only() || self.session.recheck_compatibility_on_restore)
            && self.deferred.composite.is_none()
            && self.deferred.transform.is_none()
            && self.session.history.can_redo()
    }
}

fn rect_area(rect: &PsdRect) -> u64 {
    u64::from(rect.width().max(0) as u32) * u64::from(rect.height().max(0) as u32)
}

/// The edit a transformed layer set needs: a bounded region, or the whole
/// document when a member's effects can spread outside its rect.
fn transform_edit(rust: &PictureViewRust, paths: &[String], dirty: PsdRect) -> Edit {
    if rust.session.doc.as_ref().is_some_and(|doc| {
        paths
            .iter()
            .any(|path| pictura_render::resolve_path(doc, path).is_some_and(layer_has_effects))
    }) {
        Edit::Full
    } else {
        Edit::regions(vec![dirty], false)
    }
}

impl qobject::PictureView {
    /// Composite a Move job on a worker and land it on the GUI thread. A
    /// destroyed view drops the result.
    pub(in crate::cxxqt_object) fn build_move_composite(self: Pin<&mut Self>, job: CompositeJob) {
        let qt_thread = self.as_ref().get_ref().qt_thread();
        std::thread::spawn(move || {
            let CompositeJob {
                generation,
                doc,
                rects,
                gpu_compute,
                delay_ms,
            } = job;
            let regions = composite_regions(&doc, &rects, gpu_compute);
            // Before landing, so a write does not copy planes nobody reads.
            drop(doc);
            if delay_ms > 0 {
                std::thread::sleep(Duration::from_millis(delay_ms));
            }
            qt_thread
                .queue(move |mut view| {
                    if let Some(settled) = view
                        .as_mut()
                        .rust_mut()
                        .land_move_composite(generation, regions)
                    {
                        view.as_mut().show_settled_move(settled);
                    }
                })
                .ok();
        });
    }

    /// Land a finished transform job: one history state and the deferred
    /// composite on success; nothing after a cancel, whose session resumes.
    pub(in crate::cxxqt_object) fn transform_commit_finish(mut self: Pin<&mut Self>) -> bool {
        let placing = self.rust().placement.pending().is_some();
        if placing
            && self
                .rust()
                .deferred
                .transform
                .as_ref()
                .is_some_and(|job| job.progress.cancelled())
        {
            self.as_mut().cancel_transform();
            return false;
        }
        let Some((label, edit)) = self.as_mut().rust_mut().land_transform() else {
            if placing {
                drop(self.as_mut().rust_mut().session.live.take_transform());
                self.as_mut().clear_transform_preview();
                self.as_mut()
                    .finish_vector_place(VectorPlaceResult::Refused);
            }
            return false;
        };
        if placing {
            if !self
                .as_mut()
                .finish_vector_place(VectorPlaceResult::Committed)
            {
                self.as_mut().clear_transform_preview();
                return false;
            }
        } else {
            self.as_mut().commit_transform_edit(&label, true, |_| edit);
        }
        if !self.rust().move_composite_pending() {
            self.as_mut().move_committed();
        }
        self.as_mut().clear_transform_preview();
        true
    }

    /// Finish a pending transform or Move composite before a reader or writer
    /// runs.
    pub(in crate::cxxqt_object) fn settle_pending_composite(mut self: Pin<&mut Self>) {
        if self.rust().movement.lazy_pending() {
            self.as_mut().finish_lazy_move();
        }
        // A caller that never ran the job window (the API, a test) waits here.
        if self.rust().transform_pending() {
            self.as_mut().transform_commit_finish();
            return;
        }
        if self.rust().document_job_pending() {
            self.as_mut().document_job_finish();
            return;
        }
        if let Some(settled) = self.as_mut().rust_mut().settle_move_composite() {
            self.as_mut().show_settled_move(settled);
        }
    }

    fn show_settled_move(mut self: Pin<&mut Self>, settled: SettledMove) {
        if let Some(rect) = settled.blit {
            if rect.width() > 0 && rect.height() > 0 {
                self.as_mut()
                    .region_damaged(rect.left, rect.top, rect.width(), rect.height());
            }
        }
        // A second drag may have started while this commit was on its worker;
        // its preview owns the canvas now.
        if !self.rust().movement.dragging() {
            self.as_mut().move_committed();
        }
    }
}

pub(in crate::cxxqt_object) fn move_composite_pending(view: &PictureView) -> bool {
    view.rust().move_composite_pending()
}

pub(in crate::cxxqt_object) fn move_composite_set_delay(mut view: Pin<&mut PictureView>, ms: u64) {
    view.as_mut()
        .rust_mut()
        .injection
        .set_move_composite_delay(ms);
}

pub(in crate::cxxqt_object) fn transform_pending(view: &PictureView) -> bool {
    view.rust().transform_pending()
}

pub(in crate::cxxqt_object) fn transform_commit_running(view: &PictureView) -> bool {
    view.rust().transform_commit_running()
}

pub(in crate::cxxqt_object) fn transform_commit_progress(view: &PictureView) -> i32 {
    view.rust()
        .deferred
        .transform
        .as_ref()
        .map_or(0, |job| job.progress.permille() as i32)
}

pub(in crate::cxxqt_object) fn transform_commit_cancel(view: Pin<&mut PictureView>) {
    if let Some(job) = view.rust().deferred.transform.as_ref() {
        job.progress.cancel();
    }
}

pub(in crate::cxxqt_object) fn transform_commit_finish(view: Pin<&mut PictureView>) -> bool {
    view.transform_commit_finish()
}

pub(in crate::cxxqt_object) fn transform_set_delay(mut view: Pin<&mut PictureView>, ms: u64) {
    view.as_mut().rust_mut().injection.set_transform_delay(ms);
}

#[derive(Default)]
pub(in crate::cxxqt_object) struct DeferredJobs {
    composite: Option<DeferredComposite>,
    transform: Option<DeferredTransform>,
    pending_move_job: Option<CompositeJob>,
    composite_generation: u64,
}
impl DeferredJobs {
    pub(in crate::cxxqt_object) fn take_move(&mut self) -> Option<CompositeJob> {
        self.pending_move_job.take()
    }
    pub(in crate::cxxqt_object) fn take_transform(&mut self) -> Option<DeferredTransform> {
        self.transform.take()
    }
    pub(in crate::cxxqt_object) fn compositing(&self) -> bool {
        self.composite.is_some()
    }
}

#[cfg(test)]
#[path = "tests.rs"]
mod tests;

#[cfg(test)]
#[path = "transform_job_tests.rs"]
mod transform_job_tests;
