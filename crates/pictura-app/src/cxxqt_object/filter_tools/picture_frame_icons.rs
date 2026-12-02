//! Background rendering for the Picture Frame preset picker.

use std::sync::{LazyLock, Mutex};

use cxx_qt_lib::QImage;
use pictura_core::{job::JobProgress, PixelBuffer};
use pictura_filters::{catalogue::default_filter, Filter, FilterKind};

use super::super::helpers_composite::{rgba_image, write_job_rgba_bytes};
use super::jobs::check_job;
use super::workspace_render::{Frame, Queue};

static ICONS: LazyLock<Mutex<Queue>> = LazyLock::new(|| Mutex::new(Queue::default()));

fn render(size: i32, count: i32, job: &JobProgress) -> Option<Frame> {
    let mut atlas = Frame::allocate(size, size.checked_mul(count)?, job)?;
    let icon_len = (size as usize).checked_mul(size as usize)?.checked_mul(4)?;
    let mut base = PixelBuffer::new(size as u32, size as u32, 4);
    base.data.as_mut_slice().fill(255);
    let Filter::PictureFrame { mut options } = default_filter(FilterKind::PictureFrame)? else {
        return None;
    };
    for (index, rgba) in atlas.rgba.chunks_exact_mut(icon_len).enumerate() {
        if job.cancelled() {
            return None;
        }
        options.frame = index as u32 + 1;
        let mut icon = base.clone();
        let filter = Filter::PictureFrame {
            options: options.clone(),
        };
        pictura_filters::apply(&filter, &mut icon).ok()?;
        write_job_rgba_bytes(&icon, rgba)?;
        check_job("frame-picker-icon").ok()?;
    }
    Some(atlas)
}

pub(super) fn filter_picture_frame_icons_start(size: i32, count: i32) -> bool {
    if size <= 0 || count <= 0 {
        return false;
    }
    ICONS
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .request(Box::new(move |job| render(size, count, job)))
}

pub(super) fn filter_picture_frame_icons_take() -> QImage {
    let atlas = ICONS.lock().unwrap_or_else(|e| e.into_inner()).poll();
    atlas.map_or_else(QImage::default, |frame| {
        rgba_image(frame.rgba, frame.width, frame.height)
    })
}

pub(super) fn filter_picture_frame_icons_busy() -> bool {
    ICONS.lock().unwrap_or_else(|e| e.into_inner()).busy()
}

pub(super) fn filter_picture_frame_icons_cancel() {
    ICONS.lock().unwrap_or_else(|e| e.into_inner()).cancel();
}

#[cfg(test)]
mod tests {
    use super::super::super::helpers_composite::buffer_to_rgba_bytes;
    use super::super::jobs::workspace_pause_once;
    use super::*;
    use pictura_core::job;

    #[test]
    fn picture_frame_picker_matches_icons_and_cancels_partial_atlas() {
        let on = JobProgress::new();
        let result = job::scope(&on, || render(48, 47, &on)).unwrap();
        let Filter::PictureFrame { mut options } =
            default_filter(FilterKind::PictureFrame).unwrap()
        else {
            panic!("expected Picture Frame options");
        };
        for index in [0, 14, 46] {
            options.frame = index as u32 + 1;
            let mut reference = PixelBuffer::new(48, 48, 4);
            reference.data.as_mut_slice().fill(255);
            pictura_filters::apply(
                &Filter::PictureFrame {
                    options: options.clone(),
                },
                &mut reference,
            )
            .unwrap();
            let start = index * 48 * 48 * 4;
            assert_eq!(
                &result.rgba[start..start + 48 * 48 * 4],
                buffer_to_rgba_bytes(&reference).as_slice()
            );
        }

        let stopped = JobProgress::new();
        let pause = workspace_pause_once(&stopped, "frame-picker-icon");
        let worker_job = stopped.clone();
        let worker =
            std::thread::spawn(move || job::scope(&worker_job, || render(48, 47, &worker_job)));
        let reached = pause.wait();
        stopped.cancel();
        pause.release();
        assert!(reached && !pause.did_work());
        assert!(worker.join().unwrap().is_none());
    }
}
