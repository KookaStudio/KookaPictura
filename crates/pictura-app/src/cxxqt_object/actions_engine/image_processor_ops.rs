//! Image Processor settings and action validation against the live library.

use super::super::qobject::PictureView;
use core::pin::Pin;
use cxx_qt::CxxQtType;
use cxx_qt_lib::{QList, QString, QStringList};
use pictura_script::image_processor::{preflight_action, settings::DialogSettings};
use std::sync::{
    atomic::{AtomicBool, Ordering},
    Arc,
};
use std::thread::JoinHandle;

pub(super) struct ImageProcessorJob {
    cancel: Arc<AtomicBool>,
    handle: Option<
        JoinHandle<
            Result<
                crate::cxxqt_object::helpers::image_processor_job::JobReport,
                crate::cxxqt_object::helpers::image_processor_job::JobFailure,
            >,
        >,
    >,
}

impl Drop for ImageProcessorJob {
    fn drop(&mut self) {
        self.cancel.store(true, Ordering::Release);
    }
}

impl super::ffi::ActionsEngine {
    pub fn image_processor_add_open(
        mut self: Pin<&mut Self>,
        view: &PictureView,
        name: &QString,
    ) -> QString {
        let rust = self.as_mut().rust_mut().get_mut();
        if rust.image_processor_job.is_some() {
            return QString::from("An Image Processor job is already active.");
        }
        if rust.image_processor_open_sources.len()
            >= crate::cxxqt_object::helpers::image_processor_open_sources::MAX_OPEN_SOURCES
        {
            return QString::from("Too many open documents for Image Processor.");
        }
        match crate::cxxqt_object::helpers::image_processor_open_sources::snapshot(
            view,
            name.to_string(),
        ) {
            Ok(source) => {
                rust.image_processor_open_sources.push(source);
                QString::default()
            }
            Err(error) => QString::from(error.as_str()),
        }
    }

    pub fn image_processor_clear_open(mut self: Pin<&mut Self>) {
        self.as_mut()
            .rust_mut()
            .get_mut()
            .image_processor_open_sources
            .clear();
    }

    pub fn image_processor_raw_paths(mut self: Pin<&mut Self>, source: &QString) -> QStringList {
        let result = crate::cxxqt_object::helpers::image_processor_job::raw_paths(
            std::path::Path::new(&source.to_string()),
        );
        let rust = self.as_mut().rust_mut().get_mut();
        let paths = match result {
            Ok(paths) => {
                rust.engine.set_last_error(String::new());
                paths
            }
            Err(error) => {
                rust.engine.set_last_error(error);
                Vec::new()
            }
        };
        let mut list = QList::<QString>::default();
        for path in paths {
            if let Some(path) = path.to_str() {
                list.append(QString::from(path));
            }
        }
        QStringList::from(&list)
    }

    pub fn image_processor_validate(&self, json: &QString) -> QString {
        let result = (|| {
            let settings = DialogSettings::from_json(&json.to_string())?;
            settings.output_settings().map_err(str::to_string)?;
            if settings.run_action {
                preflight_action(
                    self.rust().engine.library(),
                    &settings.set,
                    &settings.action,
                )
                .map_err(|error| error.to_string())?;
            }
            Ok::<(), String>(())
        })();
        match result {
            Ok(()) => QString::default(),
            Err(error) => QString::from(error.as_str()),
        }
    }

    pub fn image_processor_start(
        mut self: Pin<&mut Self>,
        json: &QString,
        raw_store: i32,
        reuse_text: &QString,
        profile_id: &QString,
    ) -> bool {
        let parsed = DialogSettings::from_json(&json.to_string()).and_then(|settings| {
            let action = if settings.run_action {
                Some(
                    pictura_script::image_processor::processor_action_library(
                        self.as_ref().get_ref().rust().engine.library(),
                        &settings.set,
                        &settings.action,
                    )
                    .map_err(|error| error.to_string())?,
                )
            } else {
                None
            };
            if settings.source == 0 && settings.raw_settings {
                return Err("First-image Raw settings require a folder source.".into());
            }
            let output = settings.output_settings().map_err(str::to_string)?;
            let profile = profile_id.to_string();
            let reuse = if settings.raw_settings {
                if !["srgb", "adobe-rgb", "prophoto-rgb"].contains(&profile.as_str()) {
                    return Err("Unsupported first-image profile.".into());
                }
                let text = reuse_text.to_string();
                if text.is_empty() {
                    None
                } else {
                    Some(pictura_codec::pictura_raw_from_text_checked(&text)?)
                }
            } else {
                if !profile.is_empty() || !reuse_text.to_string().is_empty() {
                    return Err("Raw settings were supplied without first-image reuse.".into());
                }
                None
            };
            Ok((
                settings.source,
                settings.source_folder,
                settings.destination,
                output,
                reuse,
                profile,
                action,
            ))
        });
        let rust = self.as_mut().rust_mut().get_mut();
        if rust.image_processor_job.is_some() {
            rust.engine
                .set_last_error("An Image Processor job is already active.".into());
            return false;
        }
        let (source_kind, source, destination, settings, reuse, profile_id, action) = match parsed {
            Ok(value) => value,
            Err(error) => {
                rust.engine.set_last_error(error);
                return false;
            }
        };
        if source_kind == 0 && rust.image_processor_open_sources.is_empty() {
            rust.engine
                .set_last_error("There are no captured open documents.".into());
            return false;
        }
        let open_sources = std::mem::take(&mut rust.image_processor_open_sources);
        rust.engine.set_last_error(String::new());
        let cancel = Arc::new(AtomicBool::new(false));
        let worker_cancel = Arc::clone(&cancel);
        let handle = std::thread::spawn(move || {
            let profile = match profile_id.as_str() {
                "srgb" => Some(pictura_codec::Profile::srgb()),
                "adobe-rgb" => Some(pictura_codec::Profile::adobe_rgb()),
                "prophoto-rgb" => Some(pictura_codec::Profile::pro_photo()),
                _ => None,
            };
            if source_kind == 0 {
                crate::cxxqt_object::helpers::image_processor_job::run_open_sources(
                    open_sources,
                    std::path::Path::new(&destination),
                    &settings,
                    &worker_cancel,
                    action.as_ref(),
                )
            } else {
                crate::cxxqt_object::helpers::image_processor_job::run_folder(
                    std::path::Path::new(&source),
                    std::path::Path::new(&destination),
                    &settings,
                    &worker_cancel,
                    raw_store,
                    reuse.as_ref(),
                    profile.as_ref(),
                    action.as_ref(),
                )
            }
        });
        rust.image_processor_job = Some(ImageProcessorJob {
            cancel,
            handle: Some(handle),
        });
        true
    }

    pub fn image_processor_running(&self) -> bool {
        self.rust().image_processor_job.as_ref().is_some_and(|job| {
            job.handle
                .as_ref()
                .is_some_and(|handle| !handle.is_finished())
        })
    }

    pub fn image_processor_cancel(mut self: Pin<&mut Self>) {
        if let Some(job) = self
            .as_mut()
            .rust_mut()
            .get_mut()
            .image_processor_job
            .as_ref()
        {
            job.cancel.store(true, Ordering::Release);
        }
    }

    pub fn image_processor_finish(mut self: Pin<&mut Self>) -> QString {
        let rust = self.as_mut().rust_mut().get_mut();
        if rust.image_processor_job.as_ref().is_some_and(|job| {
            job.handle
                .as_ref()
                .is_some_and(|handle| !handle.is_finished())
        }) {
            return QString::from(r#"{"ok":false,"error":"Image Processor is still running."}"#);
        }
        let result = match rust.image_processor_job.take() {
            None => serde_json::json!({"ok": false, "error": "No Image Processor job."}),
            Some(mut job) => match job.handle.take().expect("job has a handle").join() {
                Ok(Ok(report)) => {
                    serde_json::json!({"ok": true, "outputs": report.outputs.iter().map(|path| path.to_string_lossy().into_owned()).collect::<Vec<_>>(), "warning": report.warnings.join("\n")})
                }
                Ok(Err(error)) => {
                    serde_json::json!({"ok": false, "error": error.message, "outputs": error.report.outputs.iter().map(|path| path.to_string_lossy().into_owned()).collect::<Vec<_>>(), "warning": error.report.warnings.join("\n")})
                }
                Err(_) => {
                    serde_json::json!({"ok": false, "error": "Image Processor worker failed."})
                }
            },
        };
        QString::from(result.to_string().as_str())
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn dropping_a_paused_job_sets_cancellation() {
        let cancel = Arc::new(AtomicBool::new(false));
        let worker_cancel = Arc::clone(&cancel);
        let (resume, wait) = std::sync::mpsc::channel();
        let (report, receive) = std::sync::mpsc::channel();
        let handle = std::thread::spawn(move || {
            wait.recv().unwrap();
            report.send(worker_cancel.load(Ordering::Acquire)).unwrap();
            Ok(
                crate::cxxqt_object::helpers::image_processor_job::JobReport {
                    outputs: Vec::new(),
                    warnings: Vec::new(),
                },
            )
        });
        let job = ImageProcessorJob {
            cancel,
            handle: Some(handle),
        };
        drop(job);
        resume.send(()).unwrap();
        assert!(receive.recv().unwrap());
    }
}
