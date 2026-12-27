//! Exact filter preview, request coalescing, and UI publication.

use super::*;
use crate::cxxqt_object::filter_tools::smart_apply;

/// The layer at `path` of `doc` with `filters` applied in order (exact preview).
pub(super) fn filter_layer(
    doc: &Document,
    path: &str,
    filters: &[Filter],
    mask: Option<&Coverage>,
    gpu: bool,
) -> Result<Layer, String> {
    let mut layer = pictura_render::resolve_path(doc, path)
        .ok_or("the active layer no longer exists")?
        .clone();
    for filter in filters {
        pictura_render::apply_filter(&mut layer, filter, mask, gpu).map_err(|e| e.to_string())?;
    }
    Ok(layer)
}

fn exact(
    mut doc: Document,
    request: &Request,
    mask: Option<Coverage>,
    gpu: bool,
    source_state: SourceState,
    smart_plan: Option<smart_apply::SmartPreviewPlan>,
    quick_input: Option<quick_mask::PreviewInput>,
) -> Option<Exact> {
    if let Some(input) = quick_input {
        let layer = pictura_render::resolve_path(&doc, &request.path)?.clone();
        let quick = quick_mask::preview_filter(&doc, &request.filters, mask.as_ref(), input)?;
        return Some(Exact {
            layer,
            picture: PixelBuffer::new(1, 1, 4),
            source_state,
            quick: Some(quick),
        });
    }
    let smart = smart_plan.is_some();
    let layer = if let Some(plan) = smart_plan {
        plan.apply(&mut doc)?
    } else if request.mask_target {
        filter_mask_layer(&doc, &request.path, &request.filters, mask.as_ref()).ok()?
    } else {
        filter_layer(&doc, &request.path, &request.filters, mask.as_ref(), gpu).ok()?
    };
    if check_job("preview-filtered").is_err() {
        return None;
    }
    let owner = crate::cxxqt_object::hit_testing::mask_target_base(&request.path);
    *pictura_render::resolve_path_mut(&mut doc, owner)? = layer.clone();
    let scale = f64::from_bits(request.scale);
    let picture = if smart || owner != request.path {
        smart::preview_picture(&doc, request.region, scale)?
    } else {
        let proxy = pictura_render::FilterProxy::new(&doc, None, request.region, scale)?;
        let reduced = proxy.into_document();
        let rect = PsdRect {
            top: 0,
            left: 0,
            right: reduced.width as i32,
            bottom: reduced.height as i32,
        };
        let rendered = composite::composite(&reduced, rect).ok()?;
        composite::display(&doc, &rendered).ok()?
    };
    let layer = if smart {
        pictura_render::resolve_path(&doc, &request.path)?.clone()
    } else {
        layer
    };
    Some(Exact {
        layer,
        picture,
        source_state,
        quick: None,
    })
}

/// Collect a finished worker and start the latest request when none runs.
fn advance(rust: &mut PictureViewRust) {
    if rust.filter_jobs.commit.is_some() || retirement::current().pending() {
        return;
    }
    if rust
        .filter_jobs
        .retiring_preview
        .as_ref()
        .is_some_and(|handle| !handle.is_finished())
    {
        return;
    }
    if let Some(handle) = rust.filter_jobs.retiring_preview.take() {
        let _ = handle.join();
    }
    let gpu = rust.gpu_compute;
    let Some(preview) = rust.filter_jobs.preview.as_mut() else {
        return;
    };
    if preview
        .running
        .as_ref()
        .is_some_and(|(_, handle, _)| handle.is_finished())
    {
        let (request, handle, token) = preview.running.take().expect("checked above");
        match handle.join().ok().flatten() {
            Some(exact) if request == preview.latest => preview.done = Some((request, exact)),
            Some(_) => {}
            None if !token.cancelled() => preview.failed = Some(request),
            None => {}
        }
    }
    if preview.running.is_some() || preview.settled() {
        return;
    }
    let request = preview.latest.clone();
    let quick_input = if let Some(source) = &request.quick_source {
        match quick_mask::preview_input(rust, source) {
            Some(input) => Some(input),
            None => {
                if let Some(preview) = rust.filter_jobs.preview.as_mut() {
                    preview.failed = Some(request);
                }
                return;
            }
        }
    } else {
        None
    };
    let smart_plan = if let Some(steps) = &request.smart_steps {
        match smart_apply::prepare_preview(rust, steps, false) {
            Some(plan) => Some(plan),
            None => {
                if let Some(preview) = rust.filter_jobs.preview.as_mut() {
                    preview.failed = Some(request);
                }
                return;
            }
        }
    } else {
        None
    };
    let Some((doc, mask)) = pre_preview_sources(rust) else {
        if let Some(preview) = rust.filter_jobs.preview.as_mut() {
            preview.failed = Some(request);
        }
        return;
    };
    if !retirement::current().ensure_ready() {
        if let Some(preview) = rust.filter_jobs.preview.as_mut() {
            preview.failed = Some(request);
        }
        return;
    }
    let job = request.clone();
    let source_state = commit_source_state(rust);
    if source_state != request.source_state {
        if let Some(preview) = rust.filter_jobs.preview.as_mut() {
            preview.failed = Some(request);
        }
        return;
    }
    let delay = rust.filter_jobs.exact_delay_for_test;
    let token = rust.filter_jobs.new_token();
    token.set_stages(job.filters.len() as u64);
    let worker_token = token.clone();
    let gui_worker = rust
        .filter_jobs
        .preview_hold
        .as_ref()
        .map(|hold| hold.worker(&token));
    #[cfg(test)]
    let test_worker = test_support::worker(&token);
    let handle = std::thread::Builder::new()
        .name("filter-exact-preview".into())
        .spawn(move || {
            let _gui_worker = gui_worker;
            #[cfg(test)]
            let _test_worker = test_worker;
            let result = pictura_core::job::scope(&worker_token, || {
                exact(doc, &job, mask, gpu, source_state, smart_plan, quick_input)
            });
            let result = if worker_token.cancelled() {
                None
            } else {
                result
            };
            if delay > 0 {
                std::thread::sleep(std::time::Duration::from_millis(delay));
            }
            result
        });
    if let Some(preview) = rust.filter_jobs.preview.as_mut() {
        match handle {
            Ok(handle) => preview.running = Some((request, handle, token)),
            Err(_) => preview.failed = Some(request),
        }
    }
}

#[cfg(test)]
pub(in crate::cxxqt_object) fn exact_preview_start(
    rust: &mut PictureViewRust,
    filters: Vec<Filter>,
    region: PsdRect,
    scale: f64,
) -> bool {
    exact_preview_start_target(rust, filters, region, scale, None, false)
}

pub(super) fn exact_preview_start_target(
    rust: &mut PictureViewRust,
    filters: Vec<Filter>,
    region: PsdRect,
    scale: f64,
    smart_steps: Option<Vec<pictura_codec::FilterStep>>,
    quick_target: bool,
) -> bool {
    if rust.session.quick_mask.active != quick_target
        || (!quick_target && smart_apply::on_smart_object(rust) != smart_steps.is_some())
    {
        return false;
    }
    let mask_path = (!quick_target)
        .then(|| crate::cxxqt_object::hit_testing::active_mask_target(rust))
        .flatten();
    let mask_target = mask_path.is_some();
    let path = if quick_target {
        rust.layer_target.anchor().map(str::to_string)
    } else if mask_target {
        mask_path
    } else {
        rust.layer_target.single().map(str::to_string)
    };
    let Some(path) = path else {
        return false;
    };
    if mask_target
        && (rust.session.live.filter_preview().is_some()
            || rust
                .session
                .live
                .mask_filter_preview()
                .is_some_and(|(active, _)| active != &path))
    {
        return false;
    }
    let quick_source = if quick_target {
        let Some(source) = quick_mask::preview_source_state(rust) else {
            return false;
        };
        Some(source)
    } else {
        None
    };
    let request = Request {
        source_state: commit_source_state(rust),
        path,
        target: rust.layer_target.clone(),
        filters,
        region,
        scale: scale.to_bits(),
        mask_target,
        smart_steps,
        quick_source,
    };
    match rust.filter_jobs.preview.as_mut() {
        Some(preview) if preview.latest == request => {}
        Some(preview) => {
            if let Some((_, _, token)) = &preview.running {
                token.cancel();
            }
            preview.latest = request;
            preview.failed = None;
            preview.delivered = false;
        }
        None => {
            rust.filter_jobs.preview = Some(ExactPreview {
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

fn exact_preview_take(rust: &mut PictureViewRust) -> Option<(PixelBuffer, bool)> {
    advance(rust);
    let current_state = commit_source_state(rust);
    let current_target = rust.layer_target.clone();
    let current_mask = crate::cxxqt_object::hit_testing::active_mask_target(rust);
    let current_quick = rust.session.quick_mask.active;
    let (request, layer, picture, quick) = {
        let preview = rust.filter_jobs.preview.as_mut()?;
        if preview.delivered {
            return None;
        }
        let (request, exact) = preview.done.as_ref()?;
        if *request != preview.latest
            || exact.source_state != current_state
            || request.target != current_target
        {
            return None;
        }
        if request.quick_source.is_some() != current_quick {
            return None;
        }
        if request.quick_source.is_none()
            && (request.mask_target != current_mask.is_some()
                || (request.mask_target && current_mask.as_deref() != Some(request.path.as_str())))
        {
            return None;
        }
        let values = (
            request.clone(),
            exact.layer.clone(),
            exact.picture.clone(),
            exact.quick.clone(),
        );
        preview.delivered = true;
        values
    };
    let quick_target = request.quick_source.is_some();
    if let Some(quick) = quick {
        if !quick_mask::install_preview(rust, quick) {
            return None;
        }
    } else if quick_target {
        return None;
    }
    if request.mask_target {
        let owner = crate::cxxqt_object::hit_testing::mask_target_base(&request.path);
        if rust.session.live.mask_filter_preview().is_none() {
            let original = pictura_render::resolve_path(rust.session.doc.as_ref()?, owner)?.clone();
            rust.session
                .live
                .set_mask_filter_preview(request.path.clone(), original, false);
        }
        *pictura_render::resolve_path_mut(rust.session.doc.as_mut()?, owner)? = layer;
    }
    Some((picture, quick_target))
}

#[cfg(test)]
pub(in crate::cxxqt_object) fn exact_preview_poll(
    rust: &mut PictureViewRust,
) -> Option<PixelBuffer> {
    exact_preview_take(rust).map(|(picture, _)| picture)
}

pub(in crate::cxxqt_object) fn exact_preview_busy(rust: &mut PictureViewRust) -> bool {
    advance(rust);
    rust.filter_jobs
        .preview
        .as_ref()
        .is_some_and(|preview| !preview.settled())
}

#[allow(clippy::too_many_arguments)]
pub(in crate::cxxqt_object) fn filter_exact_preview_start(
    mut view: Pin<&mut PictureView>,
    kind: &QString,
    params: &QList<f64>,
    x: i32,
    y: i32,
    w: i32,
    h: i32,
    scale: f64,
) -> bool {
    if super::super::super::native_target_refusal(view.rust()).is_some()
        || super::super::super::depth_refusal(&kind.to_string(), view.rust().session.doc.as_ref())
            .is_some()
    {
        return false;
    }
    let params: Vec<f64> = params.into_iter().copied().collect();
    if !super::super::super::filter_params_allowed(
        &kind.to_string(),
        &params,
        view.rust().session.doc.as_ref(),
    ) {
        return false;
    }
    let kind = kind.to_string();
    let Some(filter) = filter_from_kind_params(&kind, &params) else {
        return false;
    };
    let region = PsdRect {
        top: y,
        left: x,
        bottom: y + h.max(0),
        right: x + w.max(0),
    };
    let mut rust = view.as_mut().rust_mut();
    let quick_target = rust.session.quick_mask.active;
    let smart_steps = if !quick_target && smart_apply::on_smart_object(&rust) {
        let Some(step) = smart_apply::single_step(&kind, &params) else {
            return false;
        };
        Some(vec![step])
    } else {
        None
    };
    exact_preview_start_target(
        &mut rust,
        vec![filter],
        region,
        scale,
        smart_steps,
        quick_target,
    )
}

pub(in crate::cxxqt_object) fn filter_exact_preview_poll(
    mut view: Pin<&mut PictureView>,
) -> QImage {
    let result = {
        let mut rust = view.as_mut().rust_mut();
        exact_preview_take(&mut rust)
    };
    match result {
        Some((picture, quick)) => {
            if quick {
                view.as_mut().changed();
            }
            premultiplied_display_image(&picture)
        }
        None => QImage::default(),
    }
}

pub(in crate::cxxqt_object) fn filter_exact_preview_stale(view: &PictureView) -> bool {
    let rust = view.rust();
    let Some(preview) = rust.filter_jobs.preview.as_ref() else {
        return true;
    };
    let request = &preview.latest;
    if request.source_state != commit_source_state(rust)
        || request.target != rust.layer_target
        || request.quick_source.is_some() != rust.session.quick_mask.active
    {
        return true;
    }
    if let Some(expected) = &request.quick_source {
        return quick_mask::preview_source_state(rust).as_ref() != Some(expected);
    }
    let active_mask = crate::cxxqt_object::hit_testing::active_mask_target(rust);
    request.mask_target != active_mask.is_some()
        || (request.mask_target && Some(request.path.as_str()) != active_mask.as_deref())
}

pub(in crate::cxxqt_object) fn filter_exact_preview_is_quick_mask(view: &PictureView) -> bool {
    view.rust()
        .filter_jobs
        .preview
        .as_ref()
        .is_some_and(|preview| preview.latest.quick_source.is_some())
}

pub(in crate::cxxqt_object) fn filter_exact_preview_busy(mut view: Pin<&mut PictureView>) -> bool {
    let mut rust = view.as_mut().rust_mut();
    exact_preview_busy(&mut rust)
}

pub(in crate::cxxqt_object) fn filter_exact_preview_cancel(mut view: Pin<&mut PictureView>) {
    let quick_restored = {
        let mut rust = view.as_mut().rust_mut();
        rust.filter_jobs.cancel_preview();
        let quick = matches!(&rust.session.live,
            crate::cxxqt_object::document_session::ActiveSession::FilterPreview(preview)
                if matches!(&**preview, crate::cxxqt_object::document_session::FilterPreviewSession::QuickMask { .. }));
        if rust.session.live.mask_filter_preview().is_some() || quick {
            let restored = cancel_filter_preview(&mut rust).is_some();
            quick && restored
        } else {
            false
        }
    };
    if quick_restored {
        view.as_mut().changed();
    }
}

pub(in crate::cxxqt_object) fn filter_exact_preview_set_delay(
    mut view: Pin<&mut PictureView>,
    ms: u64,
) {
    view.as_mut().rust_mut().filter_jobs.exact_delay_for_test = ms;
}
