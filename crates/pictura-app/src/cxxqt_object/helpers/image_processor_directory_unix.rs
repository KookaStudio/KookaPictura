use std::ffi::{CStr, CString};
use std::fs::{File, OpenOptions};
use std::io;
use std::mem::MaybeUninit;
use std::os::fd::{AsRawFd, FromRawFd, RawFd};
use std::os::unix::ffi::OsStrExt;
use std::os::unix::fs::{MetadataExt, OpenOptionsExt};
use std::path::Path;

pub(super) struct PinnedDirectory(File);

impl PinnedDirectory {
    pub(super) fn open(destination: &Path, name: Option<&str>) -> io::Result<Self> {
        let root = OpenOptions::new()
            .read(true)
            .custom_flags(libc::O_DIRECTORY)
            .open(destination)?;
        let Some(name) = name else {
            return Ok(Self(root));
        };
        let name = relative_name(Path::new(name))?;
        let root_fd = root.as_raw_fd();
        // SAFETY: root stays open and name is a NUL-terminated relative path.
        let created = unsafe { libc::mkdirat(root_fd, name.as_ptr(), 0o777) };
        if let Err(error) = status(created) {
            if error.kind() != io::ErrorKind::AlreadyExists {
                return Err(error);
            }
        }
        open_directory(root_fd, &name).map(Self)
    }

    pub(super) fn verify(&self, logical: &Path) -> io::Result<()> {
        let opened = self.0.metadata()?;
        let current = std::fs::metadata(logical).ok();
        if current.is_some_and(|meta| meta.dev() == opened.dev() && meta.ino() == opened.ino()) {
            return Ok(());
        }
        Err(io::Error::other(
            "The Image Processor output folder changed during processing.",
        ))
    }

    pub(super) fn stage(&self, name: &Path) -> io::Result<Stage<'_>> {
        let name = relative_name(name)?;
        let fd = self.0.as_raw_fd();
        // SAFETY: fd stays open and name is a NUL-terminated relative path.
        status(unsafe { libc::mkdirat(fd, name.as_ptr(), 0o700) })?;
        let directory = match open_directory(fd, &name) {
            Ok(directory) => directory,
            Err(error) => {
                remove_at(fd, &name, libc::AT_REMOVEDIR);
                return Err(error);
            }
        };
        let metadata = directory.metadata()?;
        // SAFETY: geteuid has no input and simply reports the process identity.
        if metadata.uid() != unsafe { libc::geteuid() } || metadata.mode() & 0o077 != 0 {
            return Err(io::Error::other(
                "The Image Processor staging folder is not private.",
            ));
        }
        let entry = ScratchDirectory {
            root: self,
            name,
            directory,
        };
        let flags = libc::O_WRONLY | libc::O_CREAT | libc::O_EXCL | libc::O_CLOEXEC;
        // SAFETY: the directory stays open. openat requires a promoted mode with O_CREAT.
        let fd = unsafe {
            libc::openat(
                entry.directory.as_raw_fd(),
                c"output".as_ptr(),
                flags,
                0o666_i32,
            )
        };
        Ok(Stage {
            entry,
            file: owned_file(fd)?,
            renamed: false,
        })
    }
}

struct ScratchDirectory<'a> {
    root: &'a PinnedDirectory,
    name: CString,
    directory: File,
}

impl Drop for ScratchDirectory<'_> {
    fn drop(&mut self) {
        let fd = self.root.0.as_raw_fd();
        if same_entry(fd, &self.name, &self.directory).unwrap_or(false) {
            remove_at(fd, &self.name, libc::AT_REMOVEDIR);
        }
    }
}

pub(super) struct Stage<'a> {
    entry: ScratchDirectory<'a>,
    file: File,
    renamed: bool,
}

impl Stage<'_> {
    pub(super) fn file(&mut self) -> &mut File {
        &mut self.file
    }

    pub(super) fn publish(&mut self, destination: &Path) -> io::Result<()> {
        let source = self.entry.directory.as_raw_fd();
        if !same_entry(source, c"output", &self.file)? {
            return Err(io::Error::other(
                "The Image Processor staged file changed before publication.",
            ));
        }
        let target = self.entry.root.0.as_raw_fd();
        let name = relative_name(destination)?;
        match exclusive_rename(source, target, &name) {
            Ok(()) => self.renamed = true,
            Err(error)
                if [libc::ENOSYS, libc::EINVAL, libc::ENOTSUP]
                    .contains(&error.raw_os_error().unwrap_or(0)) =>
            {
                // SAFETY: both descriptors and both C strings stay live for the call.
                status(unsafe {
                    libc::linkat(source, c"output".as_ptr(), target, name.as_ptr(), 0)
                })?;
            }
            Err(error) => return Err(error),
        }
        Ok(())
    }
}

impl Drop for Stage<'_> {
    fn drop(&mut self) {
        if !self.renamed {
            remove_at(self.entry.directory.as_raw_fd(), c"output", 0);
        }
    }
}

#[cfg(target_os = "linux")]
fn exclusive_rename(source: RawFd, target: RawFd, name: &CStr) -> io::Result<()> {
    // SAFETY: both descriptors and both C strings stay live for the call.
    status(unsafe {
        libc::renameat2(
            source,
            c"output".as_ptr(),
            target,
            name.as_ptr(),
            libc::RENAME_NOREPLACE,
        )
    })
}

#[cfg(target_os = "macos")]
fn exclusive_rename(source: RawFd, target: RawFd, name: &CStr) -> io::Result<()> {
    // SAFETY: both descriptors and both C strings stay live for the call.
    status(unsafe {
        libc::renameatx_np(
            source,
            c"output".as_ptr(),
            target,
            name.as_ptr(),
            libc::RENAME_EXCL,
        )
    })
}

#[cfg(not(any(target_os = "linux", target_os = "macos")))]
fn exclusive_rename(_source: RawFd, _target: RawFd, _name: &CStr) -> io::Result<()> {
    Err(io::Error::from_raw_os_error(libc::ENOSYS))
}

fn same_entry(parent: RawFd, name: &CStr, expected: &File) -> io::Result<bool> {
    let mut actual_stat = MaybeUninit::<libc::stat>::uninit();
    let mut expected_stat = MaybeUninit::<libc::stat>::uninit();
    // SAFETY: both buffers are correctly sized for stat and the inputs stay live.
    status(unsafe {
        libc::fstatat(
            parent,
            name.as_ptr(),
            actual_stat.as_mut_ptr(),
            libc::AT_SYMLINK_NOFOLLOW,
        )
    })?;
    status(unsafe { libc::fstat(expected.as_raw_fd(), expected_stat.as_mut_ptr()) })?;
    // SAFETY: both calls succeeded and initialized their output buffers.
    let actual = unsafe { actual_stat.assume_init() };
    let expected = unsafe { expected_stat.assume_init() };
    Ok(actual.st_dev == expected.st_dev && actual.st_ino == expected.st_ino)
}

fn open_directory(parent: RawFd, name: &CStr) -> io::Result<File> {
    let flags = libc::O_RDONLY | libc::O_DIRECTORY | libc::O_NOFOLLOW | libc::O_CLOEXEC;
    // SAFETY: the descriptor stays open and name is a NUL-terminated relative path.
    owned_file(unsafe { libc::openat(parent, name.as_ptr(), flags) })
}

fn remove_at(parent: RawFd, name: &CStr, flags: libc::c_int) {
    // SAFETY: the descriptor stays open and name is a NUL-terminated relative path.
    unsafe { libc::unlinkat(parent, name.as_ptr(), flags) };
}

fn relative_name(path: &Path) -> io::Result<CString> {
    CString::new(path.as_os_str().as_bytes())
        .map_err(|error| io::Error::new(io::ErrorKind::InvalidInput, error))
}

fn status(result: libc::c_int) -> io::Result<()> {
    if result == 0 {
        Ok(())
    } else {
        Err(io::Error::last_os_error())
    }
}

fn owned_file(descriptor: RawFd) -> io::Result<File> {
    if descriptor < 0 {
        return Err(io::Error::last_os_error());
    }
    // SAFETY: a successful openat returns an owned descriptor.
    Ok(unsafe { File::from_raw_fd(descriptor) })
}
