use super::super::compatibility::NativeCompatibility;
use super::super::imp::{delay, history_for, open_budget, start, OpenedDocument, OpenedPath};
use super::store::{self, RawStores, Saved, StoreKind};
use super::PictureView;
use crate::cxxqt_object::helpers::safe_io;
use crate::cxxqt_object::image_view::rgba_image;
use crate::layer_target::LayerTarget;
use core::pin::Pin;
use cxx_qt::{CxxQtType, Threading};
use cxx_qt_lib::{QImage, QString, QStringList};
use pictura_codec::{
    parse_exif, CameraRgb, DevelopedRgb, ImageBudget, PsdError, RawLook, RawSource, WhiteBalance,
};
use pictura_core::{
    BitDepth, Document, PicturaRawSettings, PsdRect, Samples, SourceChannels, SourcePlanes,
};
pub(super) use pictura_render::raw_develop::{develop_pixels, developed_size, to8};
use pictura_render::DocumentComposite;
use std::io::{Read, Seek, SeekFrom};
use std::path::Path;
use std::sync::Arc;

/// The prefix read to recognise a raw container.
const SNIFF_BYTES: u64 = 256 * 1024;
/// The IFD0 bytes read before and after its offset when the prefix misses it.
const IFD0_BEFORE: u64 = 64 * 1024;
const IFD0_AFTER: u64 = 64 * 1024;
/// The long side of the preview copy kept beside the full source.
const PREVIEW_EDGE: usize = 1024;

/// The camera metadata the dialog shows beside the histogram and in its status
/// bar, captured while the raw bytes are already in hand.
pub(in crate::cxxqt_object) struct RawPhotoInfo {
    pub name: String,
    path: String,
    camera: String,
    serial: String,
    lens: String,
    saved: bool,
    pub(super) rendered: bool,
    depth_map: bool,
    pub width: usize,
    pub height: usize,
    pub ppi: Option<f64>,
    pub file_size: u64,
    /// `(row key, formatted value)` for the exposure tags the file carries.
    pub exposure: Vec<(&'static str, String)>,
    /// Non-optional DNG opcodes the decode could not apply (#1814).
    pub skipped_opcodes: Vec<String>,
}

impl RawPhotoInfo {
    /// The dialog's `(key, value)` photo-information rows, `ppi` formatted.
    pub(in crate::cxxqt_object) fn rows(&self, ppi: String) -> Vec<(String, String)> {
        let mut rows: Vec<(String, String)> = vec![
            ("name".into(), self.name.clone()),
            ("path".into(), self.path.clone()),
            ("camera".into(), self.camera.clone()),
            ("serial".into(), self.serial.clone()),
            ("lens".into(), self.lens.clone()),
            ("saved".into(), u8::from(self.saved).to_string()),
            ("depth_map".into(), u8::from(self.depth_map).to_string()),
            ("rendered".into(), u8::from(self.rendered).to_string()),
            ("width".into(), self.width.to_string()),
            ("height".into(), self.height.to_string()),
            ("depth".into(), "16".into()),
            ("ppi".into(), ppi),
            ("profile".into(), "sRGB".into()),
        ];
        if self.file_size > 0 {
            rows.push(("file_size".into(), self.file_size.to_string()));
        }
        for (key, value) in &self.exposure {
            rows.push(((*key).to_string(), value.clone()));
        }
        if !self.skipped_opcodes.is_empty() {
            rows.push(("skipped_opcodes".into(), self.skipped_opcodes.join(", ")));
        }
        rows
    }
}

/// A decoded raw file waiting for the dialog's settings.
pub(in crate::cxxqt_object) struct PendingRaw {
    pub(super) path: String,
    pub(super) workflow: super::workflow::Workflow,
    pub(super) source: Arc<RawSource>,
    pub(super) preview: Arc<CameraRgb>,
    pub(super) preview_look: RawLook,
    pub(super) seed: PicturaRawSettings,
    /// The file's settings-database key (its content hash).
    pub(super) key: String,
    pub(super) is_dng: bool,
    /// The settings record the seed came from, the base of a later save.
    pub(super) record: Option<Vec<u8>>,
    /// The photo information the dialog's status bar and histogram show.
    pub(in crate::cxxqt_object) info: RawPhotoInfo,
    /// A Save Image running while the dialog is open (#402).
    pub(super) dng_job: Option<super::save_dng::DngJob>,
    pub(super) processor_reservations: Option<(
        pictura_core::memory::Reservation<'static>,
        pictura_core::memory::Reservation<'static>,
    )>,
}

fn raw_photo_info(path: &str, bytes: &[u8], width: usize, height: usize) -> RawPhotoInfo {
    let jpeg = bytes
        .starts_with(&[0xff, 0xd8])
        .then(|| super::rendered::metadata(bytes));
    let exif = parse_exif(
        jpeg.as_ref()
            .and_then(|m| m.exif.as_deref())
            .unwrap_or_else(|| pictura_codec::raw_exif(bytes)),
    );
    let tag = |id| exif.get(id).map(|v| v.display()).unwrap_or_default();
    RawPhotoInfo {
        path: path.into(),
        camera: tag(0x0110),
        serial: tag(0xa431),
        lens: tag(0xa434),
        saved: false,
        rendered: false,
        depth_map: false,
        name: Path::new(path)
            .file_name()
            .map(|name| name.to_string_lossy().into_owned())
            .unwrap_or_default(),
        width,
        height,
        ppi: pictura_codec::resolution_ppi(&exif),
        file_size: bytes.len() as u64,
        exposure: pictura_codec::camera_exposure_rows(&exif),
        skipped_opcodes: Vec::new(),
    }
}

pub fn raw_sniff_path(path: &QString) -> bool {
    let Ok(mut file) = std::fs::File::open(path.to_string()) else {
        return false;
    };
    let mut prefix = Vec::new();
    if file
        .by_ref()
        .take(SNIFF_BYTES)
        .read_to_end(&mut prefix)
        .is_err()
    {
        return false;
    }
    if pictura_codec::sniff_raw_prefix(&prefix) {
        return true;
    }
    // The prefix sniff can fail when IFD0, its table, or its Make value runs
    // past the prefix, so retry at IFD0 whenever the header parses.
    let Some(ifd0_at) = pictura_codec::raw_ifd0_offset(&prefix) else {
        return false;
    };
    let start = ifd0_at.saturating_sub(IFD0_BEFORE);
    let len = ifd0_at.saturating_add(IFD0_AFTER) - start;
    let mut window = Vec::new();
    file.seek(SeekFrom::Start(start)).is_ok()
        && file.by_ref().take(len).read_to_end(&mut window).is_ok()
        && pictura_codec::sniff_raw_ifd0(&prefix, ifd0_at, start, &window)
}

pub(super) fn reason(error: PsdError) -> String {
    match error {
        PsdError::Unsupported(text) | PsdError::Invalid(text) => text,
        other => other.to_string(),
    }
}

/// Read and decode `path`, keeping a preview copy and the seed settings from
/// its record in `stores`, else its embedded XMP.
pub(super) fn decode_pending(
    path: &str,
    budget: &ImageBudget,
    stores: &RawStores,
    progress: &dyn Fn(u8, &str),
) -> Result<PendingRaw, String> {
    let bytes = safe_io::read_regular_capped(Path::new(path), safe_io::import_file_limit())
        .map_err(|error| format!("the file could not be read: {error}"))?;
    decode_pending_from_bytes(path, &bytes, budget, stores, progress)
}

pub(super) fn decode_pending_from_bytes(
    path: &str,
    bytes: &[u8],
    budget: &ImageBudget,
    stores: &RawStores,
    progress: &dyn Fn(u8, &str),
) -> Result<PendingRaw, String> {
    let file = Path::new(path);
    decode_with_record(path, bytes, budget, progress, |key, is_dng| {
        if is_dng && stores.ignore_dng_sidecar {
            pictura_codec::raw_xmp(bytes)
                .filter(|packet| pictura_codec::raw_xmp_has_settings(packet))
                .or_else(|| store::read_database(file, key, stores))
        } else {
            store::read_record(file, key, stores).or_else(|| pictura_codec::raw_xmp(bytes))
        }
    })
}

/// Decode `bytes`, seeding from the settings record `record` finds for the
/// file's settings key and whether it is a DNG.
pub(super) fn decode_with_record(
    path: &str,
    bytes: &[u8],
    budget: &ImageBudget,
    progress: &dyn Fn(u8, &str),
    record: impl FnOnce(&str, bool) -> Option<Vec<u8>>,
) -> Result<PendingRaw, String> {
    progress(25, "Decoding raw data");
    let rendered = super::rendered::is_rendered(bytes);
    let source = if rendered {
        super::rendered::decode(bytes, budget)?
    } else {
        pictura_codec::decode_raw_source(bytes, budget).map_err(reason)?
    };
    progress(85, "Preparing preview");
    let preview = pictura_codec::downscale_camera(&source.camera, PREVIEW_EDGE);
    let preview_look = scaled_look(&source.look, &source.camera, &preview);
    let key = pictura_codec::raw_settings_key(bytes);
    let is_dng = pictura_codec::sniff_raw(bytes) == Some(pictura_codec::RawFormat::Dng);
    let record = record(&key, is_dng).or_else(|| {
        if rendered {
            super::rendered::metadata(bytes).xmp
        } else {
            None
        }
    });
    let seed = seed_settings(record.as_deref(), source.as_shot);
    let (width, height) = developed_size(&source.look, &source.camera);
    let mut info = RawPhotoInfo {
        saved: record
            .as_deref()
            .is_some_and(pictura_codec::raw_xmp_has_settings),
        rendered,
        depth_map: source.depth_map.is_some(),
        skipped_opcodes: source.skipped_opcodes.clone(),
        ..raw_photo_info(path, bytes, width, height)
    };
    if let Some(model) = source.model.as_ref() {
        info.camera = model.clone();
    }
    Ok(PendingRaw {
        workflow: Default::default(),
        path: path.to_string(),
        source: Arc::new(source),
        preview: Arc::new(preview),
        preview_look,
        seed,
        key,
        is_dng,
        record,
        info,
        dng_job: None,
        processor_reservations: None,
    })
}

pub(super) fn scaled_look(look: &RawLook, full: &CameraRgb, copy: &CameraRgb) -> RawLook {
    look.scaled(
        copy.width as f64 / full.width.max(1) as f64,
        copy.height as f64 / full.height.max(1) as f64,
    )
}

/// Every control `record` sets, over Temperature and Tint at the rounded
/// as-shot white balance; a record labelled As Shot keeps the as-shot values.
pub(super) fn seed_settings(record: Option<&[u8]>, as_shot: WhiteBalance) -> PicturaRawSettings {
    let seed = record
        .map(pictura_codec::pictura_raw_from_xmp)
        .unwrap_or_default();
    with_as_shot(seed, as_shot)
}

/// `seed` with the rounded as-shot white balance where it names none.
pub(super) fn with_as_shot(
    mut seed: PicturaRawSettings,
    as_shot: WhiteBalance,
) -> PicturaRawSettings {
    let keep_as_shot = seed.mode.white_balance == Some(*b"AsSh");
    let basic = &mut seed.basic;
    if keep_as_shot || basic.temperature.is_none() {
        basic.temperature = Some(as_shot.temperature.round());
    }
    if keep_as_shot || basic.tint.is_none() {
        basic.tint = Some(as_shot.tint.round());
    }
    seed
}

/// Save `settings` as `pending`'s record in `stores`, labelled with the white
/// balance its values call for.
pub(super) fn save_settings(
    pending: &PendingRaw,
    settings: &PicturaRawSettings,
    stores: &RawStores,
) -> Result<Saved, String> {
    let labelled = store::with_white_balance_label(settings, pending.source.as_shot);
    store::save_record(
        Path::new(&pending.path),
        &pending.key,
        pending.record.as_deref(),
        &labelled,
        stores,
    )
}

/// The preview copy developed with `settings`, as RGBA8, its long side at
/// most `max_dim`.
pub(super) fn preview_rgba(
    pending: &PendingRaw,
    settings: &PicturaRawSettings,
    max_dim: usize,
) -> Option<(Vec<u8>, usize, usize)> {
    let copy = pictura_codec::downscale_camera(&pending.preview, max_dim.max(1));
    let look = scaled_look(&pending.preview_look, &pending.preview, &copy);
    let depth = super::rendered::preview_depth(&pending.source, &copy, settings);
    let developed = super::rendered::develop(
        pending.info.rendered,
        copy,
        &look,
        pending.source.as_shot,
        settings,
        depth.as_deref(),
    )
    .ok()?;
    let mut rgba = Vec::with_capacity(developed.width * developed.height * 4);
    for px in developed.rgb.as_chunks::<3>().0.iter() {
        rgba.extend([to8(px[0]), to8(px[1]), to8(px[2]), 255]);
    }
    Some((rgba, developed.width, developed.height))
}

/// Retain 16-bit output alongside the display channels for native editing.
pub(super) fn raw_document(
    name: &str,
    developed: &DevelopedRgb,
    sixteen: bool,
    gpu: bool,
) -> Option<Document> {
    let (width, height) = (developed.width as u32, developed.height as u32);
    let plane = developed.width * developed.height;
    if plane == 0 || developed.rgb.len() != plane * 3 {
        return None;
    }
    let mut rgba = vec![255u8; plane * 4];
    let mut planar = if sixteen {
        vec![0u16; plane * 3]
    } else {
        Vec::new()
    };
    for (i, px) in developed.rgb.as_chunks::<3>().0.iter().enumerate() {
        for c in 0..3 {
            rgba[i * 4 + c] = to8(px[c]);
            if sixteen {
                planar[c * plane + i] = px[c];
            }
        }
    }
    let mut doc = Document::from_rgba(name, width, height, &rgba);
    if !sixteen {
        doc.layers.last_mut()?.name = "Background".into();
        return Some(doc);
    }
    let samples = Samples::U16(planar.into());
    doc.source
        .set_native(
            Some(BitDepth::Sixteen),
            Some(SourcePlanes {
                depth: BitDepth::Sixteen,
                width,
                height,
                samples: samples.clone(),
            }),
        )
        .ok()?;
    let mut planes: Vec<(i16, Samples)> = Vec::with_capacity(4);
    for c in 0..3 {
        planes.push((c as i16, samples.slice(c * plane..(c + 1) * plane)?));
    }
    planes.push((-1, Samples::U16(vec![u16::MAX; plane].into())));
    let rect = PsdRect {
        top: 0,
        left: 0,
        bottom: height as i32,
        right: width as i32,
    };
    let layer = doc.layers.last_mut()?;
    layer.name = "Background".to_string();
    layer.source_channels = Some(SourceChannels::new(BitDepth::Sixteen, rect, planes));
    let _ = DocumentComposite::new(&mut doc).refresh(pictura_render::CompositeScope::Full, gpu);
    Some(doc)
}

pub(super) fn document_name(path: &str) -> String {
    Path::new(path)
        .file_stem()
        .map(|stem| stem.to_string_lossy().into_owned())
        .unwrap_or_default()
}

pub(super) fn develop_document(
    pending: PendingRaw,
    settings: &PicturaRawSettings,
    gpu: bool,
    progress: &dyn Fn(u8, &str),
) -> Result<OpenedDocument, String> {
    progress(10, "Developing");
    let name = document_name(&pending.path);
    let PendingRaw { source, .. } = pending;
    let source = Arc::unwrap_or_clone(source);
    let developed = super::rendered::develop(
        pending.info.rendered,
        source.camera,
        &source.look,
        source.as_shot,
        settings,
        source.depth_map.as_deref(),
    )?;
    progress(75, "Preparing layers");
    let mut doc = pending
        .workflow
        .document(&name, developed, pending.info.ppi, gpu)?;
    let target = LayerTarget::for_opened(&doc, Some("0".to_string()));
    let history = history_for(&mut doc, &target, "Open");
    Ok(OpenedDocument {
        preview: None,
        doc,
        history,
        target,
        path: OpenedPath::Set(None),
        source_format: "psd".to_string(),
        pdf_password: None,
        compatibility: NativeCompatibility::default(),
        exr_source: None,
    })
}

pub fn open_raw_start(
    mut view: Pin<&mut PictureView>,
    path: &QString,
    store: i32,
    ignore_dng_sidecar: bool,
) {
    let path = path.to_string();
    let stores = RawStores::for_user(StoreKind::from_index(store), ignore_dng_sidecar);
    view.as_mut().rust_mut().opening.set_raw(None);
    let (budget, _) = open_budget();
    let request = view.as_mut().rust_mut().begin_open_request();
    let delay_ms = view.rust().injection.open_delay();
    let qt_thread = view.as_ref().get_ref().qt_thread();
    let progress_thread = qt_thread.clone();
    let progress = move |percent: u8, phase: &str| {
        let phase = phase.to_string();
        progress_thread
            .queue(move |view| {
                if !view.rust().opening.cancelled() {
                    view.open_progress(i32::from(percent), QString::from(phase.as_str()));
                }
            })
            .ok();
    };
    std::thread::spawn(move || {
        progress(5, "Reading file");
        let decoded = decode_pending(&path, &budget, &stores, &progress);
        delay(delay_ms);
        qt_thread
            .queue(move |mut view| {
                let status = {
                    let mut rust = view.as_mut().rust_mut();
                    if rust.opening.cancelled() || request != rust.opening.request() {
                        return;
                    }
                    match decoded {
                        Ok(pending) => {
                            rust.opening.set_raw(Some(Box::new(pending)));
                            "raw".to_string()
                        }
                        Err(reason) => format!("error:{reason}"),
                    }
                };
                view.open_finished(
                    QString::from(status.as_str()),
                    QStringList::default(),
                    0,
                    false,
                );
            })
            .ok();
    });
}

pub fn open_raw_develop_start(mut view: Pin<&mut PictureView>, settings: &QString) {
    let settings = pictura_codec::pictura_raw_from_text(&settings.to_string());
    let pending = view.as_mut().rust_mut().opening.take_raw();
    let gpu = view.rust().gpu_compute;
    start(&mut view, move |progress| {
        let Some(pending) = pending else {
            return (
                None,
                "error:the raw file is no longer loaded".to_string(),
                Vec::new(),
            );
        };
        match develop_document(*pending, &settings, gpu, progress) {
            Ok(opened) => (Some(opened), "ok".to_string(), Vec::new()),
            Err(reason) => (None, format!("error:{reason}"), Vec::new()),
        }
    });
}

pub fn raw_save_settings(view: &PictureView, settings: &QString, store: i32) -> QString {
    let settings = pictura_codec::pictura_raw_from_text(&settings.to_string());
    let Some(pending) = view.rust().opening.raw().as_ref() else {
        return QString::from("error:the raw file is no longer loaded");
    };
    if pending.is_dng {
        return QString::from("error:DNG settings require an embedded update");
    }
    let stores = RawStores::for_user(StoreKind::from_index(store), false);
    let status = match save_settings(pending, &settings, &stores) {
        Ok(Saved::Sidecar) => "sidecar".to_string(),
        Ok(Saved::Database) => "database".to_string(),
        Ok(Saved::Fallback(reason)) => format!("fallback:{reason}"),
        Err(reason) => format!("error:{reason}"),
    };
    QString::from(status.as_str())
}

pub fn raw_seed_settings(view: &PictureView) -> QString {
    match view.rust().opening.raw().as_ref() {
        Some(pending) => QString::from(pictura_codec::pictura_raw_to_text(&pending.seed)),
        None => QString::default(),
    }
}

pub fn raw_as_shot_temperature(view: &PictureView) -> i32 {
    view.rust().opening.raw().as_ref().map_or(0, |pending| {
        pending.source.as_shot.temperature.round() as i32
    })
}

pub fn raw_as_shot_tint(view: &PictureView) -> i32 {
    view.rust()
        .opening
        .raw()
        .as_ref()
        .map_or(0, |pending| pending.source.as_shot.tint.round() as i32)
}

pub fn raw_preview(view: &PictureView, settings: &QString, max_dim: i32) -> QImage {
    let settings = pictura_codec::pictura_raw_from_text(&settings.to_string());
    let rust = view.rust();
    let Some(pending) = rust.opening.raw().as_ref() else {
        return QImage::default();
    };
    match preview_rgba(pending, &settings, max_dim.max(1) as usize) {
        Some((rgba, width, height)) => rgba_image(rgba, width as i32, height as i32),
        None => QImage::default(),
    }
}

#[cfg(test)]
mod photo_info_tests {
    use super::*;

    /// A little-endian TIFF with IFD0 (XResolution 240/1, inches) and an Exif
    /// IFD (f/8, 1/30 s, ISO 100, 50 mm).
    fn tiff_with_exposure() -> Vec<u8> {
        let mut data = Vec::new();
        let u16v = |data: &mut Vec<u8>, v: u16| data.extend_from_slice(&v.to_le_bytes());
        let u32v = |data: &mut Vec<u8>, v: u32| data.extend_from_slice(&v.to_le_bytes());
        data.extend_from_slice(b"II");
        u16v(&mut data, 42);
        u32v(&mut data, 8);
        u16v(&mut data, 3);
        u16v(&mut data, 0x011A);
        u16v(&mut data, 5);
        u32v(&mut data, 1);
        u32v(&mut data, 104);
        u16v(&mut data, 0x0128);
        u16v(&mut data, 3);
        u32v(&mut data, 1);
        u32v(&mut data, 2);
        u16v(&mut data, 0x8769);
        u16v(&mut data, 4);
        u32v(&mut data, 1);
        u32v(&mut data, 50);
        u32v(&mut data, 0);
        u16v(&mut data, 4);
        u16v(&mut data, 0x829D);
        u16v(&mut data, 5);
        u32v(&mut data, 1);
        u32v(&mut data, 112);
        u16v(&mut data, 0x829A);
        u16v(&mut data, 5);
        u32v(&mut data, 1);
        u32v(&mut data, 120);
        u16v(&mut data, 0x8827);
        u16v(&mut data, 3);
        u32v(&mut data, 1);
        u32v(&mut data, 100);
        u16v(&mut data, 0x920A);
        u16v(&mut data, 5);
        u32v(&mut data, 1);
        u32v(&mut data, 128);
        u32v(&mut data, 0);
        u32v(&mut data, 240);
        u32v(&mut data, 1);
        u32v(&mut data, 8);
        u32v(&mut data, 1);
        u32v(&mut data, 1);
        u32v(&mut data, 30);
        u32v(&mut data, 50);
        u32v(&mut data, 1);
        data
    }

    #[test]
    fn raw_photo_info_reads_camera_exposure() {
        let info = raw_photo_info("shot.dng", &tiff_with_exposure(), 16, 12);
        assert_eq!(info.name, "shot.dng");
        assert_eq!((info.width, info.height), (16, 12));
        let row = |key: &str| {
            info.exposure
                .iter()
                .find(|(name, _)| *name == key)
                .map(|(_, value)| value.as_str())
        };
        assert_eq!(row("f_number"), Some("f/8"));
        assert_eq!(row("exposure"), Some("1/30 s"));
        assert_eq!(row("iso"), Some("ISO 100"));
        assert_eq!(row("focal_length"), Some("50 mm"));
        assert_eq!(info.ppi, Some(240.0));
    }

    // rb_opcode_row
    #[test]
    fn photo_info_lists_skipped_opcodes() {
        let mut info = raw_photo_info("shot.dng", &tiff_with_exposure(), 16, 12);
        let row = |info: &RawPhotoInfo| {
            info.rows("240 ppi".into())
                .into_iter()
                .find(|(key, _)| key == "skipped_opcodes")
                .map(|(_, value)| value)
        };
        assert_eq!(row(&info), None);
        info.skipped_opcodes = vec!["WarpRectilinear2".into(), "opcode 40".into()];
        assert_eq!(row(&info).as_deref(), Some("WarpRectilinear2, opcode 40"));
    }

    /// A RAF header naming a camera JPEG whose Exif is `tiff`.
    fn raf_with_exif(tiff: &[u8]) -> Vec<u8> {
        let mut jpeg = vec![0xFF, 0xD8, 0xFF, 0xE1];
        jpeg.extend(((tiff.len() + 8) as u16).to_be_bytes());
        jpeg.extend(b"Exif\0\0");
        jpeg.extend(tiff);
        jpeg.extend([0xFF, 0xD9]);
        let mut raf = b"FUJIFILMCCD-RAW 0201FF000000".to_vec();
        raf.resize(0x94, 0);
        raf[0x54..0x58].copy_from_slice(&0x94u32.to_be_bytes());
        raf[0x58..0x5C].copy_from_slice(&(jpeg.len() as u32).to_be_bytes());
        raf.extend(jpeg);
        raf
    }

    #[test]
    fn raw_photo_info_reads_a_raf_cameras_jpeg_exif() {
        let info = raw_photo_info("shot.raf", &raf_with_exif(&tiff_with_exposure()), 16, 12);
        let row = |key: &str| {
            info.exposure
                .iter()
                .find(|(name, _)| *name == key)
                .map(|(_, value)| value.as_str())
        };
        assert_eq!(row("f_number"), Some("f/8"));
        assert_eq!(row("iso"), Some("ISO 100"));
        assert_eq!(info.ppi, Some(240.0));
    }

    #[test]
    fn photo_info_size_is_the_developed_size() {
        let camera = CameraRgb {
            width: 40,
            height: 30,
            rgb: vec![0; 40 * 30 * 3],
        };
        let mut look = RawLook {
            color: pictura_codec::DngColor::default(),
            crop: pictura_codec::DngCrop {
                x: 4.0,
                y: 2.0,
                width: 32.0,
                height: 24.0,
            },
            orientation: 1,
        };
        assert_eq!(developed_size(&look, &camera), (32, 24));
        look.orientation = 6;
        assert_eq!(developed_size(&look, &camera), (24, 32));
    }

    #[test]
    fn raw_photo_info_omits_missing_tags() {
        let info = raw_photo_info("shot.dng", b"not a tiff", 4, 3);
        assert!(info.exposure.is_empty());
        assert!(info.ppi.is_none());
    }
}
