//! Staged Smart Filter commits.

use super::*;

pub(super) fn commit_start(
    rust: &mut PictureViewRust,
    steps: Vec<pictura_codec::FilterStep>,
    gallery: bool,
    label: String,
    last_filter: Option<(String, Vec<f64>)>,
) -> bool {
    rust.filter_jobs.commit_status = ErrorCode::InvalidArg.status();
    rust.filters.set_error(None);
    if rust.filter_jobs.commit.is_some() {
        rust.filters
            .set_error(Some("a filter is already being applied".into()));
        return false;
    }
    let Some(closed) = start_filter_retirement(rust) else {
        return false;
    };
    let Some(mut plan) = super::super::super::smart_apply::prepare_commit(rust, &steps, gallery)
    else {
        return false;
    };
    let Some((mut doc, _)) = pre_preview_sources(rust) else {
        return false;
    };
    let restore_composite = rust.session.live.filter_preview().is_some();
    if restore_composite {
        let _ = cancel_filter_preview(rust);
    }
    rust.filters.set_proxy(None);
    let source_state = commit_source_state(rust);
    let mut preview = rust.filter_jobs.preview.take();
    let source = if let Some(preview) = preview.as_mut() {
        if preview.done.as_ref().is_some_and(|(request, exact)| {
            request.path == plan.path()
                && request.target == rust.layer_target
                && request.smart_steps.as_ref() == Some(&steps)
                && exact.source_state == source_state
        }) {
            Source::Filtered(Box::new(
                preview.done.take().expect("checked above").1.layer,
            ))
        } else if preview.running.as_ref().is_some_and(|(request, _, token)| {
            request.path == plan.path()
                && request.target == rust.layer_target
                && request.smart_steps.as_ref() == Some(&steps)
                && !token.cancelled()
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
    let target = rust.layer_target.clone();
    let mut history = rust.session.history.clone();
    let token = match &source {
        Source::Pending(_, token) => token.clone(),
        _ => rust.filter_jobs.new_token(),
    };
    if !matches!(&source, Source::Pending(..)) {
        token.set_stages(steps.len() as u64);
    }
    let pending = source.retained_handle();
    let worker_token = token.clone();
    let retiring = rust.filter_jobs.take_retiring_preview();
    let worker_retiring = retiring.clone();
    let gui_worker = rust
        .filter_jobs
        .commit_hold
        .as_ref()
        .map(|hold| hold.worker(&token));
    #[cfg(test)]
    let test_worker = test_support::worker(&token);
    let worker_label = label.clone();
    let panic_for_test = std::mem::take(&mut rust.filter_jobs.panic_for_test);
    history.panic_after_truncation_for_test = panic_for_test == 2;
    let handle = if panic_for_test == 3 {
        Err(std::io::Error::other("injected thread spawn failure"))
    } else {
        std::thread::Builder::new()
            .name(crate::worker_threads::FILTER.into())
            .spawn(move || {
                let _gui_worker = gui_worker;
                #[cfg(test)]
                let _test_worker = test_worker;
                if let Some(retired) = worker_retiring {
                    let _ = retired.take().join();
                }
                let _ = closed.wait(&worker_token);
                pictura_core::job::run(&worker_token, || {
                    guard(AssertUnwindSafe(|| {
                        let preview_layer = match source {
                            Source::Filtered(layer) => Some(*layer),
                            Source::Pending(handle, _) => {
                                #[cfg(test)]
                                let _ = test_support::checkpoint(
                                    &worker_token,
                                    "smart-before-preview-join",
                                );
                                let result = handle.take().join();
                                #[cfg(test)]
                                let _ =
                                    test_support::checkpoint(&worker_token, "smart-preview-joined");
                                match result {
                                    Ok(Some(exact)) if exact.source_state == source_state => {
                                        Some(exact.layer)
                                    }
                                    Ok(_) if worker_token.cancelled() => {
                                        return Err(Error::new(
                                            ErrorCode::Cancelled,
                                            "the filter was cancelled",
                                        ));
                                    }
                                    Ok(_) => None,
                                    Err(payload) => {
                                        std::mem::forget(payload);
                                        return Err(Error::new(
                                            ErrorCode::Panic,
                                            "the filter preview stopped unexpectedly",
                                        ));
                                    }
                                }
                            }
                            Source::Filter => None,
                        };
                        // A transferred preview owns the same token. Wait for it before
                        // reporting cancellation, even when the commit starts cancelled.
                        check_job("smart-start")?;
                        if panic_for_test == 1 {
                            panic!("injected panic in Smart Filter work");
                        }
                        if let Some(layer) = preview_layer {
                            if plan.reuse_preview_record(&layer) {
                                plan.reuse_preview_prefix(&mut doc, &layer);
                                check_job("smart-reused-preview")?;
                            }
                        }
                        if !plan.apply(&mut doc) {
                            return Err(Error::new(
                                ErrorCode::InvalidArg,
                                "the smart filter could not be applied",
                            ));
                        }
                        check_job("smart-record")?;
                        check_job("filter-applied")?;
                        if doc.composite_is_authoritative() {
                            let rect = PsdRect {
                                top: 0,
                                left: 0,
                                right: doc.width as i32,
                                bottom: doc.height as i32,
                            };
                            let rendered = composite::composite(&doc, rect)?;
                            composite::store(&mut doc, &rendered)?;
                        }
                        check_job("smart-composited")?;
                        history.capture_live(&mut doc, &None, &target, &worker_label);
                        check_job("history-finished")?;
                        Ok(Committed {
                            doc,
                            history,
                            refresh: WorkerRefresh::Everywhere,
                            fade: None,
                            quick_mask: None,
                        })
                    }))
                })
                .unwrap_or_else(|_| {
                    Err(Error::new(ErrorCode::Cancelled, "the filter was cancelled"))
                })
            })
    };
    let Ok(handle) = handle else {
        token.cancel();
        rust.filter_jobs.restore_retiring_preview(retiring);
        rust.filter_jobs.restore_retiring_preview(pending);
        rust.filters
            .set_error(Some("could not start the filter worker".into()));
        rust.filter_jobs.commit_status = ErrorCode::Host.status();
        return false;
    };
    rust.filter_jobs.commit = Some(CommitJob {
        handle,
        token,
        source_state,
        quick_state: None,
        deselect_on_commit: true,
        vanishing_planes: None,
        restore_composite,
        last_filter,
        label,
    });
    rust.filter_jobs.commit_status = ErrorCode::Ok.status();
    true
}

pub(super) fn preview_picture(doc: &Document, region: PsdRect, scale: f64) -> Option<PixelBuffer> {
    let region = region.clip_to(doc.width, doc.height)?;
    let rendered = composite::composite(doc, region).ok()?;
    let picture = composite::display(doc, &rendered).ok()?;
    check_job("smart-preview-composited").ok()?;
    let mut flat = Document::new(
        0,
        0,
        pictura_core::ColorMode::Rgb,
        pictura_core::BitDepth::Eight,
    );
    flat.width = picture.width;
    flat.height = picture.height;
    flat.composite.replace(picture).ok()?;
    let rect = PsdRect {
        top: 0,
        left: 0,
        right: flat.width as i32,
        bottom: flat.height as i32,
    };
    let reduced = pictura_render::FilterProxy::new(&flat, None, rect, scale)?.into_document();
    check_job("smart-preview-reduced").ok()?;
    Some(reduced.composite.buffer().clone())
}
