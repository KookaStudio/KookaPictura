//! In-place Camera Raw settings and DNG preview jobs.

use super::imp::{develop_pixels, reason, PendingRaw};
use super::save_dng::{rgb8, DngJob, DngOutcome};
use super::store::{self, RawStores, StoreKind};
use super::PictureView;
use crate::cxxqt_object::helpers::safe_io;
use crate::cxxqt_object::open_jobs::imp::open_budget;
use core::pin::Pin;
use cxx_qt::CxxQtType;
use cxx_qt_lib::QString;
use pictura_codec::{CameraRgb, DngRgb8, ImageBudget, RawLook, WhiteBalance};
use pictura_core::PicturaRawSettings;
use std::fs::{File, Metadata, OpenOptions};
use std::io::{self, Read, Write};
use std::path::{Path, PathBuf};

pub(super) enum Update {
    Save(Box<PicturaRawSettings>),
    Export,
    Previews(Box<PicturaRawSettings>),
}

pub(super) struct SourceUpdate {
    path: PathBuf,
    key: String,
    is_dng: bool,
    seed: Option<Vec<u8>>,
    as_shot: WhiteBalance,
    preview: Option<(CameraRgb, RawLook)>,
    stores: RawStores,
    update: Update,
}

impl SourceUpdate {
    pub(super) fn new(pending: &PendingRaw, stores: RawStores, update: Update) -> Self {
        let preview = matches!(&update, Update::Previews(_))
            .then(|| ((*pending.preview).clone(), pending.preview_look.clone()));
        Self {
            path: PathBuf::from(&pending.path),
            key: pending.key.clone(),
            is_dng: pending.is_dng,
            seed: pending.record.clone(),
            as_shot: pending.source.as_shot,
            preview,
            stores,
            update,
        }
    }
}

fn matches_source(now: &Metadata, original: &Metadata) -> io::Result<bool> {
    #[cfg(unix)]
    {
        use std::os::unix::fs::MetadataExt;
        if now.ino() != original.ino()
            || now.dev() != original.dev()
            || now.ctime() != original.ctime()
            || now.ctime_nsec() != original.ctime_nsec()
        {
            return Ok(false);
        }
    }
    Ok(now.is_file() && now.len() == original.len() && now.modified()? == original.modified()?)
}

fn input_changed() -> io::Error {
    io::Error::other("the raw file changed after it was opened")
}

fn export_sidecar(
    source: &SourceUpdate,
    record: &[u8],
    check_source: impl FnOnce() -> io::Result<()>,
) -> Result<DngOutcome, String> {
    let path = store::sidecar_path(&source.path);
    let original = match std::fs::metadata(&path) {
        Ok(meta) => Some(meta),
        Err(error) if error.kind() == io::ErrorKind::NotFound => None,
        Err(error) => return Err(error.to_string()),
    };
    let record = if original.is_some() {
        let existing = safe_io::read_capped(&path, store::RECORD_LIMIT)
            .ok_or_else(|| "the existing sidecar could not be read".to_string())?;
        pictura_codec::merge_raw_xmp(record, Some(&existing))
            .ok_or_else(|| "the existing sidecar's XMP could not be updated".to_string())?
    } else {
        record.to_vec()
    };
    let target = path
        .to_str()
        .ok_or_else(|| "invalid sidecar path".to_string())?;
    safe_io::write_atomically_checked(
        target,
        true,
        |out| out.write_all(&record),
        || {
            check_source()?;
            let same = match (&original, std::fs::metadata(&path)) {
                (Some(original), Ok(now)) => matches_source(&now, original)?,
                (None, Err(error)) if error.kind() == io::ErrorKind::NotFound => true,
                _ => false,
            };
            if same {
                Ok(())
            } else {
                Err(io::Error::other("the sidecar changed while being updated"))
            }
        },
    )
    .map_err(|error| error.to_string())?;
    Ok(DngOutcome::Written)
}

pub(super) fn update_source(
    mut source: SourceUpdate,
    budget: &ImageBudget,
    progress: &(dyn Fn(i32) + Sync),
    cancelled: &(dyn Fn() -> bool + Sync),
) -> Result<DngOutcome, String> {
    let database = matches!(&source.update, Update::Export | Update::Previews(_))
        .then(|| store::read_database(&source.path, &source.key, &source.stores))
        .flatten();
    if matches!(&source.update, Update::Export)
        && !database
            .as_deref()
            .is_some_and(pictura_codec::raw_xmp_has_settings)
    {
        return Err("the Camera Raw database has no settings for this file".to_string());
    }
    if cancelled() {
        return Ok(DngOutcome::Cancelled);
    }
    progress(100);
    let path = std::fs::canonicalize(&source.path).map_err(|error| error.to_string())?;
    let mut file = File::open(&path).map_err(|error| error.to_string())?;
    let meta = file.metadata().map_err(|error| error.to_string())?;
    if !meta.is_file() || meta.len() > safe_io::import_file_limit() {
        return Err("the source raw file exceeds the file limit".to_string());
    }
    let mut bytes = Vec::new();
    (&mut file)
        .take(safe_io::import_file_limit().saturating_add(1))
        .read_to_end(&mut bytes)
        .map_err(|error| error.to_string())?;
    if pictura_codec::raw_settings_key(&bytes) != source.key {
        return Err(input_changed().to_string());
    }
    if !source.is_dng {
        let Some(record) = database.as_deref() else {
            return Err("the open file is not a DNG".to_string());
        };
        if cancelled() {
            return Ok(DngOutcome::Cancelled);
        }
        return export_sidecar(&source, record, || {
            if !matches_source(&std::fs::metadata(&path)?, &meta)? {
                return Err(input_changed());
            }
            Ok(())
        });
    }
    // Replacing a directory entry must still respect the source file's permissions.
    OpenOptions::new()
        .write(true)
        .open(&path)
        .map_err(|error| error.to_string())?;
    let embedded = pictura_codec::raw_xmp(&bytes);
    let (packet, preview) = match &source.update {
        Update::Save(settings) => {
            let labelled = store::with_white_balance_label(settings, source.as_shot);
            let base = match (embedded.as_deref(), source.seed.as_deref()) {
                (Some(embedded), Some(seed)) if embedded != seed => Some(
                    pictura_codec::merge_raw_xmp(seed, Some(embedded))
                        .ok_or_else(|| "the embedded settings could not be merged".to_string())?,
                ),
                _ => embedded.or(source.seed.take()),
            };
            let packet = pictura_codec::pictura_raw_to_xmp(base.as_deref(), &labelled)
                .ok_or_else(|| "the embedded settings could not be written".to_string())?;
            (Some(packet), None)
        }
        Update::Export => {
            let packet = pictura_codec::merge_raw_xmp(
                database.as_deref().expect("database record checked"),
                embedded.as_deref(),
            )
            .ok_or_else(|| "the embedded settings could not be updated".to_string())?;
            (Some(packet), None)
        }
        Update::Previews(settings) => {
            let edge = pictura_codec::dng_preview_update_edge(&bytes).map_err(reason)?;
            let (mut camera, mut look) = source.preview.take().expect("preview in request");
            if edge > camera.width.max(camera.height) {
                let decoded = pictura_codec::decode_raw_source(&bytes, budget).map_err(reason)?;
                camera = decoded.camera;
                look = decoded.look;
            }
            progress(450);
            let developed = develop_pixels(camera, &look, source.as_shot, settings)?;
            (
                None,
                Some(rgb8(developed.width, developed.height, &developed.rgb)),
            )
        }
    };
    if cancelled() {
        return Ok(DngOutcome::Cancelled);
    }
    let preview = preview.as_ref().map(|(width, height, rgb)| DngRgb8 {
        width: *width,
        height: *height,
        rgb,
    });
    let bytes =
        pictura_codec::rewrite_dng(bytes, packet.as_deref(), preview.as_ref()).map_err(reason)?;
    let key = pictura_codec::raw_settings_key(&bytes);
    if key == source.key {
        return Ok(DngOutcome::Written);
    }
    progress(800);
    if cancelled() {
        return Ok(DngOutcome::Cancelled);
    }
    let target = path
        .to_str()
        .ok_or_else(|| "invalid DNG path".to_string())?;
    let staged_database = if matches!(&source.update, Update::Previews(_)) {
        database
            .as_deref()
            .map(|record| store::copy_database_record(&key, record, &source.stores))
            .transpose()?
            .flatten()
    } else {
        None
    };
    let result = safe_io::write_atomically_checked(
        target,
        true,
        |out| {
            out.get_ref().set_permissions(meta.permissions())?;
            out.write_all(&bytes)
        },
        || {
            if cancelled() {
                return Err(io::Error::new(io::ErrorKind::Interrupted, "save cancelled"));
            }
            if !matches_source(&std::fs::metadata(&path)?, &meta)? {
                return Err(input_changed());
            }
            Ok(())
        },
    );
    if let Err(error) = result {
        if let Some(record) = staged_database {
            let _ = std::fs::remove_file(record);
        }
        return if error.kind() == io::ErrorKind::Interrupted {
            Ok(DngOutcome::Cancelled)
        } else {
            Err(error.to_string())
        };
    }
    progress(1000);
    Ok(DngOutcome::Rewritten {
        key,
        size: bytes.len() as u64,
        packet,
    })
}

pub fn raw_source_is_dng(view: &PictureView) -> bool {
    view.rust()
        .opening
        .raw()
        .as_ref()
        .is_some_and(|pending| pending.is_dng)
}

pub fn raw_can_export_settings(view: &PictureView) -> bool {
    view.rust().opening.raw().as_ref().is_some_and(|pending| {
        let stores = RawStores::for_user(StoreKind::Database, false);
        store::read_database(Path::new(&pending.path), &pending.key, &stores)
            .as_deref()
            .is_some_and(pictura_codec::raw_xmp_has_settings)
    })
}

pub fn raw_start_settings_update(
    mut view: Pin<&mut PictureView>,
    settings: &QString,
    action: i32,
) -> bool {
    let update = match action {
        0 => Update::Save(Box::new(pictura_codec::pictura_raw_from_text(
            &settings.to_string(),
        ))),
        1 => Update::Export,
        2 => Update::Previews(Box::new(pictura_codec::pictura_raw_from_text(
            &settings.to_string(),
        ))),
        _ => return false,
    };
    let mut rust = view.as_mut().rust_mut();
    let Some(pending) = rust.opening.raw_mut() else {
        return false;
    };
    if pending.dng_job.is_some() || (!pending.is_dng && action != 1) {
        return false;
    }
    let request = SourceUpdate::new(
        pending,
        RawStores::for_user(StoreKind::Database, false),
        update,
    );
    let (budget, _) = open_budget();
    pending.dng_job = Some(DngJob::spawn(move |progress, cancelled| {
        update_source(request, &budget, progress, cancelled)
    }));
    true
}

#[cfg(test)]
mod tests;
