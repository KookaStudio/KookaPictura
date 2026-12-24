use super::super::super::super::helpers_composite::buffer_to_image;
use super::super::super::canvas_proxy::scaled_stack_params;
use super::*;
use crate::cxxqt_object::filter_tools::{
    gallery_ready::ReadyPreview,
    smart_apply,
    smart_proxy::{render_smart_proxy, SmartProxyInput},
};

struct GalleryRequest {
    doc: Document,
    selection: Option<Coverage>,
    path: String,
    filters: Vec<Filter>,
    smart: Option<(SmartProxyInput, Vec<pictura_codec::FilterStep>)>,
    /// Stands in for a Smart Object candidate the worker cannot render.
    ready: Option<ReadyPreview>,
    region: PsdRect,
    scale: f64,
    gpu: bool,
    display_profile: bool,
    source_state: SourceState,
}

struct Shown {
    buffer: PixelBuffer,
    approximate: bool,
}

type GalleryWorker = (
    JoinHandle<Option<Shown>>,
    Arc<JobProgress>,
    SourceState,
    String,
);

#[derive(Default)]
pub(super) struct GalleryJob {
    running: Option<GalleryWorker>,
    pending: Option<GalleryRequest>,
    thumbnail: Option<GalleryWorker>,
    /// Whether the last delivered preview was filtered from display pixels.
    approximate: bool,
}

impl GalleryJob {
    pub(super) fn retire(self) {
        if self.running.is_none() && self.thumbnail.is_none() {
            return;
        }
        for (_, token, _, _) in self.running.iter().chain(self.thumbnail.iter()) {
            token.cancel();
        }
        retirement::enqueue(move || {
            for (handle, _, _, _) in self.running.into_iter().chain(self.thumbnail) {
                let _ = handle.join();
            }
            drop(self.pending);
        });
    }
}

impl FilterJobs {
    pub(super) fn cancel_gallery(&mut self) {
        if let Some(gallery) = self.gallery.take() {
            gallery.retire();
        }
    }
}

fn launch(
    mut request: GalleryRequest,
    hold: Option<Arc<gui_test_support::Hold>>,
) -> Option<GalleryWorker> {
    let token = JobProgress::new();
    let worker_token = token.clone();
    let closed = retirement::current();
    let gui_worker = hold.as_ref().map(|hold| hold.worker(&token));
    let source_state = request.source_state;
    let path = request.path.clone();
    let handle = std::thread::Builder::new()
        .name("filter-gallery-preview".into())
        .spawn(move || {
            let _gui_worker = gui_worker;
            if !closed.wait(&worker_token) {
                return None;
            }
            pictura_core::job::scope(&worker_token, || {
                let mut approximate = false;
                let result = if let Some((smart, steps)) = &request.smart {
                    let candidate = render_smart_proxy(
                        smart,
                        &request.doc,
                        steps,
                        !request.display_profile,
                        request.region,
                        request.scale,
                        usize::MAX,
                    );
                    if worker_token.cancelled() {
                        return None;
                    }
                    if let Some(candidate) = candidate {
                        candidate
                    } else {
                        approximate = true;
                        request.ready.take()?.render()?
                    }
                } else {
                    let proxy = pictura_render::FilterProxy::new(
                        &request.doc,
                        request.selection.as_ref(),
                        request.region,
                        request.scale,
                    )?;
                    if worker_token.cancelled() {
                        return None;
                    }
                    let result = proxy
                        .render(&request.path, &request.filters, request.gpu)
                        .ok();
                    if worker_token.cancelled() {
                        return None;
                    }
                    result.or_else(|| proxy.render("", &[], false).ok())?
                };
                let result = if request.display_profile {
                    composite::display(&request.doc, &result).ok()?
                } else {
                    result
                };
                gui_test_support::checkpoint(&worker_token, "preview-filtered");
                (!worker_token.cancelled()).then_some(Shown {
                    buffer: result,
                    approximate,
                })
            })
        });
    match handle {
        Ok(handle) => Some((handle, token, source_state, path)),
        Err(_) => {
            token.cancel();
            None
        }
    }
}

#[allow(clippy::too_many_arguments)]
pub(in crate::cxxqt_object) fn filter_gallery_preview_start(
    mut view: Pin<&mut PictureView>,
    kinds: &QStringList,
    params: &QList<f64>,
    x: i32,
    y: i32,
    w: i32,
    h: i32,
    scale: f64,
) -> bool {
    let mut rust = view.as_mut().rust_mut();
    if super::super::super::depth_refusal("cutout", rust.session.doc.as_ref()).is_some()
        || super::super::super::native_target_refusal(&rust).is_some()
    {
        return false;
    }
    let Some((mut doc, selection)) = pre_preview_sources(&rust) else {
        return false;
    };
    let Some(path) = rust.layer_target.single().map(str::to_owned) else {
        return false;
    };
    let mut ready = None;
    let (filters, smart) = if smart_apply::on_smart_object(&rust) {
        let names: Vec<String> = QList::<QString>::from(kinds)
            .iter()
            .map(ToString::to_string)
            .collect();
        let values: Vec<f64> = params.into_iter().copied().collect();
        let steps = if names.is_empty() && values.is_empty() {
            Vec::new()
        } else {
            let Some(steps) = smart_apply::stack_steps(&names, &values) else {
                return false;
            };
            steps
        };
        let Some((input, source)) = SmartProxyInput::capture(&rust) else {
            return false;
        };
        doc = source;
        ready = ReadyPreview::capture(&rust, kinds, params);
        (Vec::new(), Some((input, steps)))
    } else {
        let scaled = scaled_stack_params(kinds, params, scale);
        let Some(filters) = resolve_stack(kinds, &scaled) else {
            return false;
        };
        (filters, None)
    };
    let request = GalleryRequest {
        doc,
        selection,
        path,
        filters,
        smart,
        ready,
        region: PsdRect {
            top: y,
            left: x,
            bottom: y.saturating_add(h.max(0)),
            right: x.saturating_add(w.max(0)),
        },
        scale,
        gpu: rust.gpu_compute,
        display_profile: false,
        source_state: commit_source_state(&rust),
    };
    queue_preview(&mut rust, request)
}

pub(in crate::cxxqt_object) fn filter_pane_preview_start(
    mut view: Pin<&mut PictureView>,
    kind: &QString,
    params: &QList<f64>,
    max_edge: i32,
) -> bool {
    let kind = kind.to_string();
    if max_edge <= 0 || !crate::cxxqt_object::filter_map::is_filter_command(&kind) {
        return false;
    }
    let params: Vec<f64> = params.into_iter().copied().collect();
    let mut rust = view.as_mut().rust_mut();
    let Some((mut doc, selection)) = pre_preview_sources(&rust) else {
        return false;
    };
    let Some(path) = rust.layer_target.single().map(str::to_owned) else {
        return false;
    };
    let (filters, smart) = if smart_apply::on_smart_object(&rust) {
        let Some(step) = smart_apply::single_step(&kind, &params) else {
            return false;
        };
        let Some((input, source)) = SmartProxyInput::capture(&rust) else {
            return false;
        };
        doc = source;
        (Vec::new(), Some((input, vec![step])))
    } else {
        (
            filter_from_kind_params(&kind, &params)
                .into_iter()
                .collect(),
            None,
        )
    };
    let region = PsdRect {
        top: 0,
        left: 0,
        bottom: doc.height as i32,
        right: doc.width as i32,
    };
    let scale = f64::from(max_edge) / f64::from(doc.width.max(doc.height).max(1));
    let request = GalleryRequest {
        doc,
        selection,
        path,
        filters,
        smart,
        ready: None,
        region,
        scale,
        gpu: false,
        display_profile: true,
        source_state: commit_source_state(&rust),
    };
    queue_preview(&mut rust, request)
}

fn ready_gallery_slot(rust: &mut PictureViewRust, sample: bool) -> Option<&mut GalleryJob> {
    if !retirement::current().ensure_ready() {
        return None;
    }
    let slot = if sample {
        &mut rust.filter_jobs.gallery_sample
    } else {
        &mut rust.filter_jobs.gallery
    };
    Some(slot.get_or_insert_with(GalleryJob::default))
}

fn queue_preview(rust: &mut PictureViewRust, request: GalleryRequest) -> bool {
    let hold = rust.filter_jobs.preview_hold.clone();
    let Some(gallery) = ready_gallery_slot(rust, false) else {
        return false;
    };
    if let Some((_, token, _, _)) = &gallery.running {
        token.cancel();
        gallery.pending = Some(request);
        true
    } else {
        gallery.running = launch(request, hold);
        gallery.running.is_some()
    }
}

pub(in crate::cxxqt_object) fn filter_gallery_preview_busy(view: &PictureView) -> bool {
    view.rust()
        .filter_jobs
        .gallery
        .as_ref()
        .is_some_and(|job| job.running.is_some() || job.pending.is_some())
}

fn same_source(
    expected: SourceState,
    path: &str,
    current: SourceState,
    target: Option<&str>,
) -> bool {
    expected == current && target == Some(path)
}

pub(in crate::cxxqt_object) fn filter_gallery_preview_poll(
    mut view: Pin<&mut PictureView>,
) -> QImage {
    let mut rust = view.as_mut().rust_mut();
    let source_state = commit_source_state(&rust);
    let target = rust.layer_target.single().map(str::to_owned);
    let hold = rust.filter_jobs.preview_hold.clone();
    let Some(gallery) = rust.filter_jobs.gallery.as_mut() else {
        return QImage::default();
    };
    if gallery
        .running
        .as_ref()
        .is_some_and(|(handle, _, _, _)| !handle.is_finished())
    {
        return QImage::default();
    }
    let result = gallery
        .running
        .take()
        .and_then(|(handle, token, state, path)| {
            let result = handle.join().ok().flatten();
            if token.cancelled() || !same_source(state, &path, source_state, target.as_deref()) {
                None
            } else {
                result
            }
        });
    if let Some(request) = gallery.pending.take() {
        if same_source(
            request.source_state,
            &request.path,
            source_state,
            target.as_deref(),
        ) {
            gallery.running = launch(request, hold);
        }
        return QImage::default();
    }
    gallery.approximate = result.as_ref().is_some_and(|shown| shown.approximate);
    result.map_or_else(QImage::default, |shown| buffer_to_image(&shown.buffer))
}

pub(in crate::cxxqt_object) fn filter_gallery_preview_approximate(view: &PictureView) -> bool {
    view.rust()
        .filter_jobs
        .gallery
        .as_ref()
        .is_some_and(|job| job.approximate)
}

pub(in crate::cxxqt_object) fn filter_gallery_preview_cancel(mut view: Pin<&mut PictureView>) {
    view.as_mut().rust_mut().filter_jobs.cancel_gallery();
}

fn swap_sample(rust: &mut PictureViewRust) {
    let main = rust.filter_jobs.gallery.take();
    rust.filter_jobs.gallery = rust.filter_jobs.gallery_sample.take();
    rust.filter_jobs.gallery_sample = main;
}

impl FilterJobs {
    pub(super) fn cancel_gallery_sample(&mut self) {
        if let Some(gallery) = &mut self.gallery_sample {
            gallery.pending = None;
            if let Some((_, token, _, _)) = &gallery.running {
                token.cancel();
            }
            if let Some((_, token, _, _)) = &gallery.thumbnail {
                token.cancel();
            }
        }
    }
}

#[allow(clippy::too_many_arguments)]
pub(in crate::cxxqt_object) fn filter_gallery_sample_start(
    mut view: Pin<&mut PictureView>,
    x: i32,
    y: i32,
    w: i32,
    h: i32,
    scale: f64,
) -> bool {
    swap_sample(&mut view.as_mut().rust_mut());
    let started = filter_gallery_preview_start(
        view.as_mut(),
        &QStringList::default(),
        &QList::default(),
        x,
        y,
        w,
        h,
        scale,
    );
    swap_sample(&mut view.as_mut().rust_mut());
    started
}

pub(in crate::cxxqt_object) fn filter_gallery_sample_busy(view: &PictureView) -> bool {
    view.rust()
        .filter_jobs
        .gallery_sample
        .as_ref()
        .is_some_and(|job| job.running.is_some() || job.pending.is_some())
}

pub(in crate::cxxqt_object) fn filter_gallery_sample_poll(
    mut view: Pin<&mut PictureView>,
) -> QImage {
    swap_sample(&mut view.as_mut().rust_mut());
    let image = filter_gallery_preview_poll(view.as_mut());
    swap_sample(&mut view.as_mut().rust_mut());
    image
}

pub(in crate::cxxqt_object) fn filter_gallery_sample_cancel(mut view: Pin<&mut PictureView>) {
    view.as_mut().rust_mut().filter_jobs.cancel_gallery_sample();
}

#[allow(clippy::too_many_arguments)]
pub(in crate::cxxqt_object) fn filter_gallery_thumbnail_start(
    mut view: Pin<&mut PictureView>,
    rgba: &cxx_qt_lib::QByteArray,
    width: i32,
    height: i32,
    kind: &QString,
    params: &QList<f64>,
    scale: f64,
) -> bool {
    let (Ok(w), Ok(h)) = (u32::try_from(width), u32::try_from(height)) else {
        return false;
    };
    let values: Vec<f64> = params.into_iter().copied().collect();
    let params = super::super::super::super::filter_map::descriptor::scale_pixel_params(
        &kind.to_string(),
        &values,
        scale,
    );
    let Some(filter) = filter_from_kind_params(&kind.to_string(), &params) else {
        return false;
    };
    let Some(mut buffer) = super::super::super::imp::rgba_to_buffer(rgba.as_slice(), w, h) else {
        return false;
    };
    let mut rust = view.as_mut().rust_mut();
    let state = commit_source_state(&rust);
    let Some(path) = rust.layer_target.anchor().map(str::to_owned) else {
        return false;
    };
    let hold = rust.filter_jobs.preview_hold.clone();
    let Some(gallery) = ready_gallery_slot(&mut rust, true) else {
        return false;
    };
    if gallery
        .thumbnail
        .as_ref()
        .is_some_and(|(handle, _, _, _)| !handle.is_finished())
    {
        return false;
    }
    if let Some((handle, _, _, _)) = gallery.thumbnail.take() {
        let _ = handle.join();
    }
    let token = JobProgress::new();
    let worker_token = token.clone();
    let closed = retirement::current();
    let gui_worker = hold.as_ref().map(|hold| hold.thumbnail_worker(&token));
    let handle = std::thread::Builder::new()
        .name("filter-gallery-thumbnail".into())
        .spawn(move || {
            let _gui_worker = gui_worker;
            if !closed.wait(&worker_token) {
                return None;
            }
            pictura_core::job::scope(&worker_token, || {
                pictura_filters::apply(&filter, &mut buffer).ok()?;
                gui_test_support::checkpoint(&worker_token, "preview-filtered");
                if worker_token.cancelled() {
                    None
                } else {
                    Some(Shown {
                        buffer,
                        approximate: false,
                    })
                }
            })
        });
    match handle {
        Ok(handle) => {
            gallery.thumbnail = Some((handle, token, state, path));
            true
        }
        Err(_) => {
            token.cancel();
            false
        }
    }
}

pub(in crate::cxxqt_object) fn filter_gallery_thumbnail_busy(view: &PictureView) -> bool {
    view.rust()
        .filter_jobs
        .gallery_sample
        .as_ref()
        .and_then(|job| job.thumbnail.as_ref())
        .is_some_and(|(handle, _, _, _)| !handle.is_finished())
}

pub(in crate::cxxqt_object) fn filter_gallery_thumbnail_poll(
    mut view: Pin<&mut PictureView>,
) -> QImage {
    let mut rust = view.as_mut().rust_mut();
    let state = commit_source_state(&rust);
    let target = rust.layer_target.anchor().map(str::to_owned);
    let Some(gallery) = rust.filter_jobs.gallery_sample.as_mut() else {
        return QImage::default();
    };
    if gallery
        .thumbnail
        .as_ref()
        .is_some_and(|(handle, _, _, _)| !handle.is_finished())
    {
        return QImage::default();
    }
    let Some((handle, token, expected, path)) = gallery.thumbnail.take() else {
        return QImage::default();
    };
    let result = handle.join().ok().flatten();
    if token.cancelled() || !same_source(expected, &path, state, target.as_deref()) {
        return QImage::default();
    }
    result.map_or_else(QImage::default, |shown| buffer_to_image(&shown.buffer))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn gallery_preview_and_thumbnail_refuse_without_worker_cleanup() {
        let retired = retirement::current();
        for sample in [false, true] {
            let mut rust = PictureViewRust::default();
            retired.fail_next_start_for_test();
            assert!(ready_gallery_slot(&mut rust, sample).is_none());
            assert!(rust.filter_jobs.gallery.is_none());
            assert!(rust.filter_jobs.gallery_sample.is_none());
            drop(rust);
            assert!(!retired.pending());
        }
    }

    #[test]
    fn reopened_gallery_can_cancel_while_old_workers_retire() {
        let retired = retirement::current();
        assert!(retired.ensure_ready());
        let (ready, entered) = std::sync::mpsc::channel();
        let (release, held) = std::sync::mpsc::channel();
        let timeout = std::time::Duration::from_secs(5);
        retirement::enqueue(move || {
            let _ = ready.send(());
            let _ = held.recv_timeout(timeout);
        });
        entered.recv_timeout(timeout).expect("retirement began");

        let request = GalleryRequest {
            doc: Document::new(
                192,
                128,
                pictura_core::ColorMode::Rgb,
                pictura_core::BitDepth::Eight,
            ),
            selection: None,
            path: "0".into(),
            filters: Vec::new(),
            smart: None,
            ready: None,
            region: PsdRect {
                top: 0,
                left: 0,
                right: 192,
                bottom: 128,
            },
            scale: 1.0,
            gpu: false,
            display_profile: false,
            source_state: (0, 0, 0, 0, 0, None),
        };
        let (worker, token, _, _) = launch(request, None).expect("queued Gallery worker");
        token.cancel();
        let deadline = std::time::Instant::now() + timeout;
        while !worker.is_finished() && std::time::Instant::now() < deadline {
            std::thread::yield_now();
        }
        let stopped = worker.is_finished();
        let was_pending = retired.pending();
        let _ = release.send(());
        assert!(stopped && was_pending);
        assert!(worker.join().unwrap().is_none());
    }

    #[test]
    fn gallery_result_rejects_target_and_selection_changes_independently() {
        let captured = (1, 2, 3, 4, 5, Some(6));
        assert!(same_source(captured, "0", captured, Some("0")));
        assert!(!same_source(captured, "0", captured, Some("1")));
        let selection_changed = (1, 2, 3, 7, 5, Some(6));
        assert!(!same_source(captured, "0", selection_changed, Some("0")));
    }
}
