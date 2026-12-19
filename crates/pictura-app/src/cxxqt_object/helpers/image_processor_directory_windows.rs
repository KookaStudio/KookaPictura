use std::ffi::c_void;
use std::fs::{self, File, OpenOptions};
use std::io;
use std::mem::{offset_of, size_of};
use std::os::windows::ffi::OsStrExt;
use std::os::windows::fs::{MetadataExt, OpenOptionsExt};
use std::os::windows::io::{AsRawHandle, RawHandle};
use std::path::{Path, PathBuf};

const FILE_SHARE_READ: u32 = 1;
const FILE_SHARE_WRITE: u32 = 2;
const DELETE: u32 = 0x0001_0000;
const GENERIC_WRITE: u32 = 0x4000_0000;

pub(super) struct PinnedDirectory {
    path: PathBuf,
    _handles: Vec<File>,
}

impl PinnedDirectory {
    pub(super) fn open(destination: &Path, name: Option<&str>) -> io::Result<Self> {
        let mut path = destination.canonicalize()?;
        let mut handles = Vec::new();
        let ancestors: Vec<_> = path.ancestors().filter(|path| path.has_root()).collect();
        for directory in ancestors.into_iter().rev() {
            handles.push(lock_directory(directory)?);
        }
        if let Some(name) = name {
            path.push(name);
            match fs::create_dir(&path) {
                Ok(()) => {}
                Err(error) if error.kind() == io::ErrorKind::AlreadyExists => {}
                Err(error) => return Err(error),
            }
            handles.push(lock_directory(&path)?);
        }
        Ok(Self {
            path,
            _handles: handles,
        })
    }

    pub(super) fn verify(&self, logical: &Path) -> io::Result<()> {
        if logical.canonicalize().is_ok_and(|path| path == self.path) {
            return Ok(());
        }
        Err(io::Error::other(
            "The Image Processor output folder changed during processing.",
        ))
    }

    pub(super) fn stage(&self, name: &Path) -> io::Result<Stage<'_>> {
        let file = OpenOptions::new()
            .write(true)
            .access_mode(GENERIC_WRITE | DELETE)
            .share_mode(FILE_SHARE_READ)
            .create_new(true)
            .open(self.path.join(name))?;
        Ok(Stage {
            root: self,
            file,
            published: false,
        })
    }
}

pub(super) struct Stage<'a> {
    root: &'a PinnedDirectory,
    file: File,
    published: bool,
}

impl Stage<'_> {
    pub(super) fn file(&mut self) -> &mut File {
        &mut self.file
    }

    pub(super) fn publish(&mut self, destination: &Path) -> io::Result<()> {
        rename_without_replacement(&self.file, &self.root.path.join(destination))?;
        self.published = true;
        Ok(())
    }
}

impl Drop for Stage<'_> {
    fn drop(&mut self) {
        if !self.published {
            const FILE_DISPOSITION_INFO: i32 = 4;
            let mut delete_file = 1_u8;
            // SAFETY: FileDispositionInfo accepts one BOOLEAN, and the handle has DELETE access.
            unsafe {
                SetFileInformationByHandle(
                    self.file.as_raw_handle(),
                    FILE_DISPOSITION_INFO,
                    (&mut delete_file as *mut u8).cast(),
                    1,
                )
            };
        }
    }
}

fn lock_directory(path: &Path) -> io::Result<File> {
    const FILE_FLAG_BACKUP_SEMANTICS: u32 = 0x0200_0000;
    const FILE_FLAG_OPEN_REPARSE_POINT: u32 = 0x0020_0000;
    const FILE_ATTRIBUTE_REPARSE_POINT: u32 = 0x400;

    // Deny rename or deletion of each component while path-based creation uses it.
    let handle = OpenOptions::new()
        .read(true)
        .share_mode(FILE_SHARE_READ | FILE_SHARE_WRITE)
        .custom_flags(FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT)
        .open(path)?;
    let metadata = handle.metadata()?;
    if !metadata.is_dir() || metadata.file_attributes() & FILE_ATTRIBUTE_REPARSE_POINT != 0 {
        return Err(io::Error::new(
            io::ErrorKind::InvalidInput,
            "unsafe output directory",
        ));
    }
    Ok(handle)
}

#[repr(C)]
struct FileRenameInfo {
    replace_or_flags: u32,
    root_directory: RawHandle,
    file_name_length: u32,
    file_name: [u16; 1],
}

fn rename_without_replacement(file: &File, destination: &Path) -> io::Result<()> {
    const FILE_RENAME_INFO: i32 = 3;

    let name: Vec<_> = destination.as_os_str().encode_wide().collect();
    let name_bytes = size_of::<u16>() * name.len();
    let offset = offset_of!(FileRenameInfo, file_name);
    let length = (offset + name_bytes + size_of::<u16>()).max(size_of::<FileRenameInfo>());
    let length_u32 = u32::try_from(length)
        .map_err(|error| io::Error::new(io::ErrorKind::InvalidInput, error))?;
    let mut buffer = vec![0_usize; length.div_ceil(size_of::<usize>())];
    let info = buffer.as_mut_ptr().cast::<FileRenameInfo>();
    // SAFETY: the aligned buffer holds the fixed header and the trailing NUL-terminated
    // file name. Zero flags disable replacement and a null root selects the absolute path.
    let result = unsafe {
        (*info).file_name_length = name_bytes as u32;
        buffer
            .as_mut_ptr()
            .cast::<u8>()
            .add(offset)
            .cast::<u16>()
            .copy_from_nonoverlapping(name.as_ptr(), name.len());
        SetFileInformationByHandle(
            file.as_raw_handle(),
            FILE_RENAME_INFO,
            info.cast(),
            length_u32,
        )
    };
    if result == 0 {
        Err(io::Error::last_os_error())
    } else {
        Ok(())
    }
}

#[link(name = "kernel32")]
unsafe extern "system" {
    fn SetFileInformationByHandle(
        file: RawHandle,
        information_class: i32,
        information: *mut c_void,
        size: u32,
    ) -> i32;
}
