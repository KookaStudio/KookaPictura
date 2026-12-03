use super::*;

use super::super::super::fade::FadeSnapshot;
use super::super::super::filter_map::filter_from_kind_params;
use super::super::super::geometry::{clamp_region, layer_has_effects};
use super::super::super::image_view::premultiplied_display_image;
use super::super::super::impl_filters::{cancel_filter_preview, pixel_filter_target, ActiveOp};
use super::super::super::presentation::{Dirty, Presentation, Rebuild};
use super::super::super::state::PictureViewRust;
use super::super::canvas_proxy::{pre_preview_sources, section_buffer};
use super::super::resolve_stack;
use crate::history::History;
use crate::layer_target::LayerTarget;
use core::pin::Pin;
use cxx_qt::CxxQtType;
use cxx_qt_lib::{QImage, QList, QString, QStringList};
use pictura_core::job::JobProgress;
use pictura_core::{Coverage, Document, Layer, PixelBuffer, PsdRect};
use pictura_error::{guard, Error, ErrorCode, OpStatus};
use pictura_filters::{Filter, FilterError};
use pictura_render::DocumentComposite;
use pictura_select::Selection;
use std::panic::AssertUnwindSafe;
use std::sync::Arc;
use std::thread::JoinHandle;
/// The background filter work a document has in flight.
#[derive(Default)]
pub(in crate::cxxqt_object) struct FilterJobs {
    preview: Option<ExactPreview>,
    retiring_preview: Option<JoinHandle<Option<Exact>>>,
    gallery: Option<gallery::GalleryJob>,
    gallery_sample: Option<gallery::GalleryJob>,
    commit: Option<CommitJob>,
    /// Decoded sources the open dialog's Smart Object previews share.
    pub(in crate::cxxqt_object::filter_tools) smart_sources:
        super::super::smart_source_cache::SmartSourceCache,
    /// Test seam: treat the render cache as cold.
    pub(in crate::cxxqt_object::filter_tools) force_cold_for_test: bool,
    pub(in crate::cxxqt_object) commit_status: OpStatus,
    panic_for_test: i32,
    #[cfg(test)]
    next_token_for_test: Option<Arc<JobProgress>>,
    preview_hold: Option<Arc<gui_test_support::Hold>>,
    commit_hold: Option<Arc<gui_test_support::Hold>>,
    /// Test seam: hold a finished exact preview before handing it over.
    pub(in crate::cxxqt_object) exact_delay_for_test: u64,
    /// Test seam: hold a finished commit before it lands.
    pub(in crate::cxxqt_object) commit_delay_for_test: u64,
}

impl Drop for FilterJobs {
    fn drop(&mut self) {
        self.cancel_all();
    }
}

/// What an exact preview filters and shows.
#[derive(Clone, PartialEq)]
pub(super) struct Request {
    source_state: SourceState,
    path: String,
    target: LayerTarget,
    filters: Vec<Filter>,
    region: PsdRect,
    scale: u64,
    mask_target: bool,
    smart_steps: Option<Vec<pictura_codec::FilterStep>>,
    quick_source: Option<quick_mask::QuickState>,
}

/// A filtered full-resolution layer and its reduced picture.
pub(super) struct Exact {
    layer: Layer,
    picture: PixelBuffer,
    source_state: SourceState,
    quick: Option<quick_mask::PreviewResult>,
}

/// The latest exact-preview request and the one worker serving requests:
/// a request that arrives while it runs waits, and only the latest is kept.
pub(super) struct ExactPreview {
    latest: Request,
    running: Option<(Request, JoinHandle<Option<Exact>>, Arc<JobProgress>)>,
    done: Option<(Request, Exact)>,
    failed: Option<Request>,
    delivered: bool,
}

impl ExactPreview {
    fn settled(&self) -> bool {
        self.done.as_ref().is_some_and(|(r, _)| *r == self.latest)
            || self.failed.as_ref() == Some(&self.latest)
    }
}

/// Where a commit's filtered layer comes from.
pub(super) enum Source {
    Filtered(Box<Layer>),
    Pending(PreviewHandle, Arc<JobProgress>),
    Filter,
}

type PreviewWorker = JoinHandle<Option<Exact>>;

/// Keep the worker recoverable until thread creation succeeds.
#[derive(Clone)]
pub(super) struct PreviewHandle(Arc<std::sync::Mutex<Option<PreviewWorker>>>);

impl PreviewHandle {
    fn new(worker: PreviewWorker) -> Self {
        Self(Arc::new(std::sync::Mutex::new(Some(worker))))
    }

    fn take(&self) -> PreviewWorker {
        self.0
            .lock()
            .unwrap_or_else(|e| e.into_inner())
            .take()
            .expect("unclaimed preview worker")
    }
}

impl Source {
    fn retained_handle(&self) -> Option<PreviewHandle> {
        match self {
            Self::Pending(handle, _) => Some(handle.clone()),
            _ => None,
        }
    }
}

pub(in crate::cxxqt_object) type SourceState = (u64, u64, u64, u64, u64, Option<u64>);

pub(super) struct CommitJob {
    handle: JoinHandle<Result<Committed, Error>>,
    token: Arc<JobProgress>,
    source_state: SourceState,
    quick_state: Option<quick_mask::QuickState>,
    deselect_on_commit: bool,
    vanishing_planes: Option<super::super::vanishing_point::PendingPlanes>,
    restore_composite: bool,
    last_filter: Option<(String, Vec<f64>)>,
    label: String,
}

/// A worker's commit: the new document and history, and what to refresh.
pub(super) struct Committed {
    doc: Document,
    history: History,
    refresh: WorkerRefresh,
    /// The effect's pre- and post-effect layers, for `Edit > Fade`.
    fade: Option<FadeSnapshot>,
    quick_mask: Option<Option<Selection>>,
}

pub(super) enum WorkerRefresh {
    Region {
        x0: i32,
        y0: i32,
        clipped: PsdRect,
        srgb: PixelBuffer,
    },
    Everywhere,
    QuickMask,
    Nothing,
}

/// The layer at `path` of `doc` with `op` applied.
pub(super) fn apply_op(
    doc: &Document,
    path: &str,
    op: &ActiveOp,
    mask: Option<&Coverage>,
    gpu: bool,
) -> Result<Layer, Error> {
    let mut layer = pictura_render::resolve_path(doc, path)
        .ok_or_else(|| Error::new(ErrorCode::InvalidArg, "the active layer no longer exists"))?
        .clone();
    match op {
        ActiveOp::Filter(filter) => {
            pictura_render::apply_filter(&mut layer, filter, mask, gpu).map_err(commit_error)?;
        }
        ActiveOp::Filters(filters) => {
            for filter in filters {
                pictura_render::apply_filter(&mut layer, filter, mask, gpu)
                    .map_err(commit_error)?;
            }
        }
        ActiveOp::Adjustment(adjustment) => {
            let rect = layer.rect;
            let mode = pictura_render::document_color_mode(doc).into();
            let native = pictura_render::adjustment_native_target(doc, path, adjustment)
                .map_err(commit_error)?;
            pictura_render::apply_adjustment_region_with_native(
                &mut layer, adjustment, mask, rect, None, mode, native,
            )
            .map_err(commit_error)?;
        }
        ActiveOp::ApplyImage(params) => {
            let rect = layer.rect;
            let target = pictura_render::ApplyImageTarget {
                origin: (0, 0),
                gray: false,
                native: pictura_render::apply_image_native(doc, path).map_err(commit_error)?,
            };
            pictura_render::apply_image_region(&mut layer, params, mask, rect, target)
                .map_err(commit_error)?;
        }
    }
    Ok(layer)
}

fn commit_error(error: FilterError) -> Error {
    let code = match &error {
        FilterError::Unsupported(_) => ErrorCode::Capability,
        FilterError::InvalidParams(_) | FilterError::Locked => ErrorCode::InvalidArg,
        FilterError::Cancelled => ErrorCode::Cancelled,
    };
    Error::with_source(code, error.to_string(), error)
}

fn filter_mask_layer(
    doc: &Document,
    path: &str,
    filters: &[Filter],
    selection: Option<&Coverage>,
) -> Result<Layer, Error> {
    let Some(mut mask) = pictura_render::mask_document(doc, path) else {
        check_job("mask-extract")?;
        return Err(Error::new(
            ErrorCode::InvalidArg,
            "the active layer has no mask",
        ));
    };
    let selection = match selection {
        Some(selection) => Some(
            selection
                .rebased(mask.rect.left, mask.rect.top)
                .ok_or_else(|| {
                    Error::new(ErrorCode::InvalidArg, "the selection cannot be rebased")
                })?,
        ),
        None => None,
    };
    let layer = mask
        .document
        .layers
        .first_mut()
        .ok_or_else(|| Error::new(ErrorCode::InvalidArg, "the mask has no layer"))?;
    for filter in filters {
        pictura_render::apply_filter(layer, filter, selection.as_ref(), false)
            .map_err(commit_error)?;
    }
    check_job("mask-writeback")?;
    let mut candidate = doc.clone();
    if !pictura_render::write_mask_back(&mut candidate, path, &mask.document, None) {
        check_job("mask-writeback-failed")?;
        return Err(Error::new(
            ErrorCode::Host,
            "could not allocate the mask edit",
        ));
    }
    check_job("mask-written")?;
    let owner = crate::cxxqt_object::hit_testing::mask_target_base(path);
    pictura_render::resolve_path(&candidate, owner)
        .cloned()
        .ok_or_else(|| Error::new(ErrorCode::InvalidArg, "the active layer no longer exists"))
}

/// Start a commit of `filters` on a worker. On refusal, return `false` and
/// record the reason in the filter session.
pub(in crate::cxxqt_object) fn commit_start(
    rust: &mut PictureViewRust,
    filters: Vec<Filter>,
    label: String,
    last_filter: Option<(String, Vec<f64>)>,
) -> bool {
    commit_op_start(rust, ActiveOp::Filters(filters), label, last_filter)
}

/// Start a commit of `op` on a worker. On refusal, return `false` and
/// record the reason in the filter session.
pub(in crate::cxxqt_object) fn commit_op_start(
    rust: &mut PictureViewRust,
    op: ActiveOp,
    label: String,
    last_filter: Option<(String, Vec<f64>)>,
) -> bool {
    rust.filter_jobs.commit_status = ErrorCode::InvalidArg.status();
    rust.filters.set_error(None);
    if rust.modal_transform_blocks_edit() {
        rust.filters
            .set_error(Some("a transform is pending".to_string()));
        return false;
    }
    if rust.filter_jobs.commit.is_some() {
        rust.filters
            .set_error(Some("a filter is already being applied".to_string()));
        return false;
    }
    let Some(closed) = start_filter_retirement(rust) else {
        return false;
    };
    let mask_path = crate::cxxqt_object::hit_testing::active_mask_target(rust);
    let mask_target = mask_path.is_some();
    let path = match mask_path {
        Some(path) => path,
        None => match pixel_filter_target(rust) {
            Some(path) => path,
            None => return false,
        },
    };
    let Some((doc, mask)) = pre_preview_sources(rust) else {
        return false;
    };
    let restore_composite = rust.session.live.filter_preview().is_some()
        || rust.session.live.mask_filter_preview().is_some();
    // The live layer goes back to its pre-preview pixels; the worker filters
    // the same pixels and its document replaces this one on finish.
    if let (Some(preview), Some(live)) = (
        rust.session.live.take_filter_preview(),
        rust.session.doc.as_mut(),
    ) {
        if let Some(layer) = pictura_render::resolve_path_mut(live, &preview.layer_path) {
            preview.baseline.restore(layer);
        }
    }
    if mask_target {
        let _ = cancel_filter_preview(rust);
    }
    rust.filters.set_proxy(None);
    let source_state = commit_source_state(rust);
    let mut preview = rust.filter_jobs.preview.take();
    let source = if let (ActiveOp::Filters(filters), Some(preview)) = (&op, preview.as_mut()) {
        if preview.done.as_ref().is_some_and(|(request, exact)| {
            request.quick_source.is_none()
                && request.path == path
                && request.target == rust.layer_target
                && request.filters == *filters
                && request.mask_target == mask_target
                && exact.source_state == source_state
        }) {
            Source::Filtered(Box::new(
                preview.done.take().expect("checked above").1.layer,
            ))
        } else if preview.running.as_ref().is_some_and(|(request, _, token)| {
            !token.cancelled()
                && request.quick_source.is_none()
                && request.path == path
                && request.target == rust.layer_target
                && request.filters == *filters
                && request.mask_target == mask_target
        }) {
            let (_, handle, token) = preview.running.take().expect("checked above");
            Source::Pending(PreviewHandle::new(handle), token)
        } else {
            Source::Filter
        }
    } else {
        Source::Filter
    };
    if let Some((_, handle, token)) = preview.and_then(|preview| preview.running) {
        rust.filter_jobs.retire_preview(handle, token);
    }
    let token = match &source {
        Source::Pending(_, token) => token.clone(),
        _ => rust.filter_jobs.new_token(),
    };
    if !matches!(&source, Source::Pending(..)) {
        let stages = match &op {
            ActiveOp::Filters(filters) => filters.len() as u64,
            _ => 1,
        };
        token.set_stages(stages);
    }
    let pending = source.retained_handle();
    let retiring = rust.filter_jobs.take_retiring_preview();
    let worker_retiring = retiring.clone();
    let worker_token = token.clone();
    let profile = pictura_core::job::profile::worker("filter-commit", &token);
    let gui_worker = rust
        .filter_jobs
        .commit_hold
        .as_ref()
        .map(|hold| hold.worker(&token));
    #[cfg(test)]
    let test_worker = test_support::worker(&token);
    let selection = rust.session.selection.clone();
    let target = rust.layer_target.clone();
    let mut history = rust.session.history.clone();
    // A cancellable commit cannot wait on an in-flight GPU dispatch.
    let gpu = false;
    let delay = rust.filter_jobs.commit_delay_for_test;
    let job_label = label.clone();
    let panic_for_test = std::mem::take(&mut rust.filter_jobs.panic_for_test);
    history.panic_after_truncation_for_test = panic_for_test == 2;
    let handle = if panic_for_test == 3 {
        Err(std::io::Error::other("injected thread spawn failure"))
    } else {
        std::thread::Builder::new()
            .name(crate::worker_threads::FILTER.into())
            .spawn(move || {
                let _profile = profile;
                let _gui_worker = gui_worker;
                #[cfg(test)]
                let _test_worker = test_worker;
                if let Some(retired) = worker_retiring {
                    let _ = retired.take().join();
                }
                // Wait for work retired by a previously closed document before
                // starting this document's filter. A live matching preview must
                // still be joined even if the new job is cancelled while waiting.
                let _ = closed.wait(&worker_token);
                // The worker owns this document and a separate history index over shared tiles.
                let committed = pictura_core::job::run(&worker_token, || {
                    guard(AssertUnwindSafe(|| {
                        commit(
                            doc,
                            history,
                            target,
                            &path,
                            op,
                            source,
                            mask,
                            mask_target,
                            source_state,
                            &selection,
                            &label,
                            gpu,
                            panic_for_test == 1,
                        )
                    }))
                })
                .unwrap_or_else(|_| {
                    Err(Error::new(ErrorCode::Cancelled, "the filter was cancelled"))
                });
                if delay > 0 {
                    std::thread::sleep(std::time::Duration::from_millis(delay));
                }
                committed
            })
    };
    let Ok(handle) = handle else {
        token.cancel();
        rust.filter_jobs.restore_retiring_preview(retiring);
        rust.filter_jobs.restore_retiring_preview(pending);
        rust.filter_jobs.commit_status = ErrorCode::Host.status();
        rust.filters
            .set_error(Some("could not start the filter worker".to_string()));
        return false;
    };
    rust.filter_jobs.commit_status = ErrorCode::Ok.status();
    rust.filter_jobs.commit = Some(CommitJob {
        handle,
        token,
        last_filter,
        source_state,
        quick_state: None,
        deselect_on_commit: false,
        vanishing_planes: None,
        restore_composite,
        label: job_label,
    });
    true
}

pub(in crate::cxxqt_object) fn commit_source_state(rust: &PictureViewRust) -> SourceState {
    (
        rust.session.document_generation,
        rust.session.content_revision,
        rust.non_preview_revision,
        rust.session.selection_revision,
        rust.session.history.revision(),
        rust.session.history.current_id(),
    )
}

#[allow(clippy::too_many_arguments)]
fn commit(
    mut doc: Document,
    mut history: History,
    target: LayerTarget,
    path: &str,
    op: ActiveOp,
    source: Source,
    mask: Option<Coverage>,
    mask_target: bool,
    source_state: SourceState,
    selection: &Option<Selection>,
    label: &str,
    gpu: bool,
    panic_in_engine_for_test: bool,
) -> Result<Committed, Error> {
    let owner = crate::cxxqt_object::hit_testing::mask_target_base(path);
    let original = pictura_render::resolve_path(&doc, owner).cloned();
    let layer = match source {
        Source::Filtered(layer) => {
            check_job("start")?;
            Ok(*layer)
        }
        Source::Pending(handle, _) => match handle.take().join() {
            Ok(Some(exact)) if exact.source_state == source_state => {
                check_job("commit-reused-preview")?;
                Ok(exact.layer)
            }
            Ok(Some(_)) if mask_target => match &op {
                ActiveOp::Filters(filters) => filter_mask_layer(&doc, path, filters, mask.as_ref()),
                _ => Err(Error::new(
                    ErrorCode::InvalidArg,
                    "unsupported mask operation",
                )),
            },
            Ok(Some(_)) => apply_op(&doc, path, &op, mask.as_ref(), gpu),
            Ok(None) if pictura_core::job::current().is_some_and(|job| job.cancelled()) => {
                Err(Error::new(ErrorCode::Cancelled, "the filter was cancelled"))
            }
            Ok(None) if mask_target => match &op {
                ActiveOp::Filters(filters) => filter_mask_layer(&doc, path, filters, mask.as_ref()),
                _ => Err(Error::new(
                    ErrorCode::InvalidArg,
                    "unsupported mask operation",
                )),
            },
            Ok(None) => apply_op(&doc, path, &op, mask.as_ref(), gpu),
            Err(payload) => {
                std::mem::forget(payload);
                Err(Error::new(
                    ErrorCode::Panic,
                    "the filter stopped unexpectedly",
                ))
            }
        },
        Source::Filter => {
            check_job("start")?;
            if mask_target {
                match &op {
                    ActiveOp::Filters(filters) => {
                        filter_mask_layer(&doc, path, filters, mask.as_ref())
                    }
                    _ => Err(Error::new(
                        ErrorCode::InvalidArg,
                        "unsupported mask operation",
                    )),
                }
            } else {
                apply_op(&doc, path, &op, mask.as_ref(), gpu)
            }
        }
    }?;
    check_job("filter-applied")?;
    if panic_in_engine_for_test {
        panic!("injected panic in adjustment engine work");
    }
    let (rect, effects) = (layer.rect, layer_has_effects(&layer));
    let slot = pictura_render::resolve_path_mut(&mut doc, owner)
        .ok_or_else(|| Error::new(ErrorCode::InvalidArg, "the active layer no longer exists"))?;
    *slot = layer;
    let fade = (!mask_target)
        .then_some(original)
        .flatten()
        .zip(pictura_render::resolve_path(&doc, path).cloned())
        .map(|(original, effected)| FadeSnapshot {
            path: path.to_string(),
            label: label.to_string(),
            original,
            effected,
        });
    // As `refresh_region` / `recomposite` do on the UI thread: a filter
    // changes only its layer's rect unless a layer effect spills past it.
    check_job("composite")?;
    let refresh = if effects {
        if doc.composite_is_authoritative() {
            let full = PsdRect {
                top: 0,
                left: 0,
                right: doc.width as i32,
                bottom: doc.height as i32,
            };
            let buffer = composite::composite(&doc, full)?;
            composite::store(&mut doc, &buffer)?;
        } else {
            DocumentComposite::new(&mut doc).refresh(pictura_render::CompositeScope::Full, false);
        }
        WorkerRefresh::Everywhere
    } else {
        match clamp_region(rect, doc.width, doc.height) {
            Some((x0, y0, w, h)) => {
                let clipped = PsdRect {
                    top: y0,
                    left: x0,
                    bottom: y0 + h as i32,
                    right: x0 + w as i32,
                };
                let buffer = composite::composite(&doc, clipped)?;
                let srgb = composite::display(&doc, &buffer)?;
                composite::patch(&mut doc, &buffer, x0, y0)?;
                let clipped = PsdRect {
                    top: y0,
                    left: x0,
                    bottom: y0 + h as i32,
                    right: x0 + w as i32,
                };
                WorkerRefresh::Region {
                    x0,
                    y0,
                    clipped,
                    srgb,
                }
            }
            None => WorkerRefresh::Nothing,
        }
    };
    check_job("history")?;
    history.capture_live(&mut doc, selection, &target, label);
    Ok(Committed {
        doc,
        history,
        refresh,
        fade,
        quick_mask: None,
    })
}

pub(super) fn commit_filters(
    mut view: Pin<&mut PictureView>,
    filters: Vec<Filter>,
    label: String,
    last_filter: Option<(String, Vec<f64>)>,
) -> bool {
    if view.rust().modal_transform_blocks_edit() {
        return false;
    }
    let mut rust = view.as_mut().rust_mut();
    let on_layer = matches!(filters[..], [Filter::Liquify { .. }])
        && super::super::liquify::quick_mask_layer_target(&rust);
    if rust.session.quick_mask.active && !on_layer {
        quick_mask::commit_start(&mut rust, filters, label, last_filter)
    } else {
        commit_start(&mut rust, filters, label, last_filter)
    }
}

pub(super) fn filter_commit_start(
    mut view: Pin<&mut PictureView>,
    kind: &QString,
    params: &QList<f64>,
    label: &QString,
) -> bool {
    let started = filter_commit_start_inner(view.as_mut(), kind, params, label);
    refuse_commit(view, started)
}

pub(super) fn refuse_commit(mut view: Pin<&mut PictureView>, started: bool) -> bool {
    if !started {
        {
            let mut rust = view.as_mut().rust_mut();
            if rust.filter_jobs.commit_status.is_ok() {
                rust.filter_jobs.commit_status = ErrorCode::InvalidArg.status();
            }
            let _ = cancel_filter_preview(&mut rust);
        }
        view.as_mut().recomposite();
    }
    started
}

pub(super) fn filter_commit_start_inner(
    mut view: Pin<&mut PictureView>,
    kind: &QString,
    params: &QList<f64>,
    label: &QString,
) -> bool {
    view.as_mut().rust_mut().filter_jobs.commit_status = ErrorCode::Ok.status();
    let kind = kind.to_string();
    if let Some(reason) = super::super::depth_refusal(&kind, view.rust().session.doc.as_ref())
        .or_else(|| super::super::native_target_refusal(view.rust()))
    {
        view.as_mut().rust_mut().filters.set_error(Some(reason));
        return false;
    }
    let params: Vec<f64> = params.into_iter().copied().collect();
    if !super::super::filter_params_allowed(&kind, &params, view.rust().session.doc.as_ref()) {
        return false;
    }
    if !view.rust().session.quick_mask.active
        && super::super::smart_apply::on_smart_object(view.rust())
    {
        let Some(step) = super::super::smart_apply::single_step(&kind, &params) else {
            view.as_mut()
                .rust_mut()
                .filters
                .set_error(Some(super::super::smart_apply::UNKEPT.into()));
            return false;
        };
        let mut rust = view.as_mut().rust_mut();
        return smart::commit_start(
            &mut rust,
            vec![step],
            false,
            label.to_string(),
            Some((kind, params)),
        );
    }
    let params = super::super::super::filter_map::commit_params(&kind, &params);
    let params = super::super::lens_blur_depths::commit_slots(&kind, view.rust(), &params);
    let Some(filter) = filter_from_kind_params(&kind, &params) else {
        view.as_mut().rust_mut().filters.set_error(Some(format!(
            "filter '{kind}' is not recognised or its parameters are wrong"
        )));
        return false;
    };
    let vanishing_planes = match &filter {
        Filter::VanishingPoint { edit } => {
            match super::super::vanishing_point::take_pending_planes(&view, edit) {
                Ok(planes) => planes,
                Err(()) => {
                    view.as_mut().rust_mut().filters.set_error(Some(
                        "the Vanishing Point source changed before apply".into(),
                    ));
                    return false;
                }
            }
        }
        _ => None,
    };
    let started = commit_filters(
        view.as_mut(),
        vec![filter],
        label.to_string(),
        Some((kind, params)),
    );
    if let Some(planes) = vanishing_planes.filter(|_| started) {
        let mut rust = view.as_mut().rust_mut();
        if let Some(commit) = rust.filter_jobs.commit.as_mut() {
            commit.vanishing_planes = Some(planes);
        }
    }
    started
}

pub(super) fn filter_stack_commit_start(
    mut view: Pin<&mut PictureView>,
    kinds: &QStringList,
    params: &QList<f64>,
    label: &QString,
) -> bool {
    let started = filter_stack_commit_start_inner(view.as_mut(), kinds, params, label);
    refuse_commit(view, started)
}

pub(super) fn filter_stack_commit_start_inner(
    mut view: Pin<&mut PictureView>,
    kinds: &QStringList,
    params: &QList<f64>,
    label: &QString,
) -> bool {
    view.as_mut().rust_mut().filter_jobs.commit_status = ErrorCode::Ok.status();
    if let Some(reason) = super::super::native_target_refusal(view.rust())
        .or_else(|| super::super::depth_refusal("cutout", view.rust().session.doc.as_ref()))
    {
        view.as_mut().rust_mut().filters.set_error(Some(reason));
        return false;
    }
    let params: Vec<f64> = params.into_iter().copied().collect();
    let kind_list: Vec<String> = QList::<QString>::from(kinds)
        .iter()
        .map(|k| k.to_string())
        .collect();
    if !view.rust().session.quick_mask.active
        && super::super::smart_apply::on_smart_object(view.rust())
    {
        let Some(steps) = super::super::smart_apply::stack_steps(&kind_list, &params) else {
            view.as_mut().rust_mut().filters.set_error(Some(
                "the gallery stack has an unknown filter or wrong parameters".into(),
            ));
            return false;
        };
        let mut rust = view.as_mut().rust_mut();
        return smart::commit_start(&mut rust, steps, true, label.to_string(), None);
    }
    match resolve_stack(kinds, &params) {
        Some(filters) if !filters.is_empty() => {
            commit_filters(view, filters, label.to_string(), None)
        }
        _ => {
            view.as_mut().rust_mut().filters.set_error(Some(
                "the gallery stack has an unknown filter or wrong parameters".to_string(),
            ));
            false
        }
    }
}

fn start_filter_retirement(rust: &mut PictureViewRust) -> Option<Arc<retirement::Retirement>> {
    let retire = retirement::current();
    if retire.ensure_ready() {
        Some(retire)
    } else {
        rust.filters
            .set_error(Some("could not start filter worker cleanup".into()));
        rust.filter_jobs.commit_status = ErrorCode::Host.status();
        None
    }
}

impl FilterJobs {
    fn new_token(&mut self) -> Arc<JobProgress> {
        #[cfg(test)]
        if let Some(token) = self.next_token_for_test.take() {
            return token;
        }
        JobProgress::new()
    }

    fn cancel_preview(&mut self) {
        if let Some(mut preview) = self.preview.take() {
            if let Some((_, handle, token)) = preview.running.take() {
                self.retire_preview(handle, token);
            }
            if preview.done.is_some() {
                retirement::enqueue(move || drop(preview));
            }
        }
    }

    fn retire_preview(&mut self, handle: JoinHandle<Option<Exact>>, token: Arc<JobProgress>) {
        token.cancel();
        self.keep_retiring_preview(handle);
    }

    fn keep_retiring_preview(&mut self, handle: PreviewWorker) {
        if let Some(previous) = self.retiring_preview.replace(handle) {
            retirement::enqueue(move || {
                let _ = previous.join();
            });
        }
    }

    fn take_retiring_preview(&mut self) -> Option<PreviewHandle> {
        self.retiring_preview.take().map(PreviewHandle::new)
    }

    fn restore_retiring_preview(&mut self, retired: Option<PreviewHandle>) {
        if let Some(handle) = retired {
            self.keep_retiring_preview(handle.take());
        }
    }

    pub(in crate::cxxqt_object) fn cancel_all(&mut self) {
        self.cancel_preview();
        self.smart_sources = Default::default();
        if let Some(worker) = self.retiring_preview.take() {
            retirement::enqueue(move || {
                let _ = worker.join();
            });
        }
        for gallery in [self.gallery.take(), self.gallery_sample.take()]
            .into_iter()
            .flatten()
        {
            gallery.retire();
        }
        if let Some(commit) = self.commit.take() {
            commit.token.cancel();
            retirement::enqueue(move || {
                let _ = commit.handle.join();
            });
            self.commit_status = ErrorCode::Cancelled.status();
        }
    }

    /// Whether a started commit is still running on its worker.
    pub(in crate::cxxqt_object) fn commit_running(&self) -> bool {
        self.commit
            .as_ref()
            .is_some_and(|job| !job.handle.is_finished())
    }
}

pub(super) use gui_test_support::{
    filter_commit_checkpoint_reached_by_id_for_test, filter_commit_hold_for_test,
    filter_commit_hold_id_for_test, filter_commit_release_from_any_thread_for_test,
    filter_commit_workers_stopped_by_id_for_test, filter_commit_workers_stopped_for_test,
    filter_gallery_thumbnail_started_for_test, filter_mask_bytes_for_test,
    filter_preview_checkpoint_reached, filter_preview_hold_for_test,
    filter_preview_hold_id_for_test, filter_preview_release_from_any_thread_for_test,
    filter_preview_workers_stopped,
};

/// Wait for the started commit and swap its document and history in, patching
/// level 0 for a bounded refresh. The presenter owns the rebuild, dirty,
/// revision, and notification. `Ok(None)` when no commit was running; `Err`
/// with the reason in `rust.filters.error()` when the worker refused.
pub(in crate::cxxqt_object) fn commit_finish(
    rust: &mut PictureViewRust,
) -> Result<Option<Presentation>, ()> {
    let Some(job) = rust.filter_jobs.commit.take() else {
        return Ok(None);
    };
    if commit_source_state(rust) != job.source_state
        || job.token.cancelled()
        || job
            .quick_state
            .as_ref()
            .is_some_and(|state| *state != quick_mask::source_state(rust))
        || job.vanishing_planes.as_ref().is_some_and(|update| {
            update.metadata_revision != rust.session.persisted_metadata_revision
        })
    {
        job.token.cancel();
        if !job.handle.is_finished() {
            let handle = job.handle;
            retirement::enqueue(move || {
                let _ = handle.join();
            });
        }
        quick_mask::restore_preview_if_unchanged(rust, job.quick_state.as_ref());
        rust.filter_jobs.commit_status = ErrorCode::Cancelled.status();
        return Err(());
    }
    let completed = job.handle.join().unwrap_or_else(|payload| {
        std::mem::forget(payload);
        Err(Error::new(
            ErrorCode::Panic,
            "the filter stopped unexpectedly",
        ))
    });
    if job.token.cancelled() {
        quick_mask::restore_preview_if_unchanged(rust, job.quick_state.as_ref());
        rust.filter_jobs.commit_status = ErrorCode::Cancelled.status();
        return Err(());
    }
    let committed = match completed {
        Ok(committed) => committed,
        Err(error) => {
            quick_mask::restore_preview_if_unchanged(rust, job.quick_state.as_ref());
            rust.filter_jobs.commit_status = error.code().status();
            rust.filters.set_error(Some(error.detail().to_owned()));
            return Err(());
        }
    };
    let Committed {
        doc,
        history,
        refresh,
        fade,
        quick_mask,
    } = committed;
    let published = job.token.commit_if_active(|| {
        let old_history = std::mem::replace(&mut rust.session.history, history);
        let old_doc = rust.session.doc.replace(doc);
        if quick_mask.is_none() && rust.session.quick_mask.active {
            // A layer commit under Quick Mask: undo and redo keep the mask.
            let coverage = rust.session.quick_mask.coverage.clone();
            rust.session.history.set_current_quick_mask(Some(coverage));
        }
        if job.deselect_on_commit {
            super::super::smart_apply::clear_selection_after_smart_filter(rust);
        }
        let old_session = if quick_mask.is_some() {
            rust.session.live.take_filter_preview_session()
        } else {
            None
        };
        let old_quick_mask = quick_mask
            .map(|coverage| std::mem::replace(&mut rust.session.quick_mask.coverage, coverage));
        (old_history, old_doc, old_quick_mask, old_session)
    });
    let Ok((old_history, old_doc, old_quick_mask, old_session)) = published else {
        quick_mask::restore_preview_if_unchanged(rust, job.quick_state.as_ref());
        rust.filter_jobs.commit_status = ErrorCode::Cancelled.status();
        return Err(());
    };
    drop((old_history, old_doc, old_quick_mask, old_session));
    if let Some(planes) = job.vanishing_planes {
        super::super::vanishing_point::publish_planes(rust, planes.planes);
    }
    rust.filter_jobs.commit_status = ErrorCode::Ok.status();
    let detail = job
        .last_filter
        .as_ref()
        .and_then(|(kind, params)| crate::history_log::filter_detail(kind, params));
    rust.session.history_log.edit(&job.label, detail.as_deref());
    if job.last_filter.is_some() {
        rust.filters.set_last(job.last_filter);
    }
    super::super::super::fade::clear(rust);
    if let Some(snapshot) = fade {
        super::super::super::fade::record_snapshot(rust, snapshot);
    }
    Ok(Some(match refresh {
        WorkerRefresh::Region {
            x0,
            y0,
            clipped,
            srgb,
        } => {
            rust.apply_refreshed_region(x0, y0, clipped, srgb);
            Presentation {
                regions: vec![clipped],
                rebuild: Rebuild::None,
                notify: false,
                dirty: Dirty::Set(true),
                revision: true,
                declaration: None,
            }
        }
        WorkerRefresh::Everywhere => Presentation {
            rebuild: Rebuild::Sync,
            notify: true,
            dirty: Dirty::Set(true),
            revision: true,
            ..Presentation::none()
        },
        WorkerRefresh::QuickMask => {
            rust.invalidate_quick_mask();
            Presentation {
                notify: true,
                dirty: Dirty::Set(true),
                revision: true,
                ..Presentation::none()
            }
        }
        WorkerRefresh::Nothing => Presentation {
            notify: true,
            dirty: Dirty::Set(true),
            revision: true,
            ..Presentation::none()
        },
    }))
}

#[cfg(test)]
pub(in crate::cxxqt_object) fn test_commit_finish(
    rust: &mut PictureViewRust,
) -> Option<Presentation> {
    let doc = rust.session.doc.snapshot()?;
    let history = rust.session.history.clone();
    let handle = std::thread::spawn(move || {
        Ok(Committed {
            doc,
            history,
            refresh: WorkerRefresh::Nothing,
            fade: None,
            quick_mask: None,
        })
    });
    rust.filter_jobs.commit = Some(CommitJob {
        handle,
        token: JobProgress::new(),
        last_filter: None,
        source_state: commit_source_state(rust),
        quick_state: None,
        deselect_on_commit: false,
        vanishing_planes: None,
        restore_composite: false,
        label: "Filter".into(),
    });
    commit_finish(rust).ok().flatten()
}

pub(super) fn filter_commit_finish(mut view: Pin<&mut PictureView>) -> bool {
    let restore_composite = view
        .rust()
        .filter_jobs
        .commit
        .as_ref()
        .is_some_and(|job| job.restore_composite);
    let landed = {
        let mut rust = view.as_mut().rust_mut();
        commit_finish(&mut rust)
    };
    match landed {
        Err(()) => {
            if restore_composite {
                view.as_mut().recomposite();
            } else {
                // Staged work and overlay previews leave the baseline composite intact.
                view.as_mut().changed();
            }
            return false;
        }
        Ok(Some(presentation)) => view.as_mut().present(presentation),
        Ok(None) => {}
    }
    view.rust().filter_jobs.commit_status.is_ok()
}

pub(super) fn filter_commit_status(view: &PictureView) -> u32 {
    view.rust().filter_jobs.commit_status.raw()
}

pub(super) fn filter_set_commit_panic_for_test(mut view: Pin<&mut PictureView>, stage: i32) {
    view.as_mut().rust_mut().filter_jobs.panic_for_test = stage;
}

#[allow(clippy::too_many_arguments)]
pub(super) fn filter_section_image(
    mut view: Pin<&mut PictureView>,
    kind: &QString,
    params: &QList<f64>,
    x: i32,
    y: i32,
    w: i32,
    h: i32,
) -> QImage {
    if super::super::native_target_refusal(view.rust()).is_some()
        || super::super::depth_refusal(&kind.to_string(), view.rust().session.doc.as_ref())
            .is_some()
    {
        return QImage::default();
    }
    let params: Vec<f64> = params.into_iter().copied().collect();
    if !super::super::filter_params_allowed(
        &kind.to_string(),
        &params,
        view.rust().session.doc.as_ref(),
    ) {
        return QImage::default();
    }
    let Some(filter) = filter_from_kind_params(&kind.to_string(), &params) else {
        return QImage::default();
    };
    let section = PsdRect {
        top: y,
        left: x,
        bottom: y + h.max(0),
        right: x + w.max(0),
    };
    let mut rust = view.as_mut().rust_mut();
    section_buffer(&mut rust, &filter, section).map_or_else(QImage::default, |buffer| {
        premultiplied_display_image(&buffer)
    })
}

pub(super) fn filter_cancel_profile_arm_for_test(scope: &QString, stage: &QString) -> bool {
    pictura_core::job::profile::arm(scope.to_string(), stage.to_string())
}

pub(super) fn filter_cancel_profile_sample_for_test() -> Vec<i64> {
    pictura_core::job::profile::sample()
}

pub(super) fn filter_cancel_profile_clear_for_test() {
    pictura_core::job::profile::clear();
}

pub(in crate::cxxqt_object) fn check_job(stage: &'static str) -> Result<(), Error> {
    let job = pictura_core::job::current();
    if let Some(job) = &job {
        gui_test_support::checkpoint(job, stage);
        pictura_core::job::profile::checkpoint(job, stage, 1);
    }
    #[cfg(test)]
    if let Some(job) = &job {
        if test_support::checkpoint(job, stage) {
            return Err(Error::new(ErrorCode::Cancelled, "the filter was cancelled"));
        }
    }
    if job.is_some_and(|job| job.cancelled()) {
        return Err(Error::new(ErrorCode::Cancelled, "the filter was cancelled"));
    }
    Ok(())
}

mod composite;
pub(in crate::cxxqt_object) use composite::{
    composite as filter_composite_buffer, display as filter_display_buffer,
};
mod gui_test_support;
pub(in crate::cxxqt_object) use gui_test_support::{
    checkpoint as workspace_preview_checkpoint, workspace_preview_hold,
};
mod quick_mask;
mod smart;
#[cfg(test)]
use crate::filter_cancel_test_support as test_support;
#[cfg(test)]
pub(in crate::cxxqt_object) use test_support::pause_once as workspace_pause_once;
mod gallery;
#[cfg(test)]
mod tests;
pub(in crate::cxxqt_object) use gallery::*;
mod commit_controls;
pub(in crate::cxxqt_object) use commit_controls::*;
mod preview;
mod retirement;
pub(in crate::cxxqt_object) use preview::*;
#[cfg(test)]
use preview::{exact_preview_start_target, filter_layer};
