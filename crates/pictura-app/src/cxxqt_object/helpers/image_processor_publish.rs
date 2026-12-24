//! Atomic no-clobber publication for Image Processor output.

use std::io;
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicBool, Ordering};

use super::image_processor_directory::StagedFile;

pub(super) fn publish_unique(
    temp: &mut StagedFile<'_>,
    destination: &Path,
    cancelled: &AtomicBool,
) -> io::Result<PathBuf> {
    let stem = destination
        .file_stem()
        .ok_or_else(|| io::Error::new(io::ErrorKind::InvalidInput, "missing output name"))?;
    let mut candidate = destination.to_path_buf();
    for number in 1_u32..=1_000_000 {
        if cancelled.load(Ordering::Acquire) {
            return Err(io::Error::new(
                io::ErrorKind::Interrupted,
                "Image Processor cancelled.",
            ));
        }
        match temp.publish(&candidate) {
            Ok(path) => return Ok(path),
            Err(error) if error.kind() == io::ErrorKind::AlreadyExists => {}
            Err(error) => return Err(error),
        }
        let mut name = stem.to_os_string();
        name.push(format!(" {}", number + 1));
        if let Some(ext) = destination.extension() {
            name.push(".");
            name.push(ext);
        }
        candidate = destination.with_file_name(name);
    }
    Err(io::Error::new(
        io::ErrorKind::AlreadyExists,
        "too many output name collisions",
    ))
}

#[cfg(test)]
#[path = "image_processor_publish_tests.rs"]
mod tests;
