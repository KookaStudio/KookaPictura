use super::*;

use super::super::super::document_session::{
    FilterPreview, PreviewBaseline, PreviewSource, SessionKind,
};
use super::super::super::filter_tools::jobs::commit_op_start;
use super::super::super::geometry::{clamp_region, layer_has_effects};
use super::super::super::impl_filters::{cancel_filter_preview, pixel_filter_target, ActiveOp};
use super::super::super::presentation::{Dirty, Presentation, Rebuild};
use super::super::super::state::PictureViewRust;
use super::super::decode;
use core::pin::Pin;
use cxx_qt::CxxQtType;
use cxx_qt_lib::QString;
use pictura_core::Coverage;
use pictura_core::{layer_pixel_locked, Document, Layer, PsdRect};
use pictura_render::Adjustment;
use pictura_render::DocumentComposite;
use std::thread::JoinHandle;
use std::time::Duration;

/// The adjustment dialog work a document has in flight.
#[derive(Default)]
pub(in crate::cxxqt_object) struct AdjustJobs {
    preview: Option<AdjustPreview>,
    /// Test seam: hold a finished preview before handing it over.
    pub(in crate::cxxqt_object) delay_for_test: u64,
}

impl AdjustJobs {
    /// Drop the pending preview; a running worker finishes unobserved.
    pub(in crate::cxxqt_object) fn cancel(&mut self) {
        self.preview = None;
    }

    /// Whether an adjustment dialog preview is in flight or delivered.
    pub(in crate::cxxqt_object) fn preview_active(&self) -> bool {
        self.preview.is_some()
    }
}

#[derive(Clone, PartialEq)]
pub(super) struct AdjustRequest {
    path: String,
    adjustment: Adjustment,
}

pub(super) struct AdjustPreview {
    latest: AdjustRequest,
    running: Option<(AdjustRequest, JoinHandle<Option<AdjustResult>>)>,
    done: Option<(AdjustRequest, AdjustResult)>,
    failed: Option<AdjustRequest>,
    delivered: bool,
}

impl AdjustPreview {
    fn settled(&self) -> bool {
        self.done
            .as_ref()
            .is_some_and(|(request, _)| *request == self.latest)
            || self.failed.as_ref() == Some(&self.latest)
    }
}

pub(super) struct AdjustResult {
    layer: Layer,
    refresh: WorkerAdjustRefresh,
}

pub(in crate::cxxqt_object) enum WorkerAdjustRefresh {
    Region {
        x0: i32,
        y0: i32,
        rect: PsdRect,
        srgb: pictura_core::PixelBuffer,
        composite: pictura_core::PixelBuffer,
    },
    Everywhere {
        composite: pictura_core::PixelBuffer,
    },
    Nothing,
}

/// The pre-preview document and the selection, for a worker.
pub(super) fn preview_sources(rust: &PictureViewRust) -> Option<(Document, Option<Coverage>)> {
    let mut doc = rust.session.doc.snapshot()?;
    if let Some(preview) = rust.session.live.filter_preview() {
        if let Some(layer) = pictura_render::resolve_path_mut(&mut doc, &preview.layer_path) {
            *layer = preview.baseline.original(layer).into_owned();
        }
    }
    Some((
        doc,
        rust.session
            .selection
            .as_ref()
            .map(pictura_select::Selection::coverage),
    ))
}

/// Adjust one layer of a cloned document and composite its changed rect.
pub(super) fn adjust_preview(
    mut doc: Document,
    request: AdjustRequest,
    selection: Option<Coverage>,
    gpu: bool,
) -> Option<AdjustResult> {
    let mask = selection;
    let mode = pictura_render::document_color_mode(&doc).into();
    let native =
        pictura_render::adjustment_native_target(&doc, &request.path, &request.adjustment).ok()?;
    let layer = pictura_render::resolve_path_mut(&mut doc, &request.path)?;
    if layer.is_group() || layer.has_adjustment_content() || layer_pixel_locked(layer) {
        return None;
    }
    let rect = layer.rect;
    pictura_render::apply_adjustment_region_with_native(
        layer,
        &request.adjustment,
        mask.as_ref(),
        rect,
        None,
        mode,
        native,
    )
    .ok()?;
    let layer = layer.clone();
    let refresh = if layer_has_effects(&layer) {
        DocumentComposite::new(&mut doc).refresh(pictura_render::CompositeScope::Full, gpu);
        WorkerAdjustRefresh::Everywhere {
            composite: doc.composite.buffer().clone(),
        }
    } else {
        match clamp_region(rect, doc.width, doc.height) {
            Some((x0, y0, w, h)) => {
                let buffer = pictura_render::composite(pictura_render::CompositeRequest::region(
                    &doc, rect, gpu,
                ))
                .0;
                let srgb = pictura_codec::display_to_srgb(&doc, &buffer).into_owned();
                DocumentComposite::new(&mut doc).patch(&buffer, x0, y0);
                WorkerAdjustRefresh::Region {
                    x0,
                    y0,
                    rect: PsdRect {
                        top: y0,
                        left: x0,
                        bottom: y0 + h as i32,
                        right: x0 + w as i32,
                    },
                    srgb,
                    composite: buffer,
                }
            }
            None => WorkerAdjustRefresh::Nothing,
        }
    };
    Some(AdjustResult { layer, refresh })
}

/// Collect a finished worker and start the latest request when none runs.
pub(super) fn advance(rust: &mut PictureViewRust) {
    let gpu = rust.gpu_compute;
    let Some(preview) = rust.adjust_jobs.preview.as_mut() else {
        return;
    };
    if preview
        .running
        .as_ref()
        .is_some_and(|(_, handle)| handle.is_finished())
    {
        let (request, handle) = preview.running.take().expect("checked above");
        match handle.join().ok().flatten() {
            Some(result) if request == preview.latest => preview.done = Some((request, result)),
            Some(_) => {}
            None => preview.failed = Some(request),
        }
    }
    if preview.running.is_some() || preview.settled() {
        return;
    }
    let request = preview.latest.clone();
    let Some((doc, selection)) = preview_sources(rust) else {
        return;
    };
    let job = request.clone();
    let delay = rust.adjust_jobs.delay_for_test;
    let handle = std::thread::spawn(move || {
        let result = adjust_preview(doc, job, selection, gpu);
        if delay > 0 {
            std::thread::sleep(Duration::from_millis(delay));
        }
        result
    });
    if let Some(preview) = rust.adjust_jobs.preview.as_mut() {
        preview.running = Some((request, handle));
    }
}

/// Start or supersede a preview of `adjustment`.
pub(in crate::cxxqt_object) fn preview_start(
    rust: &mut PictureViewRust,
    adjustment: Adjustment,
) -> bool {
    rust.filters.set_error(None);
    if crate::cxxqt_object::hit_testing::mask_editing(rust) {
        return false;
    }
    if !rust.slot_allows(SessionKind::FilterPreview) {
        rust.filters
            .set_error(Some("another session is live".to_string()));
        return false;
    }
    let Some(path) = pixel_filter_target(rust) else {
        return false;
    };
    let request = AdjustRequest { path, adjustment };
    match rust.adjust_jobs.preview.as_mut() {
        Some(preview) if preview.latest == request => {
            if preview.failed.is_some() {
                preview.failed = None;
                preview.delivered = false;
            }
        }
        Some(preview) => {
            preview.latest = request;
            preview.delivered = false;
            preview.done = None;
            preview.failed = None;
        }
        None => {
            rust.adjust_jobs.preview = Some(AdjustPreview {
                latest: request,
                running: None,
                done: None,
                failed: None,
                delivered: false,
            })
        }
    }
    advance(rust);
    true
}

/// Install the latest landed preview; `None` when nothing is ready.
pub(in crate::cxxqt_object) fn preview_poll(rust: &mut PictureViewRust) -> Option<Presentation> {
    advance(rust);
    let preview = rust.adjust_jobs.preview.as_mut()?;
    if preview.delivered {
        return None;
    }
    let (request, result) = preview.done.take()?;
    if request != preview.latest {
        return None;
    }
    preview.delivered = true;
    let path = request.path;
    let baseline = match rust.session.live.take_filter_preview() {
        Some(existing) if existing.layer_path == path => existing.baseline,
        _ => {
            let live = rust.session.doc.as_ref()?;
            let layer = pictura_render::resolve_path(live, &path)?;
            PreviewBaseline::save(layer, None)
        }
    };
    let layer_rect = result.layer.rect;
    {
        let doc = rust.session.doc.as_mut()?;
        *pictura_render::resolve_path_mut(doc, &path)? = result.layer;
    }
    rust.session.live.set_filter_preview(FilterPreview {
        layer_path: path,
        baseline,
        rect: layer_rect,
        source: PreviewSource::Adjustment,
    });
    Some(match result.refresh {
        WorkerAdjustRefresh::Region {
            x0,
            y0,
            rect,
            srgb,
            composite,
        } => {
            if let Some(doc) = rust.session.doc.as_mut() {
                DocumentComposite::new(doc).patch(&composite, x0, y0);
            }
            rust.apply_refreshed_region(x0, y0, rect, srgb);
            Presentation {
                regions: vec![rect],
                rebuild: Rebuild::None,
                notify: false,
                dirty: Dirty::Unchanged,
                revision: true,
                declaration: None,
            }
        }
        WorkerAdjustRefresh::Everywhere { composite } => {
            if let Some(doc) = rust.session.doc.as_mut() {
                DocumentComposite::new(doc).store(&composite);
            }
            Presentation {
                rebuild: Rebuild::Sync,
                notify: true,
                dirty: Dirty::Unchanged,
                revision: true,
                ..Presentation::none()
            }
        }
        WorkerAdjustRefresh::Nothing => Presentation {
            revision: true,
            ..Presentation::none()
        },
    })
}

#[cfg(test)]
pub(in crate::cxxqt_object) fn test_preview_poll(
    rust: &mut PictureViewRust,
) -> Option<Presentation> {
    let layer = pictura_render::resolve_path(rust.session.doc.as_ref()?, "0")?.clone();
    let request = AdjustRequest {
        path: "0".to_string(),
        adjustment: Adjustment::Invert,
    };
    let result = AdjustResult {
        layer,
        refresh: WorkerAdjustRefresh::Nothing,
    };
    rust.adjust_jobs.preview = Some(AdjustPreview {
        latest: request.clone(),
        running: None,
        done: Some((request, result)),
        failed: None,
        delivered: false,
    });
    preview_poll(rust)
}

pub(in crate::cxxqt_object) fn preview_busy(rust: &mut PictureViewRust) -> bool {
    advance(rust);
    rust.adjust_jobs
        .preview
        .as_ref()
        .is_some_and(|preview| !preview.settled())
}

pub(in crate::cxxqt_object) fn preview_cancel(
    rust: &mut PictureViewRust,
) -> Option<Option<PsdRect>> {
    rust.adjust_jobs.preview = None;
    cancel_filter_preview(rust)
}

pub(super) fn image_adjust_preview_start(mut view: Pin<&mut PictureView>, block: &[u8]) -> bool {
    let Some(adjustment) = decode(block) else {
        return false;
    };
    let kind = adjustment.kind().map_or("", |kind| kind.name());
    if !super::super::adjustment_permitted(view.rust(), kind, false) {
        return false;
    }
    {
        let mut rust = view.as_mut().rust_mut();
        preview_start(&mut rust, adjustment)
    }
}

pub(super) fn image_adjust_preview_poll(mut view: Pin<&mut PictureView>) -> bool {
    let presentation = {
        let mut rust = view.as_mut().rust_mut();
        preview_poll(&mut rust)
    };
    let Some(presentation) = presentation else {
        return false;
    };
    view.as_mut().present(presentation);
    true
}

pub(super) fn image_adjust_preview_busy(mut view: Pin<&mut PictureView>) -> bool {
    preview_busy(&mut view.as_mut().rust_mut())
}

pub(super) fn image_adjust_preview_cancel(mut view: Pin<&mut PictureView>) {
    let region = {
        let mut rust = view.as_mut().rust_mut();
        let region = preview_cancel(&mut rust);
        if region.is_some() {
            rust.session.content_revision = rust.session.content_revision.wrapping_add(1);
        }
        region
    };
    let Some(region) = region else {
        return;
    };
    match region {
        Some(rect) => view.as_mut().refresh_region(rect),
        None => view.as_mut().recomposite(),
    }
}

pub(super) fn image_adjust_preview_set_delay(mut view: Pin<&mut PictureView>, ms: u64) {
    view.as_mut().rust_mut().adjust_jobs.delay_for_test = ms;
}

pub(super) fn image_adjust_apply_start(
    mut view: Pin<&mut PictureView>,
    block: &[u8],
    label: &QString,
) -> bool {
    {
        let mut rust = view.as_mut().rust_mut();
        rust.filters.set_error(None);
        rust.filter_jobs.commit_status = pictura_error::ErrorCode::Ok.status();
    }
    let Some(adjustment) = decode(block) else {
        let mut rust = view.as_mut().rust_mut();
        rust.filters
            .set_error(Some("invalid adjustment settings".to_owned()));
        rust.filter_jobs.commit_status = pictura_error::ErrorCode::InvalidArg.status();
        return false;
    };
    let kind = adjustment.kind().map_or("", |kind| kind.name());
    if !super::super::adjustment_permitted(view.rust(), kind, false) {
        return false;
    }
    // On a Smart Object the adjustment becomes a Smart Filter, synchronously.
    if let Some(applied) =
        super::super::smart_route(view.as_mut(), &adjustment, Some(&label.to_string()))
    {
        return applied;
    }
    if crate::cxxqt_object::hit_testing::mask_editing(view.rust()) {
        let label = label.to_string();
        return super::super::run(view, adjustment, None, Some(label.as_str()));
    }
    let mut rust = view.as_mut().rust_mut();
    commit_op_start(
        &mut rust,
        ActiveOp::Adjustment(adjustment),
        label.to_string(),
        None,
    )
}

pub(super) fn image_adjust_apply_set_delay(mut view: Pin<&mut PictureView>, ms: u64) {
    view.as_mut().rust_mut().filter_jobs.commit_delay_for_test = ms;
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::cxxqt_object::tests::pixel_layer;
    use pictura_core::{BitDepth, ColorMode, LayerStack};

    fn view() -> PictureViewRust {
        let mut doc = Document::new(32, 24, ColorMode::Rgb, BitDepth::Eight);
        doc.layers = LayerStack::from_layers(vec![pixel_layer("px", 32, 24, (40, 80, 120))]);
        let mut rust = PictureViewRust::default();
        rust.session.doc.set(Some(doc));
        rust.layer_target = crate::layer_target::LayerTarget::only("0");
        rust.gpu_compute = false;
        rust
    }

    #[test]
    fn a_preview_lands_and_cancel_restores() {
        let mut rust = view();
        let before = rust.session.doc.as_ref().unwrap().layers[0].channels()[0]
            .data
            .to_vec();
        assert!(preview_start(&mut rust, Adjustment::Invert));
        while preview_busy(&mut rust) {
            std::thread::yield_now();
        }
        assert!(preview_poll(&mut rust).is_some());
        assert_ne!(
            rust.session.doc.as_ref().unwrap().layers[0].channels()[0].data,
            before
        );
        let _ = preview_cancel(&mut rust);
        assert_eq!(
            rust.session.doc.as_ref().unwrap().layers[0].channels()[0].data,
            before
        );
        assert!(!rust.session.dirty);
    }

    #[test]
    fn a_newer_request_supersedes_the_older_one() {
        let mut rust = view();
        assert!(preview_start(&mut rust, Adjustment::Invert));
        assert!(preview_start(&mut rust, Adjustment::Desaturate));
        while preview_busy(&mut rust) {
            std::thread::yield_now();
        }
        assert!(preview_poll(&mut rust).is_some());
        let preview = rust.adjust_jobs.preview.as_ref().unwrap();
        assert!(preview.delivered);
    }
}
