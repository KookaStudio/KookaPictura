//! PDF job bridge with practical per-page admission.

use std::io;

use super::pdf_export::ffi::PdfPresentationConfig;
use super::qobject::PictureView;
use cxx_qt::CxxQtType;
use cxx_qt_lib::{QString, QStringList};
use pictura_codec::pdf::{PdfPageTransition, PdfPresentationOptions};

#[path = "pdf_presentation_alias.rs"]
mod alias;
#[path = "pdf_presentation_job.rs"]
mod job;
#[path = "pdf_presentation_limits.rs"]
mod limits;
#[path = "pdf_presentation_sources.rs"]
mod sources;
#[path = "pdf_presentation_worker.rs"]
mod worker;

use worker::{PdfPresentationWorker, Reply, Request};

pub struct PdfPresentationBridge {
    worker: Option<PdfPresentationWorker>,
    pending: Option<Request>,
    error: String,
    expected: Option<(usize, u32, u32, u64)>,
}

fn presentation_options(
    config: &PdfPresentationConfig,
) -> Result<Option<PdfPresentationOptions>, &'static str> {
    if !config.slideshow {
        return Ok(None);
    }
    let advance_seconds = match config.advance_seconds {
        0 => None,
        1..=300 => Some(config.advance_seconds as u16),
        _ => return Err("PDF presentation advance interval must be between 1 and 300 seconds"),
    };
    let transition = match config.transition {
        0 => PdfPageTransition::None,
        1 => PdfPageTransition::Dissolve,
        2 => PdfPageTransition::WipeLeftToRight,
        3 => PdfPageTransition::VerticalBlinds,
        4 => PdfPageTransition::BoxIn,
        _ => return Err("Unknown PDF presentation transition"),
    };
    Ok(Some(PdfPresentationOptions {
        advance_seconds,
        transition,
    }))
}

pub(super) fn pdf_presentation_start(
    path: &QString,
    paths: &QStringList,
    protected_paths: &QStringList,
    context: &PictureView,
    config: &PdfPresentationConfig,
) -> Box<PdfPresentationBridge> {
    let presentation = match presentation_options(config) {
        Ok(presentation) => presentation,
        Err(error) => {
            return Box::new(PdfPresentationBridge {
                worker: None,
                pending: None,
                error: error.to_string(),
                expected: None,
            });
        }
    };
    let sources = super::layer_codec::list_of_strings(paths);
    let protected = super::layer_codec::list_of_strings(protected_paths);
    let worker = PdfPresentationWorker::start_sources(
        path.to_string(),
        sources,
        protected,
        context.rust().colors.color_policy(),
        presentation,
    );
    Box::new(PdfPresentationBridge {
        worker: Some(worker),
        pending: None,
        error: String::new(),
        expected: None,
    })
}

pub(super) fn pdf_presentation_running(job: &PdfPresentationBridge) -> bool {
    job.worker
        .as_ref()
        .is_some_and(PdfPresentationWorker::running)
}

pub(super) fn pdf_presentation_progress(job: &PdfPresentationBridge) -> u32 {
    job.worker
        .as_ref()
        .map_or(0, PdfPresentationWorker::progress)
}

pub(super) fn pdf_presentation_current(job: &PdfPresentationBridge) -> i32 {
    job.worker
        .as_ref()
        .and_then(|worker| i32::try_from(worker.current()).ok())
        .unwrap_or(-1)
}

/// Returns the source index for an estimate request; -1 means no request.
/// The worker holds its practical reservation before requesting a snapshot.
pub(super) fn pdf_presentation_source_request(job: &mut PdfPresentationBridge) -> i32 {
    if job.pending.is_none() {
        job.pending = job.worker.as_ref().and_then(PdfPresentationWorker::request);
    }
    match job.pending.as_ref() {
        Some(Request::Estimate(index)) => i32::try_from(*index).unwrap_or(-1),
        Some(Request::Admission(_)) => -2,
        Some(Request::Load(_)) => -3,
        None => -1,
    }
}

pub(super) fn pdf_presentation_pending_index(job: &PdfPresentationBridge) -> i32 {
    match job.pending.as_ref() {
        Some(Request::Estimate(index) | Request::Load(index)) => {
            i32::try_from(*index).unwrap_or(-1)
        }
        _ => -1,
    }
}

pub(super) fn pdf_presentation_estimate_open(
    job: &mut PdfPresentationBridge,
    view: &PictureView,
) -> bool {
    let Some(Request::Estimate(index)) = job.pending.take() else {
        return false;
    };
    let result = sources::describe_open(view);
    let reply = match result {
        Ok((width, height, bytes)) => {
            job.expected = Some((index, width, height, bytes));
            Reply::Estimate(Ok([bytes, 0, 0, 0]))
        }
        Err(error) => {
            job.expected = None;
            Reply::Estimate(Err(error))
        }
    };
    job.worker
        .as_ref()
        .is_some_and(|worker| worker.reply(reply))
}

pub(super) fn pdf_presentation_answer_admission(
    job: &mut PdfPresentationBridge,
    admitted: bool,
) -> bool {
    let Some(Request::Admission(bytes)) = job.pending.take() else {
        return false;
    };
    let matches_estimate = job
        .expected
        .as_ref()
        .is_none_or(|(_, _, _, expected)| *expected == bytes);
    job.worker
        .as_ref()
        .is_some_and(|worker| worker.reply(Reply::Admission(admitted && matches_estimate)))
}

pub(super) fn pdf_presentation_load_open(
    job: &mut PdfPresentationBridge,
    view: &PictureView,
) -> bool {
    let Some(Request::Load(index)) = job.pending.take() else {
        return false;
    };
    let expected = job.expected.take();
    let result = match (expected, sources::describe_open(view)) {
        (Some((expected_index, width, height, bytes)), Ok((actual_w, actual_h, actual_bytes)))
            if expected_index == index
                && width == actual_w
                && height == actual_h
                && bytes == actual_bytes =>
        {
            sources::snapshot_open_after_admission(view)
        }
        (_, Err(error)) => Err(error),
        _ => Err(io::Error::other("open PDF source changed before snapshot")),
    };
    job.worker
        .as_ref()
        .is_some_and(|worker| worker.reply(Reply::Load(result.map(Box::new))))
}

pub(super) fn pdf_presentation_refuse_source(job: &mut PdfPresentationBridge) -> bool {
    let Some(worker) = &job.worker else {
        return false;
    };
    let Some(request) = job.pending.take() else {
        return false;
    };
    job.expected = None;
    let reason = || {
        io::Error::new(
            io::ErrorKind::Unsupported,
            "PDF presentation source is unavailable",
        )
    };
    let response = match request {
        Request::Estimate(_) => Reply::Estimate(Err(reason())),
        Request::Admission(bytes) => {
            let _ = bytes;
            Reply::Admission(false)
        }
        Request::Load(index) => {
            let _ = index;
            Reply::Load(Err(reason()))
        }
    };
    worker.reply(response)
}

pub(super) fn pdf_presentation_cancel(job: &PdfPresentationBridge) {
    if let Some(worker) = &job.worker {
        worker.cancel();
    }
}

pub(super) fn pdf_presentation_finish(job: &mut PdfPresentationBridge) -> bool {
    let Some(worker) = &mut job.worker else {
        return false;
    };
    if worker.running() {
        return false;
    }
    let result = worker.finish();
    job.worker = None;
    match result {
        Ok(()) => true,
        Err(error) => {
            job.error = error.to_string();
            false
        }
    }
}

pub(super) fn pdf_presentation_error(job: &PdfPresentationBridge) -> QString {
    QString::from(job.error.as_str())
}
