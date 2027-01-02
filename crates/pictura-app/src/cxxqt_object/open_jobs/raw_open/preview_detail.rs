use std::sync::Arc;
use std::thread::JoinHandle;

use cxx_qt::CxxQtType;
use cxx_qt_lib::{QImage, QString};
use pictura_codec::{DevelopedRgb, RawSource};
use pictura_core::{Document, PicturaRawSettings, PsdRect};
use pictura_render::{PyramidLevel, TilePyramid, TileSource};

use super::{imp, PictureView};
use crate::cxxqt_object::image_view::level_display_image;

const CROP_EDGE: i32 = 2048;
const TILE_BUDGET: u64 = 32 * 1024 * 1024;

#[derive(Clone, Copy, PartialEq, Eq)]
struct Request {
    generation: u64,
    level: u32,
}

#[derive(Clone)]
enum Source {
    Camera(Arc<RawSource>, bool),
    Layer(Arc<Document>, String),
}

pub struct RawPreviewDetail {
    source: Option<Source>,
    job: Option<(Request, JoinHandle<Option<PreparedLevel>>)>,
    completed: Option<Request>,
    prepared: Option<PreparedLevel>,
}

struct PreparedLevel {
    width: usize,
    height: usize,
    pixels: Pixels,
    tiles: TilePyramid,
}

enum Pixels {
    Camera(DevelopedRgb),
    Layer(Vec<u8>),
}

impl PreparedLevel {
    fn new(developed: DevelopedRgb) -> Self {
        Self::from_pixels(developed.width, developed.height, Pixels::Camera(developed))
    }

    fn from_pixels(width: usize, height: usize, pixels: Pixels) -> Self {
        let tiles = TilePyramid::with_levels(width as u32, height as u32, TILE_BUDGET, 1);
        Self {
            width,
            height,
            pixels,
            tiles,
        }
    }

    fn crop(&mut self, rect: PsdRect) -> Option<PyramidLevel> {
        if rect.is_empty() || rect.width() > CROP_EDGE || rect.height() > CROP_EDGE {
            return None;
        }
        let rect = rect.clip_to(self.width as u32, self.height as u32)?;
        let keys = self.tiles.keys_in(TileSource::Composite, 0, rect);
        self.tiles.pin(keys.iter().copied());
        for key in keys {
            if self.tiles.contains(key) {
                continue;
            }
            let tile = self.tiles.tile_rect(key);
            let mut rgba = Vec::with_capacity(tile.width() as usize * tile.height() as usize * 4);
            for y in tile.top as usize..tile.bottom as usize {
                let start = y * self.width + tile.left as usize;
                let end = start + tile.width() as usize;
                match &self.pixels {
                    Pixels::Layer(data) => rgba.extend_from_slice(&data[start * 4..end * 4]),
                    Pixels::Camera(image) => {
                        for rgb in image.rgb[start * 3..end * 3].as_chunks::<3>().0 {
                            rgba.extend([
                                imp::to8(rgb[0]),
                                imp::to8(rgb[1]),
                                imp::to8(rgb[2]),
                                255,
                            ]);
                        }
                    }
                }
            }
            self.tiles.insert(key, rgba.into());
        }
        let (image, missing) = self.tiles.crop(TileSource::Composite, 0, rect);
        self.tiles.pin([]);
        missing.is_empty().then_some(image)
    }
}

fn develop_level(
    source: &RawSource,
    rendered: bool,
    settings: &PicturaRawSettings,
    level: u32,
) -> Option<PreparedLevel> {
    let edge = source
        .camera
        .width
        .max(source.camera.height)
        .div_ceil(1usize << level.min(31));
    let camera = pictura_codec::downscale_camera(&source.camera, edge);
    let look = imp::scaled_look(&source.look, &source.camera, &camera);
    let depth = super::rendered::preview_depth(source, &camera, settings);
    super::rendered::develop(
        rendered,
        camera,
        &look,
        source.as_shot,
        settings,
        depth.as_deref(),
    )
    .ok()
    .map(PreparedLevel::new)
}

impl RawPreviewDetail {
    fn new(source: Option<Source>) -> Self {
        Self {
            source,
            job: None,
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
}

pub fn raw_preview_detail_new(
    view: &PictureView,
    path: &QString,
    raw: bool,
) -> Box<RawPreviewDetail> {
    let source = if raw {
        view.rust()
            .opening
            .raw()
            .as_ref()
            .map(|pending| Source::Camera(Arc::clone(&pending.source), pending.info.rendered))
    } else {
        // Document snapshots share their layer tree and planes with the live document.
        view.rust()
            .session
            .doc
            .as_ref()
            .map(|doc| Source::Layer(Arc::new(doc.clone()), path.to_string()))
    };
    Box::new(RawPreviewDetail::new(source))
}

pub fn raw_preview_dimensions(detail: &RawPreviewDetail, settings: &QString) -> Vec<i32> {
    let (width, height) = match &detail.source {
        Some(Source::Camera(source, _)) => imp::developed_size(&source.look, &source.camera),
        Some(Source::Layer(doc, path)) => {
            let Some(layer) = pictura_render::resolve_path(doc, path) else {
                return Vec::new();
            };
            (
                layer.rect.width().max(0) as usize,
                layer.rect.height().max(0) as usize,
            )
        }
        None => return Vec::new(),
    };
    let settings = pictura_codec::pictura_raw_from_text(&settings.to_string());
    let (width, height) = pictura_render::raw_geometry_size(width, height, &settings.tools);
    vec![width as i32, height as i32]
}

/// A positive width/height is ready. 0,0 is pending and an empty result failed.
pub fn raw_preview_detail_prepare(
    detail: &mut RawPreviewDetail,
    settings: &QString,
    generation: u64,
    level: u32,
) -> Vec<i32> {
    let requested = Request { generation, level };
    if detail.completed == Some(requested) {
        return detail
            .prepared
            .as_ref()
            .map_or_else(Vec::new, |p| vec![p.width as i32, p.height as i32]);
    }
    if detail
        .job
        .as_ref()
        .is_some_and(|(_, job)| job.is_finished())
    {
        let (request, job) = detail.job.take().expect("finished job");
        detail.publish(requested, request, job.join().ok().flatten());
        if detail.completed == Some(requested) {
            return detail
                .prepared
                .as_ref()
                .map_or_else(Vec::new, |p| vec![p.width as i32, p.height as i32]);
        }
    }
    if detail.job.is_none() {
        let Some(source) = detail.source.clone() else {
            return Vec::new();
        };
        detail.completed = None;
        detail.prepared = None;
        let settings = settings.to_string();
        detail.job = Some((
            requested,
            std::thread::spawn(move || {
                let settings = pictura_codec::pictura_raw_from_text(&settings);
                match source {
                    Source::Camera(source, rendered) => {
                        develop_level(&source, rendered, &settings, level)
                    }
                    Source::Layer(doc, path) => {
                        let rect = pictura_render::resolve_path(&doc, &path)?.rect;
                        let edge =
                            (rect.width().max(rect.height()) as u32).div_ceil(1 << level.min(31));
                        let layer = pictura_render::preview_pictura_raw(
                            &doc,
                            &path,
                            &settings,
                            edge as i32,
                        )?;
                        let display = pictura_codec::buffer_to_srgb(&doc, &layer);
                        Some(PreparedLevel::from_pixels(
                            display.width as usize,
                            display.height as usize,
                            // TilePyramid premultiplies level-zero samples during crop.
                            Pixels::Layer(pictura_render::planar::buffer_to_rgba_bytes(&display)),
                        ))
                    }
                }
            }),
        ));
    }
    vec![0, 0]
}

pub fn raw_preview_detail_crop(
    detail: &mut RawPreviewDetail,
    x: i32,
    y: i32,
    width: i32,
    height: i32,
) -> QImage {
    let rect = PsdRect {
        left: x,
        top: y,
        right: x.saturating_add(width),
        bottom: y.saturating_add(height),
    };
    detail
        .prepared
        .as_mut()
        .and_then(|prepared| prepared.crop(rect))
        .as_ref()
        .map_or_else(QImage::default, level_display_image)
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
            PreparedLevel::new(DevelopedRgb {
                width: 1,
                height: 1,
                rgb: vec![0, 0, 0],
            })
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
        let mut level = develop_level(&pending.source, false, &pending.seed, 0).unwrap();
        assert_eq!(level.width, 1104);
        let crop = level
            .crop(PsdRect {
                left: 254,
                top: 2,
                right: 259,
                bottom: 3,
            })
            .unwrap();
        let begin = 3 * (2 * 1104 + 254);
        let Pixels::Camera(developed) = &level.pixels else {
            panic!("expected camera pixels")
        };
        let expected: Vec<_> = developed.rgb[begin..begin + 15]
            .as_chunks::<3>()
            .0
            .iter()
            .flat_map(|rgb| [imp::to8(rgb[0]), imp::to8(rgb[1]), imp::to8(rgb[2]), 255])
            .collect();
        assert_eq!(crop.data(), expected);
    }
}
