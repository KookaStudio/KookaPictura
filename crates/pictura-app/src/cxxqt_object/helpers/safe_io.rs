//! File writes and reads at the edge of untrusted input (#844).
//!
//! A save lands through a sibling temp file with an unguessable name, created
//! fresh (never through an existing file or symlink), then renamed over the
//! target. A read of a file the user picked is capped before it is buffered.

use std::io::{Read as _, Write as _};
use std::path::Path;

/// Write `bytes` to `path` atomically: a new temp file in the same directory
/// (synced first when `sync`), renamed into place. The temp file is removed
/// on any failure.
pub(in crate::cxxqt_object) fn write_atomically(
    path: &str,
    bytes: &[u8],
    sync: bool,
) -> std::io::Result<()> {
    write_atomically_with(path, sync, |out| out.write_all(bytes))
}

#[derive(Debug)]
pub(in crate::cxxqt_object) enum DurableWriteError {
    BeforeRename(std::io::Error),
    AfterRename(std::io::Error),
}

pub(in crate::cxxqt_object) fn write_durable(
    path: &Path,
    bytes: &[u8],
    sync_parent: impl FnOnce(&Path) -> std::io::Result<()>,
) -> Result<(), DurableWriteError> {
    write_durable_with(path, |out| out.write_all(bytes), sync_parent)
}

/// [`write_durable`] for a writer that streams into the temp file through
/// `write` (#1320).
pub(in crate::cxxqt_object) fn write_durable_with(
    path: &Path,
    write: impl FnOnce(&mut std::io::BufWriter<std::fs::File>) -> std::io::Result<()>,
    sync_parent: impl FnOnce(&Path) -> std::io::Result<()>,
) -> Result<(), DurableWriteError> {
    let path = path.to_str().ok_or_else(|| {
        DurableWriteError::BeforeRename(std::io::Error::other("invalid publication path"))
    })?;
    write_atomically_with(path, true, write).map_err(DurableWriteError::BeforeRename)?;
    sync_parent(parent_directory(Path::new(path))).map_err(DurableWriteError::AfterRename)
}

impl From<DurableWriteError> for std::io::Error {
    fn from(value: DurableWriteError) -> Self {
        match value {
            DurableWriteError::BeforeRename(error) | DurableWriteError::AfterRename(error) => error,
        }
    }
}

#[cfg(not(windows))]
pub(in crate::cxxqt_object) fn sync_directory(path: &Path) -> std::io::Result<()> {
    std::fs::File::open(path)?.sync_all()
}

#[cfg(windows)]
pub(in crate::cxxqt_object) fn sync_directory(path: &Path) -> std::io::Result<()> {
    // Durable replacements on Windows use the write-through rename below.
    std::fs::metadata(path).map(|_| ())
}

#[cfg(not(windows))]
fn rename(tmp: &str, path: &str, _sync: bool) -> std::io::Result<()> {
    std::fs::rename(tmp, path)
}

#[cfg(windows)]
fn rename(tmp: &str, path: &str, sync: bool) -> std::io::Result<()> {
    use std::os::windows::ffi::OsStrExt;
    #[link(name = "kernel32")]
    unsafe extern "system" {
        fn MoveFileExW(existing: *const u16, new: *const u16, flags: u32) -> i32;
    }
    if !sync {
        return std::fs::rename(tmp, path);
    }
    let wide = |path: &str| {
        Path::new(path)
            .as_os_str()
            .encode_wide()
            .chain(std::iter::once(0))
            .collect::<Vec<_>>()
    };
    let existing = wide(tmp);
    let new = wide(path);
    const REPLACE_EXISTING: u32 = 1;
    const WRITE_THROUGH: u32 = 8;
    // Both paths are live, nul-terminated buffers for the duration of the call.
    if unsafe {
        MoveFileExW(
            existing.as_ptr(),
            new.as_ptr(),
            REPLACE_EXISTING | WRITE_THROUGH,
        )
    } == 0
    {
        Err(std::io::Error::last_os_error())
    } else {
        Ok(())
    }
}

fn parent_directory(path: &Path) -> &Path {
    path.parent()
        .filter(|parent| !parent.as_os_str().is_empty())
        .unwrap_or_else(|| Path::new("."))
}

struct RemoveTempOnDrop<'a>(Option<&'a str>);

impl Drop for RemoveTempOnDrop<'_> {
    fn drop(&mut self) {
        if let Some(path) = self.0.take() {
            let _ = std::fs::remove_file(path);
        }
    }
}

/// [`write_atomically`] for a writer that streams into the temp file through
/// `write` (#1320): a failure there, or in the flush, sync or rename, removes
/// the temp file and leaves `path` as it was.
pub(in crate::cxxqt_object) fn write_atomically_with(
    path: &str,
    sync: bool,
    write: impl FnOnce(&mut std::io::BufWriter<std::fs::File>) -> std::io::Result<()>,
) -> std::io::Result<()> {
    write_atomically_checked(path, sync, write, || Ok(()))
}

/// The same atomic publication with a last source check after the temporary
/// file has been flushed and before the destination is replaced.
pub(in crate::cxxqt_object) fn write_atomically_checked(
    path: &str,
    sync: bool,
    write: impl FnOnce(&mut std::io::BufWriter<std::fs::File>) -> std::io::Result<()>,
    before_rename: impl FnOnce() -> std::io::Result<()>,
) -> std::io::Result<()> {
    reject_protected_destination(path)?;
    let tmp = format!(
        "{path}.{:016x}.tmp",
        u64::from_le_bytes(pictura_codec::os_random())
    );
    // `create_new` is O_CREAT|O_EXCL: it fails on any existing entry,
    // including a symlink planted at the predictable-looking name.
    let file = std::fs::OpenOptions::new()
        .write(true)
        .create_new(true)
        .open(&tmp)?;
    let mut cleanup = RemoveTempOnDrop(Some(&tmp));
    let mut out = std::io::BufWriter::new(file);
    let written = write(&mut out)
        .and_then(|()| out.into_inner().map_err(|e| e.into_error()))
        .and_then(|file| {
            if sync {
                file.sync_all()?;
            }
            Ok(())
        });
    written?;
    before_rename()?;
    reject_protected_destination(path)?;
    before_rename()?;
    rename(&tmp, path, sync)?;
    cleanup.0 = None;
    Ok(())
}

pub(in crate::cxxqt_object) fn reject_protected_destination(
    path: impl AsRef<Path>,
) -> std::io::Result<()> {
    if crate::cxxqt_object::open_jobs::compatibility::destination_is_protected(path.as_ref()) {
        return Err(std::io::Error::new(
            std::io::ErrorKind::PermissionDenied,
            "destination is an open read-only source file",
        ));
    }
    Ok(())
}

/// Read exactly the size observed on a regular file handle, within the caller's cap.
pub(in crate::cxxqt_object) fn read_regular_capped(
    path: &Path,
    limit: u64,
) -> std::io::Result<Vec<u8>> {
    use std::io::{Error, ErrorKind};
    let mut options = std::fs::OpenOptions::new();
    options.read(true);
    #[cfg(unix)]
    {
        use std::os::unix::fs::OpenOptionsExt as _;
        options.custom_flags(libc::O_NONBLOCK | libc::O_NOCTTY);
    }
    let mut file = options.open(path)?;
    let metadata = file.metadata()?;
    if !metadata.is_file() || metadata.len() > limit {
        return Err(Error::new(
            ErrorKind::InvalidData,
            "not a regular file or over the byte limit",
        ));
    }
    let expected = usize::try_from(metadata.len())
        .map_err(|_| Error::new(ErrorKind::InvalidData, "input size does not fit memory"))?;
    let mut bytes = Vec::new();
    bytes
        .try_reserve_exact(expected)
        .map_err(|error| Error::new(ErrorKind::OutOfMemory, error))?;
    bytes.resize(expected, 0);
    file.read_exact(&mut bytes)?;
    match file.read_exact(&mut [0]) {
        Err(error) if error.kind() == ErrorKind::UnexpectedEof => {}
        Err(error) => return Err(error),
        Ok(()) => {
            return Err(Error::new(
                ErrorKind::InvalidData,
                "input grew while it was read",
            ))
        }
    }
    Ok(bytes)
}

/// The bytes of `path`, or `None` when it cannot be read or holds more than
/// `limit` bytes.
pub(in crate::cxxqt_object) fn read_capped(path: impl AsRef<Path>, limit: u64) -> Option<Vec<u8>> {
    let file = std::fs::File::open(path).ok()?;
    if file.metadata().ok()?.len() > limit {
        return None;
    }
    let mut bytes = Vec::new();
    file.take(limit.saturating_add(1))
        .read_to_end(&mut bytes)
        .ok()?;
    (bytes.len() as u64 <= limit).then_some(bytes)
}

/// Publish a sibling file `write` streams without replacing an existing destination.
pub(in crate::cxxqt_object) fn write_new_atomically_with(
    path: &Path,
    write: impl FnOnce(&mut std::io::BufWriter<std::fs::File>) -> std::io::Result<()>,
) -> std::io::Result<()> {
    reject_protected_destination(path)?;
    let suffix = u64::from_le_bytes(pictura_codec::os_random());
    let temporary = path.with_file_name(format!(".pictura-{suffix:016x}.tmp"));
    let file = std::fs::OpenOptions::new()
        .write(true)
        .create_new(true)
        .open(&temporary)?;
    let mut out = std::io::BufWriter::new(file);
    let written =
        write(&mut out).and_then(|()| out.into_inner().map(drop).map_err(|e| e.into_error()));
    let result = written.and_then(|()| {
        reject_protected_destination(path)?;
        std::fs::hard_link(&temporary, path)
    });
    let _ = std::fs::remove_file(temporary);
    result
}

/// The largest raster file an import reads: no compressed image larger than
/// its own decoded budget is plausible.
pub(in crate::cxxqt_object) fn import_file_limit() -> u64 {
    pictura_codec::ImageBudget::default().max_alloc_bytes
}

#[cfg(test)]
mod tests {
    use super::*;

    fn scratch(name: &str) -> std::path::PathBuf {
        let dir = std::env::temp_dir().join(format!(
            "pictura-safe-io-{name}-{}-{:x}",
            std::process::id(),
            u64::from_le_bytes(pictura_codec::os_random())
        ));
        std::fs::create_dir_all(&dir).unwrap();
        dir
    }

    // [sps_error_no_file]
    #[test]
    fn write_atomically_with_keeps_the_target_on_error() {
        let dir = scratch("stream-error");
        let target = dir.join("doc.psd");
        std::fs::write(&target, b"previous").unwrap();
        let path = target.to_string_lossy().into_owned();
        let failed = write_atomically_with(&path, true, |out| {
            out.write_all(&[7u8; 100_000])?;
            Err(std::io::Error::other("encode failed"))
        });
        assert!(failed.is_err());
        assert_eq!(std::fs::read(&target).unwrap(), b"previous");
        let names: Vec<_> = std::fs::read_dir(&dir)
            .unwrap()
            .map(|e| e.unwrap().file_name())
            .collect();
        assert_eq!(names, vec![std::ffi::OsString::from("doc.psd")]);
        write_atomically_with(&path, false, |out| out.write_all(b"next")).unwrap();
        assert_eq!(std::fs::read(&target).unwrap(), b"next");
        let _ = std::fs::remove_dir_all(&dir);
    }

    #[test]
    fn before_rename_refusal_preserves_target_and_removes_temp() {
        let dir = scratch("before-rename");
        let target = dir.join("doc.pdf");
        std::fs::write(&target, b"previous").unwrap();
        let path = target.to_string_lossy().into_owned();
        let result = write_atomically_checked(
            &path,
            false,
            |out| out.write_all(b"replacement"),
            || {
                Err(std::io::Error::new(
                    std::io::ErrorKind::Interrupted,
                    "cancelled",
                ))
            },
        );
        assert_eq!(result.unwrap_err().kind(), std::io::ErrorKind::Interrupted);
        assert_eq!(std::fs::read(&target).unwrap(), b"previous");
        assert_eq!(std::fs::read_dir(&dir).unwrap().count(), 1);
        let _ = std::fs::remove_dir_all(&dir);
    }

    fn leftovers(dir: &Path) -> Vec<String> {
        std::fs::read_dir(dir)
            .unwrap()
            .map(|e| e.unwrap().file_name().to_string_lossy().into_owned())
            .filter(|n| n.ends_with(".tmp"))
            .collect()
    }

    #[test]
    fn an_atomic_write_replaces_the_target_and_leaves_no_temp_file() {
        let dir = scratch("replace");
        let path = dir.join("out.psd");
        std::fs::write(&path, b"old").unwrap();
        write_atomically(path.to_str().unwrap(), b"new", true).unwrap();
        assert_eq!(std::fs::read(&path).unwrap(), b"new");
        assert!(leftovers(&dir).is_empty());
        let _ = std::fs::remove_dir_all(&dir);
    }

    #[cfg(unix)]
    #[test]
    fn a_planted_temp_symlink_is_not_followed() {
        // The temp name was `<path>.tmp`, so a symlink planted there redirected
        // the write to its target (#844 M6).
        let dir = scratch("symlink");
        let victim = dir.join("victim");
        std::fs::write(&victim, b"keep").unwrap();
        let path = dir.join("out.psd");
        std::os::unix::fs::symlink(&victim, format!("{}.tmp", path.display())).unwrap();
        write_atomically(path.to_str().unwrap(), b"new", false).unwrap();
        assert_eq!(std::fs::read(&victim).unwrap(), b"keep");
        assert_eq!(std::fs::read(&path).unwrap(), b"new");
        let _ = std::fs::remove_dir_all(&dir);
    }

    #[test]
    fn new_export_cleans_up_failed_streams_and_protects_existing_destinations() {
        let dir = scratch("new-export");
        let target = dir.join("new.psd");
        let result = write_new_atomically_with(&target, |out| {
            out.write_all(b"partial")?;
            Err(std::io::Error::other("injected stream failure"))
        });
        assert!(result.is_err());
        assert!(!target.exists());
        assert!(leftovers(&dir).is_empty());

        let existing = dir.join("existing.psd");
        std::fs::write(&existing, b"original").unwrap();
        let alias = dir.join("alias.psd");
        std::fs::hard_link(&existing, &alias).unwrap();
        for path in [&existing, &alias] {
            assert!(write_new_atomically_with(path, |out| out.write_all(b"replacement")).is_err());
        }
        assert_eq!(std::fs::read(&existing).unwrap(), b"original");
        assert_eq!(std::fs::read(&alias).unwrap(), b"original");
        assert!(leftovers(&dir).is_empty());
        let _ = std::fs::remove_dir_all(&dir);
    }

    #[test]
    fn temp_names_are_unpredictable() {
        let a: [u8; 8] = pictura_codec::os_random();
        let b: [u8; 8] = pictura_codec::os_random();
        assert_ne!(a, b);
    }

    #[cfg(unix)]
    #[test]
    fn regular_capped_read_refuses_fifo_and_oversize() {
        use std::ffi::CString;
        use std::os::unix::ffi::OsStrExt as _;
        let directory = scratch("regular-input");
        let path = directory.join("file");
        std::fs::write(&path, [1u8, 2, 3]).unwrap();
        assert_eq!(read_regular_capped(&path, 3).unwrap(), [1, 2, 3]);
        assert!(read_regular_capped(&path, 2).is_err());
        let fifo = directory.join("pipe");
        let fifo_name = CString::new(fifo.as_os_str().as_bytes()).unwrap();
        // SAFETY: fifo_name remains a valid NUL-terminated path for this call.
        assert_eq!(unsafe { libc::mkfifo(fifo_name.as_ptr(), 0o600) }, 0);
        assert!(read_regular_capped(&fifo, 3).is_err());
        std::fs::remove_dir_all(directory).unwrap();
    }

    #[test]
    fn a_capped_read_refuses_a_larger_file() {
        let dir = scratch("capped");
        let path = dir.join("big.png");
        std::fs::write(&path, [0u8; 100]).unwrap();
        assert_eq!(read_capped(&path, 100).map(|b| b.len()), Some(100));
        assert_eq!(read_capped(&path, 99), None);
        assert_eq!(read_capped(dir.join("missing"), 100), None);
        let _ = std::fs::remove_dir_all(&dir);
    }
}
