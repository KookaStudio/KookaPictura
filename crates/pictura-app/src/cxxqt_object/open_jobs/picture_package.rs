use std::path::{Path, PathBuf};
use std::pin::Pin;
use std::sync::atomic::{AtomicBool, AtomicU32, Ordering};
use std::sync::Arc;
use std::thread::{self, JoinHandle};

use cxx_qt::CxxQtType;
use cxx_qt_lib::{QString, QStringList};
use pictura_codec::{ConversionOptions, Profile, Resolution};
use pictura_core::memory::{governor, Reservation};
use pictura_core::{BitDepth, ColorMode, Document, TypeSpec};
use pictura_render::{CompositeScope, DocumentComposite, SheetGrid};

use super::ffi::{PackageConfig, PackageLayoutInfo};
use super::picture_package_layout::{Layout, PixelSlot, A4, LETTER};
use super::PictureView;
use crate::cxxqt_object::contact_sheet_bridge::install_generated_page;
use crate::cxxqt_object::helpers::automate_raster::{
    decode_srgb, photo_extension, photo_folder, DecodedRaster,
};
use crate::cxxqt_object::layer_codec::list_of_strings;

const MAX_PAGES: usize = 48;
const MAX_PLACEMENTS: usize = 256;

fn layout_info(layout: Result<Layout, String>) -> PackageLayoutInfo {
    match layout {
        Ok(layout) => {
            let (width, height, slots) = layout.physical();
            PackageLayoutInfo {
                name: layout.name.clone(),
                text: layout.to_text().expect("validated native layout"),
                width,
                height,
                regions: slots.iter().flatten().copied().collect(),
                error: String::new(),
            }
        }
        Err(error) => PackageLayoutInfo {
            name: String::new(),
            text: String::new(),
            width: 0,
            height: 0,
            regions: Vec::new(),
            error,
        },
    }
}

pub fn package_builtin_layout(index: u8) -> PackageLayoutInfo {
    let source = if index == 1 { A4 } else { LETTER };
    layout_info(Layout::parse(source.as_bytes()).map_err(str::to_owned))
}

pub fn package_check_layout(text: &QString) -> PackageLayoutInfo {
    layout_info(Layout::parse(text.to_string().as_bytes()).map_err(str::to_owned))
}

pub fn package_load_layout(path: &QString) -> PackageLayoutInfo {
    layout_info(Layout::read(Path::new(&path.to_string())))
}

struct Settings {
    width: u32,
    height: u32,
    ppi: u32,
    slots: Vec<PixelSlot>,
    mode: ColorMode,
    rotate: bool,
    flatten: bool,
    label_mode: u8,
    label_text: String,
    font: String,
    font_size: f64,
    label_height: u32,
    cmyk: Vec<u8>,
    gray: Vec<u8>,
    conversion: ConversionOptions,
}

impl Settings {
    fn new(
        config: &PackageConfig,
        cmyk: Vec<u8>,
        gray: Vec<u8>,
        conversion: ConversionOptions,
    ) -> Result<Self, String> {
        let layout = Layout::parse(config.layout.as_bytes())?;
        let (width, height, slots) = layout.pixels(config.ppi)?;
        let mode = match config.mode {
            0 => ColorMode::Rgb,
            1 => ColorMode::Grayscale,
            2 => ColorMode::Cmyk,
            3 => ColorMode::Lab,
            _ => return Err("Unsupported package color mode.".into()),
        };
        if config.label_mode > 2
            || config.label_text.chars().count() > 256
            || !(6..=72).contains(&config.font_size)
        {
            return Err("Invalid picture label settings.".into());
        }
        let font_size = f64::from(config.font_size) * f64::from(config.ppi) / 72.0;
        let label_height = if config.label_mode != 0 {
            (1.5 * font_size).ceil() as u32
        } else {
            0
        };
        if slots.iter().any(|slot| slot.height <= label_height) {
            return Err("A photo region is too small for the selected label size.".into());
        }
        Ok(Self {
            width,
            height,
            ppi: config.ppi,
            slots,
            mode,
            rotate: config.rotate,
            flatten: config.flatten,
            label_mode: config.label_mode,
            label_text: config.label_text.clone(),
            font: config.font.clone(),
            font_size,
            label_height,
            cmyk,
            gray,
            conversion,
        })
    }

    fn reservation(&self, pages: usize) -> Result<Reservation<'static>, String> {
        let bytes = page_budget(
            self.width,
            self.height,
            self.slots.len(),
            pages,
            self.label_mode != 0,
        )?;
        governor()
            .reserve(bytes, "Picture Package pages")
            .map_err(|error| error.to_string())
    }
}

fn page_budget(
    width: u32,
    height: u32,
    slots: usize,
    pages: usize,
    labels: bool,
) -> Result<u64, &'static str> {
    let placements = slots
        .checked_mul(pages)
        .ok_or("Picture Package count overflow.")?;
    if pages == 0 || pages > MAX_PAGES {
        return Err("Picture Package accepts 1 to 48 pages.");
    }
    if placements == 0 || placements > MAX_PLACEMENTS {
        return Err("Picture Package accepts at most 256 placed photos.");
    }
    let pixels = u64::from(width)
        .checked_mul(u64::from(height))
        .filter(|&pixels| pixels > 0 && pixels <= 64_000_000)
        .ok_or("A package page exceeds 64 million pixels.")?;
    let layers = placements
        .checked_mul(if labels { 2 } else { 1 })
        .and_then(|count| count.checked_add(pages))
        .ok_or("Picture Package layer count overflow.")?;
    let scratch = pixels
        .checked_mul(96)
        .ok_or("Picture Package workspace overflow.")?;
    let retained = pixels
        .checked_mul(40)
        .and_then(|bytes| bytes.checked_mul(pages as u64))
        .ok_or("Picture Package workspace overflow.")?;
    retained
        .checked_add(scratch)
        .and_then(|bytes| bytes.checked_add((layers as u64) * 2 * 1024 * 1024))
        .ok_or("Picture Package workspace overflow.")
}

type PackageResult = Result<Prepared, String>;

struct Prepared {
    documents: Vec<Option<Document>>,
    _reservation: Reservation<'static>,
}

pub struct PackageJob {
    cancelled: Arc<AtomicBool>,
    progress: Arc<AtomicU32>,
    result: Option<JoinHandle<PackageResult>>,
    prepared: Option<Prepared>,
    issue: Option<String>,
}

pub fn package_start(
    view: &PictureView,
    config: &PackageConfig,
    assigned: &QStringList,
) -> Box<PackageJob> {
    let cancelled = Arc::new(AtomicBool::new(false));
    let progress = Arc::new(AtomicU32::new(0));
    let from_view = view.rust();
    let settings = Settings::new(
        config,
        from_view.colors.working_cmyk().clone(),
        from_view.colors.working_gray().clone(),
        from_view.colors.conversion_options(),
    );
    let mut job = PackageJob {
        cancelled,
        progress,
        result: None,
        prepared: None,
        issue: None,
    };
    let settings = match settings {
        Ok(settings) => settings,
        Err(error) => {
            job.issue = Some(error);
            return Box::new(job);
        }
    };
    let folder = config.folder.clone();
    let source = config.source.clone();
    let assigned = list_of_strings(assigned);
    let cancelled = Arc::clone(&job.cancelled);
    let progress = Arc::clone(&job.progress);
    job.result = Some(thread::spawn(move || {
        let input = if folder.is_empty() {
            if source.is_empty() || assigned.len() != settings.slots.len() {
                return Err("Choose a base photo for the Picture Package.".into());
            }
            Input::File {
                base: PathBuf::from(source),
                assignments: assigned
                    .into_iter()
                    .map(|name| (!name.is_empty()).then(|| PathBuf::from(name)))
                    .collect(),
            }
        } else {
            Input::Folder(photo_folder(Path::new(&folder), MAX_PAGES, &cancelled)?)
        };
        build_package(&settings, input, &cancelled, &progress)
    }));
    Box::new(job)
}

pub fn package_running(job: &PackageJob) -> bool {
    job.result
        .as_ref()
        .is_some_and(|result| !result.is_finished())
}

pub fn package_cancel(job: &PackageJob) {
    job.cancelled.store(true, Ordering::Release);
}

pub fn package_cancelled(job: &PackageJob) -> bool {
    job.cancelled.load(Ordering::Acquire)
}

pub fn package_progress(job: &PackageJob) -> u32 {
    job.progress.load(Ordering::Acquire)
}

pub fn package_finish(job: &mut PackageJob) -> QString {
    if package_running(job) {
        return QString::from("Picture Package is still running.");
    }
    if let Some(error) = job.issue.take() {
        return QString::from(error.as_str());
    }
    let Some(result) = job.result.take() else {
        return QString::from("The Picture Package job has already finished.");
    };
    match result.join() {
        Ok(Ok(prepared)) if !job.cancelled.load(Ordering::Acquire) => {
            job.prepared = Some(prepared);
            QString::default()
        }
        Ok(Ok(_)) => QString::from("Picture Package cancelled."),
        Ok(Err(reason)) => QString::from(reason.as_str()),
        Err(_) => QString::from("The Picture Package worker failed."),
    }
}

pub fn package_page_count(job: &PackageJob) -> u32 {
    job.prepared
        .as_ref()
        .map_or(0, |prepared| prepared.documents.len() as u32)
}

pub fn package_install(job: &mut PackageJob, index: u32, view: Pin<&mut PictureView>) -> bool {
    if job.cancelled.load(Ordering::Acquire) {
        return false;
    }
    let Some(document) = job
        .prepared
        .as_mut()
        .and_then(|prepared| prepared.documents.get_mut(index as usize))
        .and_then(Option::take)
    else {
        return false;
    };
    install_generated_page(view, document, "Picture Package");
    true
}

impl Drop for PackageJob {
    fn drop(&mut self) {
        package_cancel(self);
    }
}

enum Input {
    File {
        base: PathBuf,
        assignments: Vec<Option<PathBuf>>,
    },
    Folder(Vec<PathBuf>),
}

fn build_package(
    settings: &Settings,
    input: Input,
    cancelled: &AtomicBool,
    progress: &AtomicU32,
) -> PackageResult {
    build_package_with_admission(settings, input, cancelled, progress, |count| {
        settings.reservation(count)
    })
}

fn build_package_with_admission(
    settings: &Settings,
    input: Input,
    cancelled: &AtomicBool,
    progress: &AtomicU32,
    reserve: impl FnOnce(usize) -> Result<Reservation<'static>, String>,
) -> PackageResult {
    let count = match &input {
        Input::File { .. } => 1,
        Input::Folder(folder) => folder.len(),
    };
    let reservation = reserve(count)?;
    let cmyk = Profile::from_icc(&settings.cmyk).ok();
    let gray = Profile::from_icc(&settings.gray).ok();
    let mut documents = Vec::with_capacity(count);
    let mut completed = 0;
    let mut advance = || {
        completed += 1;
        progress.store(
            (completed * 1000 / (count * settings.slots.len())) as u32,
            Ordering::Release,
        );
    };
    let mut create = |sources: &[&Path]| {
        let page = build_page(
            settings,
            sources,
            cmyk.as_ref(),
            gray.as_ref(),
            cancelled,
            &mut advance,
        )?;
        documents.push(Some(page));
        Ok::<(), String>(())
    };
    match input {
        Input::File { base, assignments } => {
            let paths: Vec<_> = assignments
                .iter()
                .map(|path| path.as_deref().unwrap_or(&base))
                .collect();
            create(&paths)?;
        }
        Input::Folder(paths) => {
            for path in &paths {
                create(&vec![path.as_path(); settings.slots.len()])?;
            }
        }
    }
    check_cancel(cancelled)?;
    Ok(Prepared {
        documents,
        _reservation: reservation,
    })
}

fn check_cancel(cancelled: &AtomicBool) -> Result<(), &'static str> {
    if cancelled.load(Ordering::Acquire) {
        Err("Picture Package cancelled.")
    } else {
        Ok(())
    }
}

fn build_page(
    settings: &Settings,
    paths: &[&Path],
    cmyk: Option<&Profile>,
    gray: Option<&Profile>,
    cancelled: &AtomicBool,
    advance: &mut impl FnMut(),
) -> Result<Document, String> {
    check_cancel(cancelled)?;
    let mut document = Document::new(
        settings.width,
        settings.height,
        ColorMode::Rgb,
        BitDepth::Eight,
    );
    let white = vec![255; settings.width as usize * settings.height as usize * 4];
    if pictura_render::add_raster_layer_from_rgba(
        &mut document,
        "Background",
        settings.width,
        settings.height,
        &white,
    )
    .is_empty()
    {
        return Err("Could not create the Picture Package background.".into());
    }
    drop(white);
    pictura_codec::set_document_resolution(
        &mut document,
        Resolution {
            ppi: f64::from(settings.ppi),
            per_cm: false,
        },
    );
    pictura_codec::embed_document_icc(&mut document, &Profile::srgb().to_icc());
    for (index, path) in paths.iter().enumerate() {
        check_cancel(cancelled)?;
        if paths[..index].contains(path) {
            continue;
        }
        if !photo_extension(path) {
            return Err(format!("Unsupported photo format: {}", path.display()));
        }
        let filename = path
            .file_name()
            .and_then(|part| part.to_str())
            .ok_or_else(|| format!("Invalid filename: {}", path.display()))?;
        let source = decode_srgb(path).map_err(|error| format!("{}: {error}", path.display()))?;
        for (candidate, slot) in paths.iter().zip(&settings.slots).skip(index) {
            if candidate != path {
                continue;
            }
            check_cancel(cancelled)?;
            place(settings, &mut document, slot, &source, filename)?;
            advance();
        }
    }
    check_cancel(cancelled)?;
    if settings.flatten {
        pictura_render::flatten(&mut document).map_err(|_| "Could not flatten Picture Package.")?;
    }
    if settings.mode != ColorMode::Rgb {
        pictura_render::convert_mode_with_profiles(
            &mut document,
            settings.mode,
            cmyk,
            gray,
            settings.conversion,
        )
        .map_err(|_| "Could not convert the Picture Package color mode.")?;
    }
    DocumentComposite::new(&mut document).refresh(CompositeScope::Full, false);
    Ok(document)
}

fn place(
    settings: &Settings,
    document: &mut Document,
    slot: &PixelSlot,
    source: &DecodedRaster,
    filename: &str,
) -> Result<(), &'static str> {
    let grid = SheetGrid {
        width: f64::from(slot.width),
        height: f64::from(slot.height),
        columns: 1,
        rows: 1,
        horizontal_gap: 0.0,
        vertical_gap: 0.0,
        caption_height: f64::from(settings.label_height),
        down_first: false,
    };
    let (fit, turned) = grid
        .thumbnail(0, source.width, source.height, settings.rotate)
        .ok_or("A photo does not fit its region.")?;
    let width = (fit.width.round() as u32).clamp(1, slot.width);
    let height = (fit.height.round() as u32).clamp(1, slot.height - settings.label_height);
    let x = slot.x + (slot.width - width) / 2;
    let y = slot.y + (slot.height - settings.label_height - height) / 2;
    let (image_width, image_height) = (source.width as usize, source.height as usize);
    let (fit_width, fit_height) = if turned {
        (image_height, image_width)
    } else {
        (image_width, image_height)
    };
    let mut pixels = Vec::with_capacity(width as usize * height as usize * 4);
    for row in 0..height as usize {
        for column in 0..width as usize {
            let px = column * fit_width / width as usize;
            let py = row * fit_height / height as usize;
            let (sx, sy) = if turned {
                (py, image_height - 1 - px)
            } else {
                (px, py)
            };
            let at = (sy * image_width + sx) * 4;
            pixels.extend_from_slice(&source.rgba[at..at + 4]);
        }
    }
    let path =
        pictura_render::add_raster_layer_from_rgba(document, filename, width, height, &pixels);
    if path.is_empty() || !pictura_render::translate_layer_path(document, &path, x as i32, y as i32)
    {
        return Err("Could not place a Picture Package photo.");
    }
    let label = match settings.label_mode {
        1 => filename,
        2 => settings.label_text.as_str(),
        _ => return Ok(()),
    };
    if !label.is_empty() {
        let mut type_spec = TypeSpec::new(label, &settings.font, settings.font_size);
        type_spec.origin = (
            f64::from(slot.x),
            f64::from(slot.y + slot.height - settings.label_height),
        );
        type_spec.box_bounds = Some([
            0.0,
            0.0,
            f64::from(slot.width),
            f64::from(settings.label_height),
        ]);
        if pictura_render::add_type_layer(document, &path, &type_spec).is_empty() {
            return Err("Could not create a Picture Package label.");
        }
    }
    Ok(())
}

#[cfg(test)]
mod tests;
