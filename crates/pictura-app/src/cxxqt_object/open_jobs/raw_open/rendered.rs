//! JPEG/TIFF development and rendered Save Image jobs.

use super::imp::{document_name, PendingRaw};
use super::save_dng::{same_file, DngJob, DngOutcome};
use super::store::{self, RawStores, StoreKind};
use super::workflow::Workflow;
use super::PictureView;
use crate::cxxqt_object::helpers::{automate_raster, safe_io, QT_DECODE};
use core::pin::Pin;
use cxx_qt::CxxQtType;
use cxx_qt_lib::QString;
use pictura_codec::{
    CameraRgb, DevelopedRgb, DngCrop, ImageBudget, ImageFormat, RasterMetadata, RawLook, RawSource,
    WhiteBalance,
};
use pictura_color::{convert_space_16, Intent, Profile};
use pictura_core::{BitDepth, ColorMode, Document, PicturaRawSettings};
use std::io::{self, Write};
use std::path::Path;
use std::sync::Arc;

pub(super) fn metadata(bytes: &[u8]) -> RasterMetadata {
    let Some(resources) = pictura_codec::raster_image_resources(bytes) else {
        return RasterMetadata::default();
    };
    let mut doc = Document::new(1, 1, ColorMode::Rgb, BitDepth::Eight);
    doc.image_resources = resources.into();
    pictura_codec::raster_metadata(&doc)
}

pub(super) fn is_rendered(bytes: &[u8]) -> bool {
    bytes.starts_with(&[0xff, 0xd8])
        || ((bytes.starts_with(b"II*\0") || bytes.starts_with(b"MM\0*"))
            && pictura_codec::sniff_raw(bytes).is_none())
}

pub fn raw_has_saved_edits(path: &QString, store: i32) -> bool {
    let path = path.to_string();
    let file = Path::new(&path);
    let Ok(bytes) = safe_io::read_regular_capped(file, safe_io::import_file_limit()) else {
        return false;
    };
    if !is_rendered(&bytes) {
        return false;
    }
    let stores = RawStores::for_user(StoreKind::from_index(store), false);
    store::read_record(file, &pictura_codec::raw_settings_key(&bytes), &stores)
        .or_else(|| metadata(&bytes).xmp)
        .as_deref()
        .is_some_and(pictura_codec::raw_xmp_has_settings)
}

// Raw development carries only RGB planes. Refuse an alpha loss for both
// explicit Open As and the automatic saved-settings route.
pub(super) fn opaque_rgb(rgba: &[u16]) -> Result<Vec<u16>, String> {
    let mut rgb = Vec::with_capacity(rgba.len() / 4 * 3);
    for px in rgba.as_chunks::<4>().0 {
        if px[3] != u16::MAX {
            return Err("Pictura Raw cannot preserve transparency. Open the file normally with automatic JPEG/TIFF development disabled.".into());
        }
        rgb.extend_from_slice(&px[..3]);
    }
    Ok(rgb)
}

pub(super) fn decode(bytes: &[u8], budget: &ImageBudget) -> Result<RawSource, String> {
    let probe = pictura_codec::probe_image(bytes, *budget).map_err(|e| e.to_string())?;
    if !matches!(probe.format, ImageFormat::Jpeg | ImageFormat::Tiff)
        || u64::from(probe.width) * u64::from(probe.height) > budget.max_alloc_bytes / 8
    {
        return Err("unsupported image format or dimensions".into());
    }
    let mut w = 0;
    let mut h = 0;
    let packed = {
        let _guard = QT_DECODE.lock().unwrap_or_else(|e| e.into_inner());
        crate::decode_bridge::ffi::decode_image_rgba64(bytes, &mut w, &mut h)
    };
    if (w as u32, h as u32) != (probe.width, probe.height)
        || packed.len() != probe.width as usize * probe.height as usize * 8
    {
        return Err("could not decode the rendered source at its declared size".into());
    }
    let rgba = packed
        .as_chunks::<2>()
        .0
        .iter()
        .copied()
        .map(u16::from_ne_bytes)
        .collect();
    drop(packed);
    let orientation = pictura_codec::raster_orientation(bytes);
    let (rgba, w, h) = automate_raster::orient(rgba, probe.width, probe.height, orientation);
    let (width, height) = (w as usize, h as usize);
    let profile = pictura_codec::probe_raster_profile(bytes);
    let mut rgb = opaque_rgb(&rgba)?;
    drop(rgba);
    if let Some(icc) = profile
        .embedded
        .filter(|_| !profile.is_srgb && profile.channels == Some(3))
    {
        let src = Profile::from_icc(&icc).map_err(|e| e.to_string())?;
        rgb = convert_space_16(
            &src,
            &Profile::srgb(),
            &rgb,
            Intent::RelativeColorimetric,
            true,
        )
        .map_err(|e| e.to_string())?;
    }
    let depth_map = if probe.format == ImageFormat::Jpeg {
        let _guard = QT_DECODE.lock().unwrap_or_else(|e| e.into_inner());
        let map = crate::decode_bridge::ffi::decode_jpeg_depth(
            bytes,
            probe.width,
            probe.height,
            orientation,
        );
        (map.len() == width * height).then(|| Arc::from(map))
    } else {
        None
    };
    Ok(RawSource {
        depth_map,
        camera: CameraRgb { width, height, rgb },
        look: RawLook {
            color: Default::default(),
            crop: DngCrop {
                x: 0.0,
                y: 0.0,
                width: w.into(),
                height: h.into(),
            },
            orientation: 1,
        },
        make: None,
        model: None,
        as_shot: WhiteBalance {
            temperature: 6500.0,
            tint: 0.0,
        },
        skipped_opcodes: Vec::new(),
    })
}

pub(super) fn preview_depth<'a>(
    source: &'a RawSource,
    camera: &CameraRgb,
    settings: &PicturaRawSettings,
) -> Option<std::borrow::Cow<'a, [u8]>> {
    let map = source.depth_map.as_deref()?;
    if !settings.tools.locals.iter().any(|local| local.range == 3.0) {
        return None;
    }
    let (w, h) = (source.camera.width, source.camera.height);
    if (w, h) == (camera.width, camera.height) {
        return Some(map.into());
    }
    let mut scaled = Vec::with_capacity(camera.width * camera.height);
    for y in 0..camera.height {
        let row = ((2 * y + 1) * h / (2 * camera.height)) * w;
        for x in 0..camera.width {
            scaled.push(map[row + (2 * x + 1) * w / (2 * camera.width)]);
        }
    }
    Some(scaled.into())
}

pub(super) fn develop(
    rendered: bool,
    camera: CameraRgb,
    look: &RawLook,
    as_shot: WhiteBalance,
    settings: &PicturaRawSettings,
    depth: Option<&[u8]>,
) -> Result<DevelopedRgb, String> {
    if rendered {
        pictura_render::raw_develop::develop_rendered_pixels(camera, settings, depth)
    } else {
        super::imp::develop_pixels(camera, look, as_shot, settings)
    }
}

pub(super) struct Export {
    path: String,
    key: String,
    source: Arc<RawSource>,
    rendered: bool,
    ppi: Option<f64>,
    workflow: Workflow,
}

impl From<&PendingRaw> for Export {
    fn from(pending: &PendingRaw) -> Self {
        Self {
            path: pending.path.clone(),
            key: pending.key.clone(),
            source: Arc::clone(&pending.source),
            rendered: pending.info.rendered,
            ppi: pending.info.ppi,
            workflow: pending.workflow.clone(),
        }
    }
}

impl Export {
    pub(super) fn save(
        self,
        target: &str,
        settings: &PicturaRawSettings,
        progress: &dyn Fn(i32),
        cancelled: &dyn Fn() -> bool,
    ) -> Result<DngOutcome, String> {
        let destination = Path::new(target);
        let source = Path::new(&self.path);
        let suffix = destination
            .extension()
            .and_then(|v| v.to_str())
            .unwrap_or_default()
            .to_ascii_lowercase();
        if same_file(source, destination) {
            return Err("the destination is the source file".into());
        }
        if cancelled() {
            return Ok(DngOutcome::Cancelled);
        }
        let bytes = safe_io::read_regular_capped(source, safe_io::import_file_limit())
            .map_err(|e| e.to_string())?;
        if pictura_codec::raw_settings_key(&bytes) != self.key {
            return Err("the source changed after it was opened".into());
        }
        drop(bytes);
        progress(100);
        let developed = develop(
            self.rendered,
            self.source.camera.clone(),
            &self.source.look,
            self.source.as_shot,
            settings,
            self.source.depth_map.as_deref(),
        )?;
        if cancelled() {
            return Ok(DngOutcome::Cancelled);
        }
        progress(600);
        let workflow = self.workflow;
        let image = workflow.render(developed)?;
        if cancelled() {
            return Ok(DngOutcome::Cancelled);
        }
        progress(800);
        let result = safe_io::write_atomically_checked(
            target,
            false,
            |out| {
                let ppi = workflow.resolution(self.ppi);
                let rgb8 = || image.rgb.iter().copied().map(super::imp::to8);
                match suffix.as_str() {
                    "psd" => {
                        let doc = workflow
                            .output_document(&document_name(&self.path), &image, self.ppi, false)
                            .map_err(io::Error::other)?;
                        pictura_codec::write_psd_to(out, &doc, false, None)
                            .map_err(io::Error::other)
                    }
                    "tif" | "tiff" => pictura_codec::write_developed_tiff(
                        out,
                        &image,
                        workflow.depth(),
                        &workflow.icc(),
                        ppi,
                    )
                    .map_err(io::Error::other),
                    "jpg" | "jpeg" | "jpe" => {
                        let rgb = rgb8().collect::<Vec<_>>();
                        let mut jpeg = Vec::new();
                        pictura_codec::write_jpeg_rgb(
                            &mut jpeg,
                            &rgb,
                            image.width as u32,
                            image.height as u32,
                            95,
                        )?;
                        if let Some(resolution) = ppi.filter(|_| jpeg.get(6..11) == Some(b"JFIF\0"))
                        {
                            let density = (resolution.round() as u16).to_be_bytes();
                            jpeg[13] = 1;
                            jpeg[14..16].copy_from_slice(&density);
                            jpeg[16..18].copy_from_slice(&density);
                        }
                        let data = pictura_codec::embed_raster_metadata(
                            &jpeg,
                            "jpg",
                            &RasterMetadata {
                                icc: Some(workflow.icc()),
                                ..Default::default()
                            },
                        )
                        .map_err(io::Error::other)?;
                        out.write_all(&data)
                    }
                    "png" => {
                        let mut rgba = Vec::with_capacity(image.width * image.height * 4);
                        for px in image.rgb.as_chunks::<3>().0 {
                            rgba.extend(px.map(super::imp::to8));
                            rgba.push(255);
                        }
                        let data = pictura_codec::encode_png_rgba(
                            &rgba,
                            image.width as u32,
                            image.height as u32,
                        )
                        .ok_or_else(|| io::Error::other("could not encode PNG"))?;
                        out.write_all(&data)
                    }
                    _ => Err(io::Error::other("unsupported export format")),
                }
            },
            || {
                progress(975);
                if cancelled() {
                    return Err(io::ErrorKind::Interrupted.into());
                }
                if same_file(source, destination) {
                    return Err(io::Error::other("the destination is the source file"));
                }
                Ok(())
            },
        );
        match result {
            Err(e) if e.kind() == io::ErrorKind::Interrupted && cancelled() => {
                Ok(DngOutcome::Cancelled)
            }
            Err(e) => Err(e.to_string()),
            Ok(()) => {
                progress(1000);
                Ok(DngOutcome::Written)
            }
        }
    }
}

pub fn raw_save_rendered_start(
    mut view: Pin<&mut PictureView>,
    target: &QString,
    settings: &QString,
) -> bool {
    let mut rust = view.as_mut().rust_mut();
    let Some(pending) = rust.opening.raw_mut() else {
        return false;
    };
    if pending.dng_job.is_some() {
        return false;
    }
    let target = target.to_string();
    let settings = pictura_codec::pictura_raw_from_text(&settings.to_string());
    let export = Export::from(&*pending);
    pending.dng_job = Some(DngJob::spawn(move |progress, cancelled| {
        export.save(&target, &settings, progress, cancelled)
    }));
    true
}
