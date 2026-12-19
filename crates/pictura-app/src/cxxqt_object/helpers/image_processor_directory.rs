//! Keep staging and publication bound to the selected output directory.

use std::fs::File;
use std::io;
use std::path::{Path, PathBuf};

#[cfg(unix)]
#[path = "image_processor_directory_unix.rs"]
mod platform;

#[cfg(windows)]
#[path = "image_processor_directory_windows.rs"]
mod platform;

pub(in crate::cxxqt_object) struct OutputDirectory {
    pinned: platform::PinnedDirectory,
    logical: PathBuf,
}

impl OutputDirectory {
    pub fn open(destination: &Path, name: &str) -> io::Result<Self> {
        if !matches!(name, "JPEG" | "PSD" | "TIFF") {
            return Err(io::Error::new(
                io::ErrorKind::InvalidInput,
                "invalid output format folder",
            ));
        }
        Ok(Self {
            pinned: platform::PinnedDirectory::open(destination, Some(name))?,
            logical: destination.join(name),
        })
    }

    #[cfg(test)]
    pub(super) fn open_existing(path: &Path) -> io::Result<Self> {
        Ok(Self {
            pinned: platform::PinnedDirectory::open(path, None)?,
            logical: path.to_path_buf(),
        })
    }

    pub(super) fn destination(&self, name: &Path) -> io::Result<PathBuf> {
        if name.file_name() != Some(name.as_os_str()) {
            return Err(io::Error::new(
                io::ErrorKind::InvalidInput,
                "invalid output name",
            ));
        }
        #[cfg(windows)]
        if name.as_os_str().as_encoded_bytes().contains(&b':') {
            return Err(io::Error::new(
                io::ErrorKind::InvalidInput,
                "invalid output name",
            ));
        }
        let path = self.logical.join(name);
        super::safe_io::reject_protected_destination(&path)?;
        Ok(path)
    }

    pub(super) fn stage(&self) -> io::Result<StagedFile<'_>> {
        let nonce = u64::from_le_bytes(pictura_codec::os_random());
        let name = PathBuf::from(format!(".pictura-image-processor-{nonce:016x}.tmp"));
        self.destination(&name)?;
        self.pinned.verify(&self.logical)?;
        Ok(StagedFile {
            directory: self,
            stage: self.pinned.stage(&name)?,
        })
    }
}

pub(super) struct StagedFile<'a> {
    directory: &'a OutputDirectory,
    stage: platform::Stage<'a>,
}

impl StagedFile<'_> {
    pub(super) fn file(&mut self) -> &mut File {
        self.stage.file()
    }

    pub(super) fn publish(&mut self, name: &Path) -> io::Result<PathBuf> {
        let destination = self.directory.destination(name)?;
        self.directory.pinned.verify(&self.directory.logical)?;
        self.stage.publish(name)?;
        self.directory
            .pinned
            .verify(&self.directory.logical)
            .map_err(|error| {
                io::Error::other(format!(
                    "{error} The finished output may be in the moved folder."
                ))
            })?;
        Ok(destination)
    }
}

#[cfg(test)]
#[path = "image_processor_directory_tests.rs"]
mod tests;
