//! Asynchronous contact-sheet staging; publication remains under the frame.

#[path = "contact_sheet_budget.rs"]
mod contact_sheet_budget;
#[path = "contact_sheet_job.rs"]
mod contact_sheet_job;

pub(in crate::cxxqt_object) use self::contact_sheet_job::install_generated_page;
use self::contact_sheet_job::{install_page, ContactSheetSettings, ContactSheetWorker};
use super::qobject::PictureView;
use super::{helpers, qobject};
use cxx_qt::CxxQtType;
use cxx_qt_lib::{QString, QStringList};
use pictura_core::{ColorMode, Document};
use std::pin::Pin;

pub struct ContactSheetBridge {
    worker: Option<ContactSheetWorker>,
    pages: Vec<Option<Document>>,
    error: String,
    reservation: Option<std::sync::Arc<pictura_core::memory::Reservation<'static>>>,
}

fn reserve_job(
    bytes: u64,
) -> Result<std::sync::Arc<pictura_core::memory::Reservation<'static>>, String> {
    pictura_core::memory::governor()
        .reserve(bytes, "contact sheets")
        .map(std::sync::Arc::new)
        .map_err(|error| error.to_string())
}

pub(super) fn contact_sheet_start(
    view: &PictureView,
    paths: &QStringList,
    config: &super::open_jobs::ffi::ContactSheetConfig,
) -> Box<ContactSheetBridge> {
    let mode = match config.mode {
        0 => Some(ColorMode::Rgb),
        1 => Some(ColorMode::Grayscale),
        2 => Some(ColorMode::Cmyk),
        3 => Some(ColorMode::Lab),
        _ => None,
    };
    let grid = pictura_render::SheetGrid {
        width: f64::from(config.width),
        height: f64::from(config.height),
        columns: config.columns,
        rows: config.rows,
        horizontal_gap: config.horizontal_gap,
        vertical_gap: config.vertical_gap,
        caption_height: config.caption_height,
        down_first: config.down_first,
    };
    let paths = super::layer_codec::list_of_strings(paths);
    if mode.is_none()
        || paths.is_empty()
        || grid.cell(0).is_none()
        || !config.ppi.is_finite()
        || config.ppi <= 0.0
        || config.ppi > 65535.0
        || (config.captions
            && (!config.font_size.is_finite()
                || config.font_size <= 0.0
                || config.caption_height <= 0.0))
    {
        return Box::new(ContactSheetBridge {
            worker: None,
            pages: Vec::new(),
            error: "Invalid contact-sheet settings or empty source list".into(),
            reservation: None,
        });
    }
    let estimate = match contact_sheet_budget::estimate(paths.len(), grid, config.captions) {
        Ok(bytes) => bytes,
        Err(error) => {
            return Box::new(ContactSheetBridge {
                worker: None,
                pages: Vec::new(),
                error: error.into(),
                reservation: None,
            })
        }
    };
    let reservation = match reserve_job(estimate) {
        Ok(reservation) => reservation,
        Err(error) => {
            return Box::new(ContactSheetBridge {
                worker: None,
                pages: Vec::new(),
                error,
                reservation: None,
            })
        }
    };
    let rust = view.rust();
    let settings = ContactSheetSettings {
        grid,
        ppi: config.ppi,
        rotate: config.rotate,
        caption: config
            .captions
            .then(|| (config.font.clone(), config.font_size)),
        mode: mode.expect("checked mode"),
        flatten: config.flatten,
        working_cmyk: rust.colors.working_cmyk().clone(),
        working_gray: rust.colors.working_gray().clone(),
        conversion: rust.colors.conversion_options(),
    };
    let worker = ContactSheetWorker::start(
        paths,
        settings,
        rust.colors.color_policy(),
        Some(reservation.clone()),
    );
    Box::new(ContactSheetBridge {
        worker: Some(worker),
        pages: Vec::new(),
        error: String::new(),
        reservation: Some(reservation),
    })
}

pub(super) fn contact_sheet_running(job: &ContactSheetBridge) -> bool {
    job.worker.as_ref().is_some_and(ContactSheetWorker::running)
}
pub(super) fn contact_sheet_progress(job: &ContactSheetBridge) -> u32 {
    job.worker.as_ref().map_or(0, ContactSheetWorker::progress)
}
pub(super) fn contact_sheet_admission_request(job: &ContactSheetBridge) -> i32 {
    job.worker
        .as_ref()
        .and_then(ContactSheetWorker::admission_request)
        .and_then(|page| i32::try_from(page).ok())
        .unwrap_or(-1)
}
pub(super) fn contact_sheet_answer_admission(job: &ContactSheetBridge, admitted: bool) -> bool {
    job.worker
        .as_ref()
        .is_some_and(|worker| worker.answer_admission(admitted))
}
pub(super) fn contact_sheet_cancel(job: &ContactSheetBridge) {
    if let Some(worker) = &job.worker {
        worker.cancel();
    }
}
pub(super) fn contact_sheet_finish(job: &mut ContactSheetBridge) -> bool {
    let Some(worker) = &mut job.worker else {
        return false;
    };
    if worker.running() {
        return false;
    }
    match worker.finish() {
        Ok(pages) => {
            job.pages = pages.into_iter().map(Some).collect();
            job.worker = None;
            true
        }
        Err(error) => {
            job.error = error.to_owned();
            job.worker = None;
            false
        }
    }
}
pub(super) fn contact_sheet_error(job: &ContactSheetBridge) -> QString {
    QString::from(job.error.as_str())
}
pub(super) fn contact_sheet_page_count(job: &ContactSheetBridge) -> u32 {
    let _reservation = &job.reservation;
    job.pages.len().min(u32::MAX as usize) as u32
}
pub(super) fn contact_sheet_install(
    job: &mut ContactSheetBridge,
    index: u32,
    view: Pin<&mut PictureView>,
) -> bool {
    let Some(page) = job.pages.get_mut(index as usize).and_then(Option::take) else {
        return false;
    };
    install_page(view, page);
    true
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn governor_refusal_stops_before_worker_start() {
        struct Reset;
        impl Drop for Reset {
            fn drop(&mut self) {
                super::super::helpers::memory_gate::set_cgroup_for_test(-1, 0);
            }
        }
        let _reset = Reset;
        super::super::helpers::memory_gate::set_cgroup_for_test(
            256 * 1024 * 1024,
            256 * 1024 * 1024,
        );
        assert!(reserve_job(1024).is_err());
    }

    #[test]
    fn staged_pages_keep_reservation_until_bridge_is_dropped() {
        let reservation = std::sync::Arc::new(
            pictura_core::memory::governor()
                .reserve(1, "contact-sheet staging test")
                .unwrap(),
        );
        let weak = std::sync::Arc::downgrade(&reservation);
        let mut job = ContactSheetBridge {
            worker: None,
            pages: vec![None],
            error: String::new(),
            reservation: Some(reservation.clone()),
        };
        drop(reservation);
        assert_eq!(contact_sheet_page_count(&job), 1);
        assert!(weak.upgrade().is_some());
        job.pages.clear();
        assert!(
            weak.upgrade().is_some(),
            "reservation remains held through installation"
        );
        drop(job);
        assert!(weak.upgrade().is_none());
    }
}
