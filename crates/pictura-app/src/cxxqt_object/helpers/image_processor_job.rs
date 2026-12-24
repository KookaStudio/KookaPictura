//! Sequential, action-free folder processing stage.

use super::image_processor_prepare::OutputFormat;
use pictura_script::image_processor::model::ImageProcessorSettings;
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicBool, Ordering};

#[derive(Debug, Default)]
pub(in crate::cxxqt_object) struct JobReport {
    pub outputs: Vec<PathBuf>,
    pub warnings: Vec<String>,
}

#[derive(Debug)]
pub(in crate::cxxqt_object) struct JobFailure {
    pub message: String,
    pub report: JobReport,
}

/// Process bounded JPEG, PSD and supported Raw inputs without an action.
#[allow(dead_code)]
pub(in crate::cxxqt_object) fn run_folder(
    source: &Path,
    destination: &Path,
    settings: &ImageProcessorSettings,
    cancelled: &AtomicBool,
    raw_store: i32,
    raw_reuse: Option<&pictura_core::PicturaRawSettings>,
    first_profile: Option<&pictura_codec::Profile>,
    action: Option<&(pictura_script::ActionLibrary, usize)>,
) -> Result<JobReport, JobFailure> {
    let mut report = JobReport::default();
    match run_folder_inner(
        source,
        destination,
        settings,
        cancelled,
        raw_store,
        raw_reuse,
        first_profile,
        action,
        &mut report,
    ) {
        Ok(()) => Ok(report),
        Err(message) => Err(JobFailure { message, report }),
    }
}

fn run_folder_inner(
    source: &Path,
    destination: &Path,
    settings: &ImageProcessorSettings,
    cancelled: &AtomicBool,
    raw_store: i32,
    raw_reuse: Option<&pictura_core::PicturaRawSettings>,
    first_profile: Option<&pictura_codec::Profile>,
    action: Option<&(pictura_script::ActionLibrary, usize)>,
    report: &mut JobReport,
) -> Result<(), String> {
    settings.validate().map_err(str::to_string)?;
    if cancelled.load(Ordering::Acquire) {
        return Err("Image Processor cancelled.".into());
    }
    if !destination.is_dir() {
        return Err("The destination folder does not exist.".into());
    }
    let (inputs, warnings) = collect_inputs(source, cancelled)?;
    report.warnings.extend(warnings);
    if inputs.is_empty() {
        return Err(if report.warnings.is_empty() {
            "The source folder contains no supported images.".into()
        } else {
            report.warnings.join("\n")
        });
    }
    for path in inputs {
        if cancelled.load(Ordering::Acquire) {
            return Err("Image Processor cancelled.".into());
        }
        let ext = path
            .extension()
            .and_then(|value| value.to_str())
            .unwrap_or_default()
            .to_ascii_lowercase();
        let opened: Result<OwnedSource, String> = if ["jpg", "jpeg", "jpe"].contains(&ext.as_str())
        {
            super::image_processor_source::decode_jpeg_source(&path)
                .map(OwnedSource::Jpeg)
                .map_err(str::to_string)
        } else if ext == "psd" {
            super::image_processor_source::decode_psd_source(&path).map(OwnedSource::Psd)
        } else if let Some(path_text) = path.to_str() {
            super::super::open_jobs::load_bounded_processor_raw(path_text, raw_store, raw_reuse)
                .map(OwnedSource::Raw)
        } else {
            Err("Non-UTF-8 Raw paths are unsupported.".into())
        };
        let mut source = match opened {
            Ok(source) => source,
            Err(error) => {
                let message = format!("{}: {error}", path.display());
                if error.to_ascii_lowercase().contains("memory") {
                    return Err(message);
                }
                report.warnings.push(message);
                continue;
            }
        };
        let is_raw = matches!(&source, OwnedSource::Raw(_));
        if !is_raw
            && first_profile.is_some()
            && source.document().source.working_profile().is_none()
        {
            report.warnings.push(format!(
                "{}: cannot apply first-image profile to an untagged source.",
                path.display()
            ));
            continue;
        }
        let _action_reservation = if let Some((library, index)) = action {
            match super::image_processor_action::apply_action(
                source.document_mut(),
                library,
                *index,
                cancelled,
                false,
            ) {
                Ok(reservation) => reservation,
                Err(error) => {
                    let message = format!("{}: {error}", path.display());
                    if cancelled.load(Ordering::Acquire)
                        || error.to_ascii_lowercase().contains("memory")
                    {
                        return Err(message);
                    }
                    report.warnings.push(message);
                    continue;
                }
            }
        } else {
            None
        };
        let output_profile = first_profile;
        for (enabled, folder, ext, format) in [
            (settings.jpeg.enabled, "JPEG", "jpg", OutputFormat::Jpeg),
            (settings.psd.enabled, "PSD", "psd", OutputFormat::Psd),
            (settings.tiff.enabled, "TIFF", "tif", OutputFormat::Tiff),
        ] {
            if !enabled {
                continue;
            }
            if cancelled.load(Ordering::Acquire) {
                return Err("Image Processor cancelled.".into());
            }
            let target =
                super::image_processor_directory::OutputDirectory::open(destination, folder)
                    .map_err(|error| format!("Cannot use output folder {folder}: {error}"))?;
            let mut filename = path
                .file_stem()
                .ok_or("The input has no filename.")?
                .to_os_string();
            filename.push(".");
            filename.push(ext);
            match super::image_processor_write::write_output_in_directory(
                source.document(),
                format,
                settings,
                &target,
                Path::new(&filename),
                cancelled,
                output_profile,
            ) {
                Ok(output) => report.outputs.push(output),
                Err(error) => {
                    let message = format!("{}: {error}", path.display());
                    if cancelled.load(Ordering::Acquire)
                        || error.to_ascii_lowercase().contains("memory")
                    {
                        return Err(message);
                    }
                    report.warnings.push(message);
                    break;
                }
            }
        }
    }
    if report.outputs.is_empty() {
        return Err("No images were processed successfully.".into());
    }
    Ok(())
}

/// Process admitted snapshots captured from open documents, in tab order.
pub(in crate::cxxqt_object) fn run_open_sources(
    sources: Vec<super::image_processor_open_sources::OpenProcessorSource>,
    destination: &Path,
    settings: &ImageProcessorSettings,
    cancelled: &AtomicBool,
    action: Option<&(pictura_script::ActionLibrary, usize)>,
) -> Result<JobReport, JobFailure> {
    let mut report = JobReport::default();
    let result = (|| -> Result<(), String> {
        settings.validate().map_err(str::to_string)?;
        if !destination.is_dir() {
            return Err("The destination folder does not exist.".into());
        }
        if sources.is_empty() {
            return Err("There are no open documents to process.".into());
        }
        for mut source in sources {
            if cancelled.load(Ordering::Acquire) {
                return Err("Image Processor cancelled.".into());
            }
            let _action_reservation = if let Some((library, index)) = action {
                match super::image_processor_action::apply_action(
                    &mut source.document,
                    library,
                    *index,
                    cancelled,
                    source.has_selection,
                ) {
                    Ok(reservation) => reservation,
                    Err(error) => {
                        let message = format!("{}: {error}", source.name);
                        if cancelled.load(Ordering::Acquire)
                            || error.to_ascii_lowercase().contains("memory")
                        {
                            return Err(message);
                        }
                        report.warnings.push(message);
                        continue;
                    }
                }
            } else {
                None
            };
            let stem = Path::new(&source.name)
                .file_stem()
                .filter(|name| !name.is_empty())
                .unwrap_or_else(|| std::ffi::OsStr::new("Untitled"));
            for (enabled, folder, ext, format) in [
                (settings.jpeg.enabled, "JPEG", "jpg", OutputFormat::Jpeg),
                (settings.psd.enabled, "PSD", "psd", OutputFormat::Psd),
                (settings.tiff.enabled, "TIFF", "tif", OutputFormat::Tiff),
            ] {
                if !enabled {
                    continue;
                }
                if cancelled.load(Ordering::Acquire) {
                    return Err("Image Processor cancelled.".into());
                }
                let target =
                    super::image_processor_directory::OutputDirectory::open(destination, folder)
                        .map_err(|error| format!("Cannot use output folder {folder}: {error}"))?;
                let mut filename = stem.to_os_string();
                filename.push(".");
                filename.push(ext);
                match super::image_processor_write::write_output_in_directory(
                    &source.document,
                    format,
                    settings,
                    &target,
                    Path::new(&filename),
                    cancelled,
                    None,
                ) {
                    Ok(path) => report.outputs.push(path),
                    Err(error) => {
                        let message = format!("{}: {error}", source.name);
                        if cancelled.load(Ordering::Acquire)
                            || error.to_ascii_lowercase().contains("memory")
                        {
                            return Err(message);
                        }
                        report.warnings.push(message);
                        break;
                    }
                }
            }
        }
        if report.outputs.is_empty() {
            return Err("No images were processed successfully.".into());
        }
        Ok(())
    })();
    match result {
        Ok(()) => Ok(report),
        Err(message) => Err(JobFailure { message, report }),
    }
}

fn collect_inputs(
    source: &Path,
    cancelled: &AtomicBool,
) -> Result<(Vec<PathBuf>, Vec<String>), String> {
    let mut inputs = Vec::new();
    let mut warnings = Vec::new();
    let mut scanned = 0usize;
    let mut eligible = 0usize;
    for entry in std::fs::read_dir(source).map_err(|error| error.to_string())? {
        if cancelled.load(Ordering::Acquire) {
            return Err("Image Processor cancelled.".into());
        }
        scanned += 1;
        if scanned > 10_000 {
            return Err("The source folder exceeds 10000 entries.".into());
        }
        let entry = entry.map_err(|error| error.to_string())?;
        if !entry
            .file_type()
            .map_err(|error| error.to_string())?
            .is_file()
        {
            continue;
        }
        let name = entry.file_name();
        if name.to_string_lossy().starts_with('.') {
            continue;
        }
        let path = entry.path();
        let ext = path
            .extension()
            .and_then(|value| value.to_str())
            .unwrap_or_default()
            .to_ascii_lowercase();
        if [
            "jpg", "jpeg", "jpe", "psd", "dng", "cr2", "cr3", "nef", "arw", "orf", "rw2", "raf",
            "png", "bmp", "tif", "tiff",
        ]
        .contains(&ext.as_str())
        {
            eligible += 1;
            if eligible > 256 {
                return Err("The source folder exceeds 256 eligible inputs.".into());
            }
        }
        if [
            "jpg", "jpeg", "jpe", "psd", "dng", "cr2", "cr3", "nef", "arw", "orf", "rw2", "raf",
        ]
        .contains(&ext.as_str())
        {
            inputs.push(path);
        } else if ["png", "bmp", "tif", "tiff"].contains(&ext.as_str()) {
            warnings.push(format!(
                "{} is not a supported Image Processor input.",
                path.display()
            ));
        }
    }
    inputs.sort_by(|a, b| {
        a.file_name()
            .unwrap_or_default()
            .to_string_lossy()
            .to_lowercase()
            .cmp(
                &b.file_name()
                    .unwrap_or_default()
                    .to_string_lossy()
                    .to_lowercase(),
            )
            .then_with(|| a.cmp(b))
    });
    Ok((inputs, warnings))
}

pub(in crate::cxxqt_object) fn raw_paths(source: &Path) -> Result<Vec<PathBuf>, String> {
    let (paths, _) = collect_inputs(source, &AtomicBool::new(false))?;
    Ok(paths
        .into_iter()
        .filter(|path| {
            path.extension()
                .and_then(|value| value.to_str())
                .is_some_and(|ext| {
                    ["dng", "cr2", "cr3", "nef", "arw", "orf", "rw2", "raf"]
                        .iter()
                        .any(|raw| ext.eq_ignore_ascii_case(raw))
                })
        })
        .collect())
}

enum OwnedSource {
    Jpeg(super::image_processor_source::JpegSource),
    Psd(super::image_processor_source::PsdSource),
    Raw(super::super::open_jobs::BoundedRawSource),
}

impl OwnedSource {
    fn document_mut(&mut self) -> &mut pictura_core::Document {
        match self {
            Self::Jpeg(source) => &mut source.document,
            Self::Psd(source) => &mut source.document,
            Self::Raw(source) => &mut source.document,
        }
    }

    fn document(&self) -> &pictura_core::Document {
        match self {
            Self::Jpeg(source) => &source.document,
            Self::Psd(source) => &source.document,
            Self::Raw(source) => &source.document,
        }
    }
}

#[cfg(test)]
#[path = "image_processor_job_tests.rs"]
mod tests;
