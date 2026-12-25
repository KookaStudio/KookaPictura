use std::collections::HashSet;
use std::fs;
use std::path::{Path, PathBuf};
use std::pin::Pin;
use std::sync::atomic::{AtomicBool, AtomicU32, Ordering};
use std::sync::Arc;
use std::thread::{self, JoinHandle};

use cxx_qt::CxxQtType;
use cxx_qt_lib::{QString, QStringList};
use pictura_core::memory::{governor, Reservation};
use pictura_core::{Document, Layer};
use pictura_filters::{LensCorrectionParams, LensModel};
use pictura_render::document_ops::photomerge::{self, Layout};

use super::super::filter_tools::lens_correction::auto_params_from_exif;
use super::super::helpers::automate_raster;
use super::super::layer_codec::list_of_strings;
use super::PictureView;

#[cfg(test)]
mod tests;

const MIB: u64 = 1024 * 1024;
const MAX_WORK_BYTES: u64 = 512 * MIB;
const MAX_ENTRIES: usize = 4096;
const CANCELLED: &str = "Photomerge cancelled.";

struct JobOptions {
    files: Vec<String>,
    folder: String,
    layout: Layout,
    blend: bool,
    vignette: bool,
    geometric: bool,
}

struct Staged {
    document: Option<Document>,
    notices: Vec<String>,
    _output_memory: Reservation<'static>,
}

pub struct PhotomergeJob {
    cancel: Arc<AtomicBool>,
    progress: Arc<AtomicU32>,
    worker: Option<JoinHandle<Result<Staged, String>>>,
    staged: Option<Staged>,
    message: String,
}

impl Drop for PhotomergeJob {
    fn drop(&mut self) {
        self.cancel.store(true, Ordering::Relaxed);
    }
}

fn check(cancel: &AtomicBool) -> Result<(), String> {
    if cancel.load(Ordering::Relaxed) {
        return Err(CANCELLED.into());
    }
    Ok(())
}

fn check_source_count(count: usize) -> Result<(), String> {
    if !(2..=12).contains(&count) {
        return Err("Select 2 to 12 distinct JPEG or PNG photos.".into());
    }
    Ok(())
}

fn check_folder_entry_count(count: usize) -> Result<(), String> {
    if count > MAX_ENTRIES {
        return Err("Photomerge supports folders with at most 4096 entries.".into());
    }
    Ok(())
}

fn supported(path: &Path) -> bool {
    path.extension()
        .and_then(|e| e.to_str())
        .is_some_and(|ext| {
            ["png", "jpg", "jpeg", "jpe"]
                .iter()
                .any(|e| e.eq_ignore_ascii_case(ext))
        })
}

fn resolve_sources(
    options: &JobOptions,
    cancel: &AtomicBool,
) -> Result<Vec<(PathBuf, String)>, String> {
    let enumerated = if options.folder.is_empty() {
        options.files.iter().map(PathBuf::from).collect()
    } else {
        let directory = fs::read_dir(&options.folder)
            .map_err(|error| format!("Could not read {}: {error}", options.folder))?;
        let mut files = Vec::new();
        for (index, entry) in directory.enumerate() {
            check(cancel)?;
            check_folder_entry_count(index + 1)?;
            let entry =
                entry.map_err(|error| format!("Could not read {}: {error}", options.folder))?;
            let ty = entry.file_type().map_err(|error| {
                format!("Could not inspect {}: {error}", entry.path().display())
            })?;
            if ty.is_file() && supported(&entry.path()) {
                files.push(entry.path());
            }
        }
        files.sort_by_cached_key(|path| {
            let name = path.file_name().unwrap_or_default();
            (name.to_string_lossy().to_lowercase(), name.to_os_string())
        });
        files
    };
    let mut ids = HashSet::new();
    let mut sources = Vec::new();
    for path in enumerated {
        check(cancel)?;
        if !supported(&path) {
            return Err(format!(
                "Only JPEG and PNG photos are supported: {}",
                path.display()
            ));
        }
        let canonical = path
            .canonicalize()
            .map_err(|error| format!("Could not open {}: {error}", path.display()))?;
        let meta = canonical
            .metadata()
            .map_err(|error| format!("Could not inspect {}: {error}", path.display()))?;
        if !meta.is_file() {
            return Err(format!(
                "The source is not a regular file: {}",
                path.display()
            ));
        }
        #[cfg(unix)]
        let identity = {
            use std::os::unix::fs::MetadataExt;
            (meta.dev(), meta.ino())
        };
        #[cfg(not(unix))]
        let identity = canonical.clone();
        if ids.insert(identity) {
            let name = path
                .file_name()
                .unwrap_or_default()
                .to_string_lossy()
                .into_owned();
            sources.push((canonical, name));
            if sources.len() > 12 {
                check_source_count(sources.len())?;
            }
        }
    }
    check_source_count(sources.len())?;
    Ok(sources)
}

fn checked_source_pixels(previous: u64, (width, height): (u32, u32)) -> Result<u64, String> {
    let pixels = u64::from(width) * u64::from(height);
    if width > 8192 || height > 8192 || pixels == 0 || pixels > automate_raster::MAX_SOURCE_PIXELS {
        return Err("The photo exceeds the Photomerge input size limit.".into());
    }
    previous
        .checked_add(pixels)
        .filter(|&n| n <= 32_000_000)
        .ok_or_else(|| "Photomerge accepts at most 32 million total source pixels.".into())
}

fn admit_phase<T>(
    held: u64,
    additional: u64,
    reserve: impl FnOnce(u64) -> Option<T>,
) -> Result<T, String> {
    if held
        .checked_add(additional)
        .is_none_or(|peak| peak > MAX_WORK_BYTES)
    {
        return Err("Photomerge needs more than 512 MiB of working memory.".into());
    }
    reserve(additional).ok_or_else(|| "Not enough available memory for Photomerge.".into())
}

#[derive(Clone, Copy, PartialEq, Eq)]
enum Phase {
    Metadata,
    Source,
    Lens,
    Matching,
    Output,
}

impl Phase {
    fn purpose(self) -> &'static str {
        match self {
            Self::Metadata => "Photomerge job metadata",
            Self::Source => "Photomerge source layer",
            Self::Lens => "Photomerge lens correction",
            Self::Matching => "Photomerge registration",
            Self::Output => "Photomerge render and view installation",
        }
    }
}

fn hold(held: u64, additional: u64, phase: Phase) -> Result<Reservation<'static>, String> {
    admit_phase(held, additional, |bytes| {
        governor().reserve(bytes, phase.purpose()).ok()
    })
}

fn correct_source(
    layer: &mut Layer,
    params: Option<LensCorrectionParams>,
    vignette: bool,
    geometric: bool,
) -> Option<String> {
    if !vignette && !geometric {
        return None;
    }
    let missing = |correction: &str| {
        format!(
            "{}: {correction} was skipped. No usable matching lens correction.",
            layer.name
        )
    };
    let Some(mut params) = params else {
        return Some(missing(match (vignette, geometric) {
            (true, true) => "Vignette removal and geometric distortion correction",
            (true, false) => "Vignette removal",
            _ => "Geometric distortion correction",
        }));
    };
    let mut profile = params.profile.unwrap_or(LensModel::NONE);
    if !geometric {
        profile.distortion = LensModel::NONE.distortion;
    }
    if !vignette {
        profile.vignette = LensModel::NONE.vignette;
    }
    let mut notices = Vec::new();
    if vignette && profile.vignette == LensModel::NONE.vignette {
        notices.push(missing("Vignette removal"));
    }
    if geometric && profile.distortion == LensModel::NONE.distortion {
        notices.push(missing("Geometric distortion correction"));
    }
    if profile != LensModel::NONE {
        params.profile = Some(profile);
        if !photomerge::apply_lens(layer, &params) {
            notices.push(format!(
                "{}: the lens correction could not be applied.",
                layer.name
            ));
        }
    }
    (!notices.is_empty()).then(|| notices.join("\n"))
}

fn run(options: JobOptions, cancel: &AtomicBool, progress: &AtomicU32) -> Result<Staged, String> {
    run_with_admission(options, cancel, progress, hold, photomerge::render)
}

fn run_with_admission(
    options: JobOptions,
    cancel: &AtomicBool,
    progress: &AtomicU32,
    reserve: impl Fn(u64, u64, Phase) -> Result<Reservation<'static>, String>,
    render: impl FnOnce(
        &[Layer],
        &photomerge::Plan,
        bool,
        &AtomicBool,
        &AtomicU32,
    ) -> Result<Document, photomerge::Error>,
) -> Result<Staged, String> {
    let job_memory = reserve(0, 4 * MIB, Phase::Metadata)?;
    let sources = resolve_sources(&options, cancel)?;
    let mut layers = Vec::with_capacity(sources.len());
    let mut source_memory = Vec::with_capacity(sources.len());
    let mut notices = Vec::new();
    let mut held = job_memory.bytes();
    let mut total_pixels = 0u64;
    for (index, (path, name)) in sources.iter().enumerate() {
        check(cancel)?;
        let mut raster =
            automate_raster::decode_srgb_with_admission(path, |dimensions, encoded, decoder| {
                check(cancel)?;
                let next_pixels = checked_source_pixels(total_pixels, dimensions)?;
                let raster_bytes = (next_pixels - total_pixels) * 4 + MIB;
                let peak = encoded
                    .checked_add(decoder)
                    .and_then(|n| n.checked_add(raster_bytes))
                    .ok_or("Input memory estimate overflowed.")?;
                admit_phase(held, peak, |_| Some(()))?;
                source_memory.push(reserve(held, raster_bytes, Phase::Source)?);
                total_pixels = next_pixels;
                held += raster_bytes;
                Ok(())
            })
            .map_err(|error| format!("{name}: {error}"))?;
        check(cancel)?;
        let mut layer = photomerge::source_layer(name, raster.width, raster.height, &raster.rgba);
        let dims = (raster.width, raster.height);
        let exif = raster.exif.take();
        drop(raster);
        if options.vignette || options.geometric {
            let lens_cost = 32 * MIB + u64::from(dims.0) * u64::from(dims.1) * 18;
            let _lens = reserve(held, lens_cost, Phase::Lens)?;
            let params = exif
                .as_deref()
                .map(pictura_codec::parse_exif)
                .and_then(|exif| auto_params_from_exif(&exif, options.vignette, options.geometric));
            if let Some(notice) =
                correct_source(&mut layer, params, options.vignette, options.geometric)
            {
                notices.push(notice);
            }
        }
        layers.push(layer);
        progress.store(
            (200 * (index + 1) / sources.len()) as u32,
            Ordering::Relaxed,
        );
    }
    // Corner detection keeps six f64 planes and candidates for one 640² image.
    // Charge retained work images, descriptors, and pair tables per source.
    let matching = reserve(held, (64 + 4 * layers.len() as u64) * MIB, Phase::Matching)?;
    let plan =
        photomerge::plan(&layers, options.layout, cancel, progress).map_err(|e| e.to_string())?;
    drop(matching);

    // Seam flooding queues each directed neighbor at most once. Charge spare
    // heap capacity, analysis planes, pyramids, masks, and row coverage scratch.
    let seam_bytes = if options.blend {
        192 * plan.seam_grid_cells()
    } else {
        0
    };
    let output_bytes = 16 * MIB + 12 * plan.layer_pixels() + 24 * plan.canvas_pixels() + seam_bytes;
    let output_memory = reserve(held, output_bytes, Phase::Output)?;
    let mut document =
        render(&layers, &plan, options.blend, cancel, progress).map_err(|e| e.to_string())?;
    check(cancel)?;
    document
        .source
        .set_working_profile(Some(pictura_codec::Profile::srgb().to_icc().into()));
    progress.store(1000, Ordering::Relaxed);
    Ok(Staged {
        document: Some(document),
        notices,
        _output_memory: output_memory,
    })
}

pub(super) fn photomerge_start(
    paths: &QStringList,
    folder: &QString,
    layout: i32,
    blend: bool,
    vignette: bool,
    geometric: bool,
) -> Box<PhotomergeJob> {
    let mut job = Box::new(PhotomergeJob {
        cancel: Arc::new(AtomicBool::new(false)),
        progress: Arc::new(AtomicU32::new(0)),
        worker: None,
        staged: None,
        message: String::new(),
    });
    let Some(layout) = Layout::from_index(layout) else {
        job.message = "Unknown Photomerge layout.".into();
        return job;
    };
    if paths.iter().take(MAX_ENTRIES + 1).count() > MAX_ENTRIES {
        job.message = "Too many Photomerge input selections.".into();
        return job;
    }
    let options = JobOptions {
        files: list_of_strings(paths),
        folder: folder.to_string(),
        layout,
        blend,
        vignette,
        geometric,
    };
    let (cancel, progress) = (job.cancel.clone(), job.progress.clone());
    match thread::Builder::new()
        .name("photomerge".into())
        .spawn(move || run(options, &cancel, &progress))
    {
        Ok(worker) => job.worker = Some(worker),
        Err(error) => job.message = format!("Could not start Photomerge: {error}"),
    }
    job
}

pub(super) fn photomerge_running(job: &PhotomergeJob) -> bool {
    job.worker
        .as_ref()
        .is_some_and(|worker| !worker.is_finished())
}

pub(super) fn photomerge_progress(job: &PhotomergeJob) -> i32 {
    job.progress.load(Ordering::Relaxed) as i32
}

pub(super) fn photomerge_cancel(job: &PhotomergeJob) {
    job.cancel.store(true, Ordering::Relaxed);
}

pub(super) fn photomerge_finish(job: &mut PhotomergeJob) -> bool {
    if photomerge_running(job) {
        return false;
    }
    let Some(worker) = job.worker.take() else {
        return false;
    };
    let result = worker
        .join()
        .unwrap_or_else(|_| Err("The Photomerge worker stopped unexpectedly.".into()));
    match check(&job.cancel).and(result) {
        Ok(staged) => {
            job.message = staged.notices.join("\n");
            job.staged = Some(staged);
            true
        }
        Err(error) => {
            job.message = error;
            false
        }
    }
}

pub(super) fn photomerge_message(job: &PhotomergeJob) -> QString {
    QString::from(job.message.as_str())
}

pub(super) fn photomerge_install(job: &mut PhotomergeJob, mut view: Pin<&mut PictureView>) -> bool {
    if check(&job.cancel).is_err() {
        job.message = CANCELLED.into();
        return false;
    }
    let Some(mut document) = job.staged.as_mut().and_then(|stage| stage.document.take()) else {
        return false;
    };
    let target = crate::layer_target::LayerTarget::for_opened(
        &document,
        Some((document.layers.len() - 1).to_string()),
    );
    let mut history = crate::history::History::default();
    history.capture_live(&mut document, &None, &target, "Photomerge");
    let mut rust = view.as_mut().rust_mut();
    rust.replace_document(Some(document), history, target, None);
    rust.session.mark_unsaved();
    rust.path = None;
    rust.source_format = "psd".into();
    true
}
