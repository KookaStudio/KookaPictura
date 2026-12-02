//! Atomic no-clobber publication for Image Processor output.

use std::io;
use std::path::{Path, PathBuf};

/// Link a completed temporary file into place without replacing an existing
/// destination. Both paths must be on the same filesystem. The caller retains
/// ownership of the temporary name and must remove it on every outcome.
#[allow(dead_code)]
pub(in crate::cxxqt_object) fn publish_no_clobber(temp: &Path, destination: &Path) -> io::Result<()> {
    super::safe_io::reject_protected_destination(destination)?;
    std::fs::hard_link(temp, destination)
}


/// Publish without replacement, retrying an intervening destination with a
/// numeric suffix. The caller owns cleanup of the temporary name.
#[allow(dead_code)]
pub(in crate::cxxqt_object) fn publish_unique(temp: &Path, destination: &Path, cancelled: &std::sync::atomic::AtomicBool) -> io::Result<PathBuf> {
    let stem = destination.file_stem().ok_or_else(|| io::Error::new(io::ErrorKind::InvalidInput, "missing output name"))?;
    let mut candidate = destination.to_path_buf();
    for number in 1_u32..=1_000_000 {
        if cancelled.load(std::sync::atomic::Ordering::Acquire) {
            return Err(io::Error::new(io::ErrorKind::Interrupted, "Image Processor cancelled."));
        }
        match publish_no_clobber(temp, &candidate) {
            Ok(()) => return Ok(candidate),
            Err(error) if error.kind() == io::ErrorKind::AlreadyExists => {},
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
    Err(io::Error::new(io::ErrorKind::AlreadyExists, "too many output name collisions"))
}

#[cfg(test)]
#[path = "image_processor_publish_tests.rs"]
mod tests;
