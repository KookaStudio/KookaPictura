//! Staged Quick Mask filter commits.

use super::*;
use crate::cxxqt_object::document_session::{ActiveSession, FilterPreviewSession, SessionKind};

#[derive(Clone, Debug, PartialEq, Eq)]
pub(super) struct QuickState {
    active: bool,
    selected: bool,
    gray: bool,
    color: u32,
    opacity: u8,
    coverage: Option<(u32, u32, u64)>,
}

pub(super) fn source_state(rust: &PictureViewRust) -> QuickState {
    let mask = &rust.session.quick_mask;
    QuickState {
        active: mask.active,
        selected: mask.selected,
        gray: mask.gray,
        color: mask.color,
        opacity: mask.opacity,
        coverage: mask
            .coverage
            .as_ref()
            .map(|s| (s.width, s.height, s.data.ident())),
    }
}

pub(super) fn commit_start(
    rust: &mut PictureViewRust,
    filters: Vec<Filter>,
    label: String,
    last_filter: Option<(String, Vec<f64>)>,
) -> bool {
    rust.filter_jobs.commit_status = ErrorCode::InvalidArg.status();
    rust.filter_error = None;
    if rust.filter_jobs.commit.is_some()
        || rust.layer_target.is_empty()
        || !rust.slot_allows(SessionKind::FilterPreview)
    {
        rust.filter_error = Some("a filter cannot be applied in the current session".into());
        return false;
    }
    let baseline = match &rust.session.live {
        ActiveSession::Idle => rust.session.quick_mask.coverage.clone(),
        ActiveSession::FilterPreview(preview) => match &**preview {
            FilterPreviewSession::QuickMask { original } => original.clone(),
            _ => return false,
        },
        _ => return false,
    };
    let Some(mut doc) = rust.session.doc.snapshot() else {
        return false;
    };
    let bytes = u64::from(doc.width) * u64::from(doc.height);
    if !super::super::super::super::helpers::memory_gate::admit_resident(bytes.saturating_mul(4))
        .admitted()
    {
        rust.filter_error = Some("not enough memory to filter the Quick Mask".into());
        rust.filter_jobs.commit_status = ErrorCode::Host.status();
        return false;
    }
    let Some(closed) = start_filter_retirement(rust) else {
        return false;
    };
    rust.filter_jobs.cancel_preview();
    rust.canvas_proxy = None;
    let state = source_state(rust);
    let source_state = commit_source_state(rust);
    let selected = state.selected;
    let selection = rust.session.selection.clone();
    let target = rust.layer_target.clone();
    let mut history = rust.session.history.clone();
    let token = rust.filter_jobs.new_token();
    token.set_stages(filters.len() as u64);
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
    let handle = std::thread::Builder::new()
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
                    check_job("quick-mask-start")?;
                    let mut work = crate::cxxqt_object::quick_mask::quick_mask_working_document(
                        doc.width, doc.height, &baseline, selected, true,
                    )
                    .ok_or_else(|| quick_mask_error(&worker_token))?;
                    let clip = selection.as_ref().map(|s| s.coverage());
                    let layer = work.layers.first_mut().ok_or_else(|| {
                        Error::new(ErrorCode::Host, "the Quick Mask has no layer")
                    })?;
                    for filter in &filters {
                        pictura_render::apply_filter(layer, filter, clip.as_ref(), false)
                            .map_err(commit_error)?;
                    }
                    check_job("filter-applied")?;
                    let result = crate::cxxqt_object::quick_mask::quick_mask_working_selection(
                        &work, selected,
                    )
                    .ok_or_else(|| quick_mask_error(&worker_token))?;
                    if !changed(&baseline, &result)? {
                        return Err(Error::new(
                            ErrorCode::InvalidArg,
                            "the filter did not change the Quick Mask",
                        ));
                    }
                    check_job("history")?;
                    history.capture_live(&mut doc, &selection, &target, &worker_label);
                    history.set_current_quick_mask(Some(Some(result.clone())));
                    Ok(Committed {
                        doc,
                        history,
                        refresh: WorkerRefresh::QuickMask,
                        fade: None,
                        quick_mask: Some(Some(result)),
                    })
                }))
            })
            .unwrap_or_else(|_| Err(Error::new(ErrorCode::Cancelled, "the filter was cancelled")))
        });
    let Ok(handle) = handle else {
        rust.filter_jobs.restore_retiring_preview(retiring);
        rust.filter_error = Some("could not start the filter worker".into());
        rust.filter_jobs.commit_status = ErrorCode::Host.status();
        return false;
    };
    rust.filter_jobs.commit = Some(CommitJob {
        handle,
        token,
        source_state,
        quick_state: Some(state),
        vanishing_planes: None,
        restore_composite: false,
        last_filter,
        label,
    });
    rust.filter_jobs.commit_status = ErrorCode::Ok.status();
    true
}

pub(super) fn restore_preview_if_unchanged(
    rust: &mut PictureViewRust,
    state: Option<&QuickState>,
) -> bool {
    if state.is_none_or(|state| *state != source_state(rust)) {
        return false;
    }
    if !matches!(&rust.session.live, ActiveSession::FilterPreview(preview)
        if matches!(&**preview, FilterPreviewSession::QuickMask { .. }))
    {
        return false;
    }
    cancel_filter_preview(rust).is_some()
}

fn changed(before: &Option<Selection>, after: &Selection) -> Result<bool, Error> {
    if before.as_ref().is_some_and(|s| {
        s.width != after.width || s.height != after.height || s.data.len() != after.data.len()
    }) {
        return Ok(true);
    }
    let mut left = [255u8; 4096];
    let mut right = [0u8; 4096];
    for start in (0..after.data.len()).step_by(left.len()) {
        check_job("quick-mask-compare")?;
        let len = (after.data.len() - start).min(left.len());
        if let Some(before) = before {
            before.data.read_into(start, &mut left[..len]);
        } else {
            left[..len].fill(255);
        }
        after.data.read_into(start, &mut right[..len]);
        if left[..len] != right[..len] {
            return Ok(true);
        }
    }
    Ok(false)
}

fn quick_mask_error(token: &JobProgress) -> Error {
    if token.cancelled() {
        Error::new(ErrorCode::Cancelled, "the filter was cancelled")
    } else {
        Error::new(ErrorCode::Host, "could not prepare the Quick Mask")
    }
}

pub(super) struct PreviewInput {
    baseline: Option<Selection>,
    pub(super) state: QuickState,
}

pub(super) struct PreviewResult {
    pub(super) original: Option<Selection>,
    pub(super) coverage: Selection,
    pub(super) state: QuickState,
}

pub(super) fn preview_input(rust: &PictureViewRust) -> Option<PreviewInput> {
    if !rust.session.quick_mask.active {
        return None;
    }
    let baseline = match &rust.session.live {
        ActiveSession::Idle => rust.session.quick_mask.coverage.clone(),
        ActiveSession::FilterPreview(preview) => match &**preview {
            FilterPreviewSession::QuickMask { original } => original.clone(),
            _ => return None,
        },
        _ => return None,
    };
    Some(PreviewInput {
        baseline,
        state: source_state(rust),
    })
}

pub(super) fn preview_filter(
    doc: &Document,
    filters: &[Filter],
    clip: Option<&Coverage>,
    input: PreviewInput,
) -> Option<PreviewResult> {
    let mut work = crate::cxxqt_object::quick_mask::quick_mask_working_document(
        doc.width,
        doc.height,
        &input.baseline,
        input.state.selected,
        true,
    )?;
    let layer = work.layers.first_mut()?;
    for filter in filters {
        pictura_render::apply_filter(layer, filter, clip, false).ok()?;
    }
    check_job("preview-filtered").ok()?;
    let coverage =
        crate::cxxqt_object::quick_mask::quick_mask_working_selection(&work, input.state.selected)?;
    Some(PreviewResult {
        original: input.baseline,
        coverage,
        state: input.state,
    })
}

pub(super) fn install_preview(rust: &mut PictureViewRust, result: PreviewResult) -> bool {
    if result.state != source_state(rust) {
        return false;
    }
    if matches!(&rust.session.live, ActiveSession::Idle) {
        rust.session.live =
            ActiveSession::FilterPreview(Box::new(FilterPreviewSession::QuickMask {
                original: result.original,
            }));
    } else if !matches!(&rust.session.live, ActiveSession::FilterPreview(preview)
        if matches!(&**preview, FilterPreviewSession::QuickMask { .. }))
    {
        return false;
    }
    rust.session.quick_mask.coverage = Some(result.coverage);
    rust.invalidate_quick_mask();
    true
}
