use std::ffi::c_void;
use std::fs::OpenOptions;
use std::io;
use std::mem::{size_of, MaybeUninit};
use std::os::windows::fs::OpenOptionsExt as _;
use std::os::windows::io::{AsRawHandle, RawHandle};
use std::path::Path;

#[repr(C)]
#[derive(Clone, Copy, PartialEq, Eq)]
pub(super) struct FileId {
    volume: u64,
    index: [u8; 16],
}

#[repr(C)]
struct LegacyFileInfo {
    attributes: u32,
    times: [u32; 6],
    volume: u32,
    size: [u32; 2],
    link_count: u32,
    index_high: u32,
    index_low: u32,
}

pub(super) fn file_id(path: &Path) -> io::Result<Option<FileId>> {
    const FILE_READ_ATTRIBUTES: u32 = 0x80;
    const FILE_FLAG_BACKUP_SEMANTICS: u32 = 0x0200_0000;
    const FILE_ID_INFO: i32 = 18;

    let file = match OpenOptions::new()
        .access_mode(FILE_READ_ATTRIBUTES)
        .custom_flags(FILE_FLAG_BACKUP_SEMANTICS)
        .open(path)
    {
        Ok(file) => file,
        Err(error) if error.kind() == io::ErrorKind::NotFound => return Ok(None),
        Err(error) => return Err(error),
    };
    let mut id = MaybeUninit::<FileId>::uninit();
    // SAFETY: the live handle accepts FileIdInfo and the buffer has exactly its layout.
    let result = unsafe {
        GetFileInformationByHandleEx(
            file.as_raw_handle(),
            FILE_ID_INFO,
            id.as_mut_ptr().cast(),
            size_of::<FileId>() as u32,
        )
    };
    if result != 0 {
        // SAFETY: the query initialized the entire fixed-size structure.
        return Ok(Some(unsafe { id.assume_init() }));
    }
    let error = io::Error::last_os_error();
    const ERROR_INVALID_FUNCTION: i32 = 1;
    const ERROR_NOT_SUPPORTED: i32 = 50;
    const ERROR_INVALID_PARAMETER: i32 = 87;
    if !matches!(
        error.raw_os_error(),
        Some(ERROR_INVALID_FUNCTION | ERROR_NOT_SUPPORTED | ERROR_INVALID_PARAMETER)
    ) {
        return Err(error);
    }

    let mut info = MaybeUninit::<LegacyFileInfo>::uninit();
    // SAFETY: the handle is still live, and the buffer has the native structure's layout.
    if unsafe { GetFileInformationByHandle(file.as_raw_handle(), info.as_mut_ptr()) } == 0 {
        return Err(io::Error::last_os_error());
    }
    // SAFETY: the successful call initialized all fields in the structure.
    let info = unsafe { info.assume_init() };
    let index = (u128::from(info.index_high) << 32 | u128::from(info.index_low)).to_le_bytes();
    Ok(Some(FileId {
        volume: u64::from(info.volume),
        index,
    }))
}

#[link(name = "kernel32")]
unsafe extern "system" {
    fn GetFileInformationByHandleEx(
        file: RawHandle,
        information_class: i32,
        information: *mut c_void,
        size: u32,
    ) -> i32;
    fn GetFileInformationByHandle(file: RawHandle, information: *mut LegacyFileInfo) -> i32;
}
