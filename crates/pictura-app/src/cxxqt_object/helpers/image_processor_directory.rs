//! Pin output format directories so a symlink cannot redirect a write.

use std::fs::{File, OpenOptions};
use std::io;
use std::os::fd::AsRawFd;
use std::os::unix::fs::OpenOptionsExt;
use std::path::{Path, PathBuf};

pub(in crate::cxxqt_object) struct OutputDirectory {
    _root: File,
    child: File,
    logical: PathBuf,
}

impl OutputDirectory {
    pub fn open(destination: &Path, name: &str) -> io::Result<Self> {
        if !matches!(name, "JPEG" | "PSD" | "TIFF") {
            return Err(io::Error::new(io::ErrorKind::InvalidInput, "invalid output format folder"));
        }
        let root = OpenOptions::new()
            .read(true)
            .custom_flags(libc::O_DIRECTORY | libc::O_CLOEXEC)
            .open(destination)?;
        let pinned_root = PathBuf::from(format!("/proc/self/fd/{}", root.as_raw_fd()));
        let child_path = pinned_root.join(name);
        match std::fs::create_dir(&child_path) {
            Ok(()) => {},
            Err(error) if error.kind() == io::ErrorKind::AlreadyExists => {},
            Err(error) => return Err(error),
        }
        let child = OpenOptions::new().read(true)
            .custom_flags(libc::O_DIRECTORY | libc::O_NOFOLLOW | libc::O_CLOEXEC)
            .open(&child_path)?;
        Ok(Self { _root: root, child, logical: destination.join(name) })
    }

    pub fn pinned(&self) -> PathBuf {
        PathBuf::from(format!("/proc/self/fd/{}", self.child.as_raw_fd()))
    }

    pub fn logical(&self) -> &Path { &self.logical }
}

#[cfg(test)]
#[path = "image_processor_directory_tests.rs"]
mod tests;
