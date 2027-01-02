use std::sync::Arc;
use std::thread::JoinHandle;

use cxx_qt::CxxQtType;
use cxx_qt_lib::{QImage, QString};
use pictura_codec::{CameraRgb, DevelopedRgb, RawLook, RawSource};
use pictura_core::job::{self, JobProgress};
use pictura_core::{Document, PicturaRawSettings, PsdRect};

use super::{imp, PictureView};
use crate::cxxqt_object::image_view::rgba_image;

#[cfg(test)]
#[path = "preview_worker_tests.rs"]
mod worker_tests;

#[path = "preview_tiles.rs"]
mod tiles;
pub use tiles::{raw_preview_tile_size, raw_preview_tile_submit};

const CROP_EDGE: i32 = 2048;

#[derive(Clone, Copy, PartialEq, Eq)]
struct Request {
    generation: u64,
    level: u32,
}

struct Pending {
    request: Request,
    text: String,
    max_dim: i32,
    flags: i32,
    tile: Option<PsdRect>,
}

// One active worker per stream. The GUI poll starts only the latest replacement
// after its cancelled predecessor releases the level buffers.
struct Active {
    request: Request,
    token: Arc<JobProgress>,
    handle: JoinHandle<Option<PreparedLevel>>,
}

#[derive(Clone)]
enum Source {
    Camera {
        source: Arc<RawSource>,
        preview: Arc<CameraRgb>,
        look: Arc<RawLook>,
        rendered: bool,
    },
    Layer(Arc<Document>, String),
}

pub struct RawPreviewDetail {
    source: Option<Source>,
    job: Option<Active>,
    queued: Option<Pending>,
    expected: Option<Request>,
    completed: Option<Request>,
    prepared: Option<PreparedLevel>,
}

struct PreparedLevel {
    #[cfg(test)]
    developed_pixels: usize,
    width: usize,
    height: usize,
    size: [i32; 2],
    rgba: Vec<u8>,
    display: Option<Vec<u8>>,
    tile: bool,
    histogram: Vec<u32>,
}

fn cancelled() -> bool {
    job::current().is_some_and(|job| job.cancelled())
}

fn gray(px: &[u8]) -> u8 {
    ((u16::from(px[0]) * 11 + u16::from(px[1]) * 16 + u16::from(px[2]) * 5) / 32) as u8
}

impl PreparedLevel {
    fn new(width: usize, height: usize, rgba: Vec<u8>) -> Self {
        Self {
            width,
            height,
            size: [width as i32, height as i32],
            rgba,
            display: None,
            tile: false,
            #[cfg(test)]
            developed_pixels: width * height,
            histogram: Vec::new(),
        }
    }

    fn camera(image: DevelopedRgb) -> Option<Self> {
        let mut rgba = Vec::with_capacity(image.width * image.height * 4);
        for row in image.rgb.chunks_exact(image.width * 3) {
            if cancelled() {
                return None;
            }
            for px in row.as_chunks::<3>().0 {
                rgba.extend([imp::to8(px[0]), imp::to8(px[1]), imp::to8(px[2]), 255]);
            }
        }
        Some(Self::new(image.width, image.height, rgba))
    }

    // Keep unmarked straight RGBA for picking. Display overlays use full level
    // coordinates so patterns and spot gradients do not restart at crop edges.
    fn finish(self, coarse: bool, flags: i32) -> Option<Self> {
        self.finish_at(coarse, flags, [0, 0])
    }

    fn finish_at(mut self, coarse: bool, flags: i32, [left, top]: [usize; 2]) -> Option<Self> {
        if coarse {
            self.histogram.resize(1024, 0);
        }
        if flags & (1 | 2 | 8) != 0 {
            self.display = Some(Vec::with_capacity(self.rgba.len()));
        }
        if !coarse && self.display.is_none() {
            return Some(self);
        }
        let stride = self.width * 4;
        for (y, row) in self.rgba.chunks_exact(stride).enumerate() {
            if cancelled() {
                return None;
            }
            let below = y.saturating_add(1).min(self.height - 1) * stride;
            for (x, &[r, g, b, a]) in row.as_chunks::<4>().0.iter().enumerate() {
                let luma = gray(&[r, g, b]);
                if coarse {
                    for (channel, value) in [r, g, b, luma].into_iter().enumerate() {
                        self.histogram[channel * 256 + usize::from(value)] += 1;
                    }
                }
                let Some(display) = &mut self.display else {
                    continue;
                };
                let pattern = flags & 4 != 0;
                let px = if flags & 8 != 0 {
                    let right = (x + 1).min(self.width - 1) * 4;
                    let edge = luma
                        .abs_diff(gray(&row[right..]))
                        .saturating_add(luma.abs_diff(gray(&self.rgba[below + x * 4..])))
                        .saturating_mul(6);
                    [edge, edge, edge, 255]
                } else if flags & 1 != 0 && r.max(g).max(b) <= 2 {
                    if pattern && (x + left + y + top) % 6 < 2 {
                        [255; 4]
                    } else {
                        [0, 0, 255, 255]
                    }
                } else if flags & 2 != 0 && r.min(g).min(b) >= 253 {
                    if pattern && (x + left + 5 * (y + top)) % 6 < 2 {
                        [0, 0, 0, 255]
                    } else {
                        [255, 0, 0, 255]
                    }
                } else {
                    [r, g, b, a]
                };
                display.extend(px);
            }
        }
        Some(self)
    }

    fn bytes(&self, display: bool) -> &[u8] {
        if display {
            self.display.as_deref().unwrap_or(&self.rgba)
        } else {
            &self.rgba
        }
    }

    fn crop(&self, rect: PsdRect, display: bool) -> Option<(Vec<u8>, i32, i32)> {
        if rect.is_empty() || rect.width() > CROP_EDGE || rect.height() > CROP_EDGE {
            return None;
        }
        let rect = rect.clip_to(self.width as u32, self.height as u32)?;
        let bytes = self.bytes(display);
        let len = rect.width() as usize * 4;
        let mut crop = Vec::with_capacity(len * rect.height() as usize);
        for y in rect.top..rect.bottom {
            let at = (y as usize * self.width + rect.left as usize) * 4;
            crop.extend_from_slice(&bytes[at..at + len]);
        }
        Some((crop, rect.width(), rect.height()))
    }
}

impl Source {
    fn camera(pending: &imp::PendingRaw) -> Self {
        Self::Camera {
            source: pending.source.clone(),
            preview: pending.preview.clone(),
            look: Arc::new(pending.preview_look.clone()),
            rendered: pending.info.rendered,
        }
    }

    fn size(&self, settings: &PicturaRawSettings) -> Option<[i32; 2]> {
        let (w, h) = match self {
            Self::Camera { source, .. } => imp::developed_size(&source.look, &source.camera),
            Self::Layer(doc, path) => {
                let rect = pictura_render::resolve_path(doc, path)?.rect;
                (rect.width().max(0) as usize, rect.height().max(0) as usize)
            }
        };
        let (w, h) = pictura_render::raw_geometry_size(w, h, &settings.tools);
        Some([w as i32, h as i32])
    }

    fn render(
        &self,
        settings: &PicturaRawSettings,
        max_dim: i32,
        level: u32,
    ) -> Option<PreparedLevel> {
        if cancelled() {
            return None;
        }
        let edge = |w: usize, h: usize| {
            if max_dim > 0 {
                max_dim as usize
            } else {
                w.max(h).div_ceil(1usize << level.min(31))
            }
        };
        let mut frame = match self {
            Self::Camera {
                source,
                preview,
                look,
                rendered,
            } => {
                let (camera, look) = if max_dim > 0 {
                    (preview.as_ref(), look.as_ref())
                } else {
                    (&source.camera, &source.look)
                };
                let copy =
                    pictura_codec::downscale_camera(camera, edge(camera.width, camera.height));
                if cancelled() {
                    return None;
                }
                let scaled = imp::scaled_look(look, camera, &copy);
                let depth = super::rendered::preview_depth(source, &copy, settings);
                let image = super::rendered::develop(
                    *rendered,
                    copy,
                    &scaled,
                    source.as_shot,
                    settings,
                    depth.as_deref(),
                )
                .ok()?;
                PreparedLevel::camera(image)?
            }
            Self::Layer(doc, path) => {
                let rect = pictura_render::resolve_path(doc, path)?.rect;
                if rect.is_empty() {
                    return None;
                }
                let edge = edge(rect.width() as usize, rect.height() as usize) as u32;
                let (w, h) = pictura_render::raw_layer_preview_size(
                    rect.width() as u32,
                    rect.height() as u32,
                    edge,
                );
                // A sparse layer can be much larger than the document. Bound the
                // contiguous adjustment planes before making a full-level fallback.
                let budget = super::super::imp::open_budget().0;
                let pixels = u64::from(w) * u64::from(h);
                if w.max(h) > budget.max_dimension
                    || pixels > budget.max_alloc_bytes / 4
                    || pixels > budget.max_document_bytes / 32
                {
                    return None;
                }
                let layer = pictura_render::preview_pictura_raw(doc, path, settings, edge as i32)?;
                if cancelled() {
                    return None;
                }
                let display = pictura_codec::buffer_to_srgb(doc, &layer);
                let mut rgba = vec![0; display.pixel_count() * 4];
                pictura_render::planar::write_job_rgba_bytes(&display, &mut rgba)?;
                PreparedLevel::new(display.width as usize, display.height as usize, rgba)
            }
        };
        if max_dim > 0 {
            frame.size = self.size(settings)?;
        }
        Some(frame)
    }
}

impl RawPreviewDetail {
    fn new(source: Option<Source>) -> Self {
        Self {
            source,
            job: None,
            queued: None,
            expected: None,
            completed: None,
            prepared: None,
        }
    }

    fn publish(&mut self, expected: Request, got: Request, prepared: Option<PreparedLevel>) {
        if expected == got {
            self.completed = Some(got);
            self.prepared = prepared;
        }
    }

    fn dispatch(&mut self) {
        if self.job.is_some() {
            return;
        }
        let Some(pending) = self.queued.take() else {
            return;
        };
        let request = pending.request;
        let Some(source) = self.source.clone() else {
            self.completed = Some(request);
            return;
        };
        let token = JobProgress::new();
        let worker = token.clone();
        let handle = std::thread::Builder::new()
            .name("raw-preview".into())
            .spawn(move || {
                job::run(&worker, || {
                    let settings = pictura_codec::pictura_raw_from_text(&pending.text);
                    if let Some(rect) = pending.tile {
                        return source.render_tile(&settings, request.level, rect, pending.flags);
                    }
                    source
                        .render(&settings, pending.max_dim, request.level)?
                        .finish(pending.max_dim > 0, pending.flags)
                })
                .ok()
                .flatten()
            });
        match handle {
            Ok(handle) => {
                self.job = Some(Active {
                    request,
                    token,
                    handle,
                })
            }
            Err(_) => self.completed = Some(request),
        }
    }
}

impl Drop for RawPreviewDetail {
    fn drop(&mut self) {
        // The worker owns only immutable snapshots and cannot call back into Qt.
        if let Some(active) = &self.job {
            active.token.cancel();
        }
    }
}

pub fn raw_preview_detail_new(
    view: &PictureView,
    path: &QString,
    raw: bool,
) -> Box<RawPreviewDetail> {
    let source = if raw {
        view.rust().opening.raw().as_deref().map(Source::camera)
    } else {
        view.rust()
            .session
            .doc
            .as_ref()
            .map(|doc| Source::Layer(Arc::new(doc.clone()), path.to_string()))
    };
    Box::new(RawPreviewDetail::new(source))
}

pub fn raw_preview_dimensions(detail: &RawPreviewDetail, settings: &QString) -> Vec<i32> {
    detail
        .source
        .as_ref()
        .and_then(|s| s.size(&pictura_codec::pictura_raw_from_text(&settings.to_string())))
        .map(|size| size.to_vec())
        .unwrap_or_default()
}

pub fn raw_preview_cancel(detail: &mut RawPreviewDetail) {
    if let Some(active) = &detail.job {
        active.token.cancel();
    }
    detail.expected = None;
    detail.queued = None;
    detail.completed = None;
    detail.prepared = None;
}

pub fn raw_preview_submit(
    detail: &mut RawPreviewDetail,
    settings: &QString,
    generation: u64,
    max_dim: i32,
    level: u32,
    flags: i32,
) {
    raw_preview_cancel(detail);
    let request = Request { generation, level };
    detail.expected = Some(request);
    detail.queued = Some(Pending {
        request,
        text: settings.to_string(),
        max_dim,
        flags,
        tile: None,
    });
    detail.dispatch();
}

pub fn raw_preview_ready(detail: &mut RawPreviewDetail, generation: u64) -> i32 {
    if detail
        .job
        .as_ref()
        .is_some_and(|active| active.handle.is_finished())
    {
        let active = detail.job.take().expect("finished job");
        let result = active.handle.join().ok().flatten();
        if let Some(expected) = detail.expected.filter(|_| !active.token.cancelled()) {
            detail.publish(expected, active.request, result);
        }
        detail.dispatch();
    }
    if detail.completed.is_some_and(|r| r.generation == generation) {
        return if detail.prepared.is_some() { 1 } else { -1 };
    }
    if detail
        .queued
        .as_ref()
        .is_some_and(|p| p.request.generation == generation)
        || detail
            .job
            .as_ref()
            .is_some_and(|a| a.request.generation == generation && !a.token.cancelled())
    {
        0
    } else {
        -1
    }
}

pub fn raw_preview_size(detail: &RawPreviewDetail) -> Vec<i32> {
    detail
        .prepared
        .as_ref()
        .map(|p| p.size.to_vec())
        .unwrap_or_default()
}

pub fn raw_preview_histogram(detail: &RawPreviewDetail) -> Vec<u32> {
    detail
        .prepared
        .as_ref()
        .map(|p| p.histogram.clone())
        .unwrap_or_default()
}

fn image(detail: &RawPreviewDetail, display: bool) -> QImage {
    let Some(p) = detail
        .prepared
        .as_ref()
        .filter(|p| p.tile || !p.histogram.is_empty())
    else {
        return QImage::default();
    };
    rgba_image(p.bytes(display).to_vec(), p.width as i32, p.height as i32)
}

pub fn raw_preview_image(detail: &RawPreviewDetail) -> QImage {
    image(detail, false)
}
pub fn raw_preview_display(detail: &RawPreviewDetail) -> QImage {
    image(detail, true)
}

fn crop(
    detail: &RawPreviewDetail,
    x: i32,
    y: i32,
    width: i32,
    height: i32,
    display: bool,
) -> QImage {
    let rect = PsdRect {
        left: x,
        top: y,
        right: x.saturating_add(width),
        bottom: y.saturating_add(height),
    };
    detail
        .prepared
        .as_ref()
        .and_then(|p| p.crop(rect, display))
        .map_or_else(QImage::default, |(bytes, w, h)| rgba_image(bytes, w, h))
}
pub fn raw_preview_detail_crop(
    detail: &mut RawPreviewDetail,
    x: i32,
    y: i32,
    width: i32,
    height: i32,
) -> QImage {
    crop(detail, x, y, width, height, false)
}
pub fn raw_preview_display_crop(
    detail: &mut RawPreviewDetail,
    x: i32,
    y: i32,
    width: i32,
    height: i32,
) -> QImage {
    crop(detail, x, y, width, height, true)
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::cxxqt_object::open_jobs::raw_open::store::{RawStores, StoreKind};
    use crate::cxxqt_object::open_jobs::raw_open::tests::{fixture_dng, pending_with};

    #[test]
    fn raw_preview_discards_superseded_detail() {
        let mut detail = RawPreviewDetail::new(None);
        let latest = Request {
            generation: 2,
            level: 0,
        };
        let obsolete = Request {
            generation: 1,
            level: 0,
        };
        let prepared = || {
            PreparedLevel::camera(DevelopedRgb {
                width: 1,
                height: 1,
                rgb: vec![0, 0, 0],
            })
            .unwrap()
        };
        detail.publish(latest, obsolete, Some(prepared()));
        assert!(detail.prepared.is_none());
        assert!(detail.completed.is_none());
        detail.publish(latest, latest, Some(prepared()));
        assert!(detail.prepared.is_some());
        assert!(detail.completed == Some(latest));
    }

    #[test]
    fn raw_preview_detail_crops_native_pixels() {
        let dir = super::super::tests::temp_dir();
        let path = dir.join("detail.dng");
        std::fs::write(&path, fixture_dng(1104, 8, true, None)).unwrap();
        let pending = pending_with(
            &path,
            &RawStores {
                preferred: StoreKind::Database,
                ignore_dng_sidecar: false,
                database: None,
            },
        );
        assert!(pending.preview.width < pending.source.camera.width);
        let level = Source::camera(&pending)
            .render(&pending.seed, 0, 0)
            .unwrap();
        assert_eq!(level.width, 1104);
        let crop = level
            .crop(
                PsdRect {
                    left: 254,
                    top: 2,
                    right: 259,
                    bottom: 3,
                },
                false,
            )
            .unwrap();
        let begin = 3 * (2 * 1104 + 254);
        let developed = imp::develop_pixels(
            pending.source.camera.clone(),
            &pending.source.look,
            pending.source.as_shot,
            &pending.seed,
        )
        .unwrap();
        let expected: Vec<_> = developed.rgb[begin..begin + 15]
            .as_chunks::<3>()
            .0
            .iter()
            .flat_map(|rgb| [imp::to8(rgb[0]), imp::to8(rgb[1]), imp::to8(rgb[2]), 255])
            .collect();
        assert_eq!(crop.0, expected);
    }
}
