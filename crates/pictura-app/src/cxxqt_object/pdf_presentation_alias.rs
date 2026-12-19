//! Protect selected input files from PDF destination replacement.

use std::io;
use std::path::{Path, PathBuf};

#[cfg(unix)]
type FileId = (u64, u64);
#[cfg(windows)]
use windows_file_identity::FileId;
#[cfg(not(any(unix, windows)))]
type FileId = ();

#[cfg(unix)]
fn file_id(path: &Path) -> io::Result<Option<FileId>> {
    use std::os::unix::fs::MetadataExt as _;
    match std::fs::metadata(path) {
        Ok(metadata) => Ok(Some((metadata.dev(), metadata.ino()))),
        Err(error) if error.kind() == io::ErrorKind::NotFound => Ok(None),
        Err(error) => Err(error),
    }
}

#[cfg(windows)]
fn file_id(path: &Path) -> io::Result<Option<FileId>> {
    windows_file_identity::file_id(path)
}

#[cfg(not(any(unix, windows)))]
fn file_id(_path: &Path) -> io::Result<Option<FileId>> {
    Ok(None)
}

#[cfg(windows)]
#[path = "pdf_presentation_file_id_windows.rs"]
mod windows_file_identity;

fn resolved(path: &Path) -> io::Result<PathBuf> {
    match std::fs::canonicalize(path) {
        Ok(path) => Ok(path),
        Err(error) if error.kind() == io::ErrorKind::NotFound => {
            let name = path
                .file_name()
                .ok_or_else(|| io::Error::other("invalid PDF destination"))?;
            let parent = path
                .parent()
                .filter(|parent| !parent.as_os_str().is_empty())
                .unwrap_or(Path::new("."));
            Ok(std::fs::canonicalize(parent)?.join(name))
        }
        Err(error) => Err(error),
    }
}

pub(super) struct ProtectedInputs {
    paths: Vec<PathBuf>,
    initial_paths: Vec<PathBuf>,
    initial_ids: Vec<FileId>,
}

impl ProtectedInputs {
    pub(super) fn new(paths: &[String]) -> io::Result<Self> {
        let mut inputs = Self {
            paths: Vec::new(),
            initial_paths: Vec::new(),
            initial_ids: Vec::new(),
        };
        for path in paths.iter().filter(|path| !path.is_empty()) {
            let path = PathBuf::from(path);
            inputs.initial_paths.push(resolved(&path)?);
            if let Some(id) = file_id(&path)? {
                inputs.initial_ids.push(id);
            }
            inputs.paths.push(path);
        }
        Ok(inputs)
    }

    #[cfg(test)]
    pub(super) fn empty() -> Self {
        Self {
            paths: Vec::new(),
            initial_paths: Vec::new(),
            initial_ids: Vec::new(),
        }
    }

    pub(super) fn check(&self, destination: &Path) -> io::Result<()> {
        let target_path = resolved(destination)?;
        let target_id = file_id(destination)?;
        if self.initial_paths.contains(&target_path)
            || target_id.is_some_and(|id| self.initial_ids.contains(&id))
        {
            return Err(io::Error::new(
                io::ErrorKind::InvalidInput,
                "PDF destination aliases a source file",
            ));
        }
        for source in &self.paths {
            let same_path = resolved(source)? == target_path;
            let source_id = file_id(source)?;
            let same_id = target_id.is_some_and(|id| source_id == Some(id));
            if same_path || same_id {
                return Err(io::Error::new(
                    io::ErrorKind::InvalidInput,
                    "PDF destination aliases a source file",
                ));
            }
        }
        Ok(())
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn pdf_destination_aliases_source() {
        let dir = std::env::temp_dir().join(format!(
            "pictura-pdf-alias-{}-{:x}",
            std::process::id(),
            u64::from_le_bytes(pictura_codec::os_random())
        ));
        std::fs::create_dir(&dir).unwrap();
        let source = dir.join("input.png");
        std::fs::write(&source, b"source bytes").unwrap();
        let hard = dir.join("hard.pdf");
        std::fs::hard_link(&source, &hard).unwrap();
        #[cfg(unix)]
        let link = {
            let path = dir.join("link.pdf");
            std::os::unix::fs::symlink(&source, &path).unwrap();
            path
        };
        let protected = ProtectedInputs::new(&[source.to_string_lossy().into_owned()]).unwrap();
        assert!(protected.check(&source).is_err());
        assert!(protected.check(&hard).is_err());
        #[cfg(unix)]
        assert!(protected.check(&link).is_err());
        let late = dir.join("late.pdf");
        assert!(protected.check(&late).is_ok());
        std::fs::hard_link(&source, &late).unwrap();
        assert!(protected.check(&late).is_err());
        assert_eq!(std::fs::read(&source).unwrap(), b"source bytes");
        let moved = dir.join("moved.png");
        std::fs::rename(&source, &moved).unwrap();
        assert!(protected.check(&hard).is_err());
        assert_eq!(std::fs::read(moved).unwrap(), b"source bytes");
        std::fs::remove_dir_all(dir).unwrap();
    }
}
