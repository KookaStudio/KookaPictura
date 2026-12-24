//! Staged workspace open and acceptance for Vanishing Point.

use std::sync::Arc;

use pictura_core::job::{self, JobProgress};
use pictura_core::{ColorMode, Document, PsdRect};
use pictura_filters::{VpCanvas, VpEdit, VpEditor, VpPatch, VpPlanes, VpValidity};

use super::super::super::helpers::active_pixel_layer;
use super::super::super::helpers_composite::{layer_buffer, write_job_rgba_bytes};
use super::super::hidden_layer_rgba;
use super::super::jobs::check_job;
use super::super::workspace_render::Frame;

pub(super) fn prepare(
    mut doc: Document,
    path: &str,
    kept: Option<Arc<VpPlanes>>,
    job: &Arc<JobProgress>,
) -> Option<(VpEditor, PsdRect)> {
    job::scope(job, || {
        let layer = active_pixel_layer(&doc, Some(path))?;
        let frame = layer.rect;
        let mut pixels = Frame::allocate(frame.width(), frame.height(), job)?;
        {
            let planar = layer_buffer(layer)?;
            write_job_rgba_bytes(&planar, &mut pixels.rgba)?;
        }
        check_job("vp-layer-packed").ok()?;
        let canvas = VpCanvas::new(
            pixels.width as usize,
            pixels.height as usize,
            frame.left,
            frame.top,
            pixels.rgba,
        )?;
        let backdrop = hidden_layer_rgba(&mut doc, path);
        if job.cancelled() {
            return None;
        }
        let planes = match kept.filter(|p| p.size() == (doc.width, doc.height)) {
            Some(planes) => planes.clone_cancellable()?,
            None => VpPlanes::new(doc.width, doc.height),
        };
        let mut editor = VpEditor::new(planes);
        editor.attach_cancellable(canvas, backdrop, doc.mode == ColorMode::Grayscale)?;
        Some((editor, frame))
    })
}

pub(super) fn finish(
    mut editor: VpEditor,
    frame: PsdRect,
    render_grids: bool,
    job: &Arc<JobProgress>,
) -> Option<(VpEdit, VpPlanes)> {
    job::scope(job, || {
        editor.finish_float_cancellable()?;
        let patch = editor
            .changed_patch_cancellable()?
            .map(|(x, y, width, height, rgba)| VpPatch {
                x,
                y,
                width,
                height,
                rgba: Arc::new(rgba),
            });
        let planes = editor.into_planes();
        let mut lines = Vec::new();
        if render_grids {
            let shift = |point: (f64, f64)| {
                (
                    point.0 - f64::from(frame.left),
                    point.1 - f64::from(frame.top),
                )
            };
            for i in 0..planes.len() {
                if job.cancelled() {
                    return None;
                }
                if planes.validity(i) != VpValidity::Valid {
                    continue;
                }
                let corners = planes.corners(i);
                lines.extend((0..4).map(|k| [shift(corners[k]), shift(corners[(k + 1) % 4])]));
                lines.extend(
                    planes
                        .grid_lines_cancellable(i)?
                        .into_iter()
                        .map(|[a, b]| [shift(a), shift(b)]),
                );
                check_job("vp-finish-grid").ok()?;
            }
        }
        (!job.cancelled()).then_some((VpEdit { patch, lines }, planes))
    })
}

#[cfg(test)]
mod tests {
    use super::super::super::jobs::workspace_pause_once;
    use super::*;
    use crate::cxxqt_object::picture::readers_fixture::layered;

    #[test]
    fn vanishing_point_preparation_cancels_after_layer_and_backdrop_work() {
        for stage in ["vp-layer-packed", "vp-backdrop-band"] {
            let token = JobProgress::new();
            let pause = workspace_pause_once(&token, stage);
            let worker_token = token.clone();
            let worker = std::thread::spawn(move || {
                prepare(layered(420, 345, false), "1", None, &worker_token)
            });
            let reached = pause.wait();
            token.cancel();
            pause.release();
            assert!(reached && !pause.did_work(), "{stage}");
            assert!(worker.join().unwrap().is_none());
        }
    }

    #[test]
    fn vanishing_point_finish_grid_matches_reference_and_cancels() {
        let mut planes = VpPlanes::new(180, 160);
        assert_eq!(
            planes.add([(12.0, 10.0), (112.0, 10.0), (112.0, 110.0), (12.0, 110.0)]),
            0
        );
        let frame = PsdRect {
            left: 4,
            top: -3,
            right: 180,
            bottom: 160,
        };
        let expected = planes.rendered_grid(-4.0, 3.0);
        assert!(!expected.is_empty());
        let active = JobProgress::new();
        let (edit, _) = finish(VpEditor::new(planes.clone()), frame, true, &active).unwrap();
        assert_eq!(edit.lines, expected);

        let cancelled = JobProgress::new();
        let pause = workspace_pause_once(&cancelled, "vp-finish-grid");
        let worker_token = cancelled.clone();
        let worker =
            std::thread::spawn(move || finish(VpEditor::new(planes), frame, true, &worker_token));
        let reached = pause.wait();
        cancelled.cancel();
        pause.release();
        assert!(reached && !pause.did_work());
        assert!(worker.join().unwrap().is_none());
    }
}
