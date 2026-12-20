//! `#[repr(C)]` mirror of the stable C ABI in `ARCH-011`.

use pictura_error::ErrorCode;
use std::ffi::c_void;
use std::mem::{offset_of, size_of};

pub const OP_ABI_MAJOR: u32 = 1;
pub const OP_ABI_MINOR: u32 = 0;
pub const OP_ENTRY_SYMBOL_1: &[u8] = b"kookapictura_plugin_entry_v1\0";

pub const OP_OK: u32 = ErrorCode::Ok as u32;
pub const OP_ERR_VERSION: u32 = ErrorCode::Version as u32;
pub const OP_ERR_CAPABILITY: u32 = ErrorCode::Capability as u32;
pub const OP_ERR_INVALID_ARG: u32 = ErrorCode::InvalidArg as u32;
pub const OP_ERR_CANCELLED: u32 = ErrorCode::Cancelled as u32;
pub const OP_ERR_HOST: u32 = ErrorCode::Host as u32;
pub const OP_ERR_PANIC: u32 = ErrorCode::Panic as u32;

pub const OP_CAP_FILTER: u64 = 1 << 0;
pub const OP_CAP_IMPORT: u64 = 1 << 1;
pub const OP_CAP_EXPORT: u64 = 1 << 2;
pub const OP_CAP_FORMAT_READ: u64 = 1 << 3;
pub const OP_CAP_FORMAT_WRITE: u64 = 1 << 4;
pub const OP_CAP_AUTOMATION: u64 = 1 << 5;
pub const OP_CAP_PIXEL_READ: u64 = 1 << 6;
pub const OP_CAP_PIXEL_WRITE: u64 = 1 << 7;
pub const OP_CAP_DOC_MUTATE: u64 = 1 << 8;
pub const OP_CAP_FILESYSTEM: u64 = 1 << 9;
pub const OP_CAP_NETWORK: u64 = 1 << 10;

pub const OP_CAP_ALL: u64 = OP_CAP_FILTER
    | OP_CAP_IMPORT
    | OP_CAP_EXPORT
    | OP_CAP_FORMAT_READ
    | OP_CAP_FORMAT_WRITE
    | OP_CAP_AUTOMATION
    | OP_CAP_PIXEL_READ
    | OP_CAP_PIXEL_WRITE
    | OP_CAP_DOC_MUTATE
    | OP_CAP_FILESYSTEM
    | OP_CAP_NETWORK;

pub const OP_RESULT_NEEDS_ANOTHER_PASS: u32 = 1;

pub const OP_SEL_ABOUT: u32 = 0;
pub const OP_SEL_FILTER_PREPARE: u32 = 1;
pub const OP_SEL_FILTER_START: u32 = 2;
pub const OP_SEL_FILTER_CONTINUE: u32 = 3;
pub const OP_SEL_FILTER_FINISH: u32 = 4;
pub const OP_SEL_FORMAT_READ_PREPARE: u32 = 10;
pub const OP_SEL_FORMAT_READ_START: u32 = 11;
pub const OP_SEL_FORMAT_READ_CONTINUE: u32 = 12;
pub const OP_SEL_FORMAT_READ_FINISH: u32 = 13;
pub const OP_SEL_FORMAT_WRITE_PREPARE: u32 = 20;
pub const OP_SEL_FORMAT_WRITE_START: u32 = 21;
pub const OP_SEL_FORMAT_WRITE_CONTINUE: u32 = 22;
pub const OP_SEL_FORMAT_WRITE_FINISH: u32 = 23;
pub const OP_SEL_IMPORT: u32 = 30;
pub const OP_SEL_EXPORT: u32 = 31;
pub const OP_SEL_AUTOMATION: u32 = 32;
pub const OP_SEL_EXTENSION: u32 = 33;
pub const OP_SEL_GENERAL: u32 = 34;

pub const OP_FORMAT_RGBA8: u32 = 1;

#[repr(C)]
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct OpStr {
    pub ptr: *const u8,
    pub len: usize,
}

impl Default for OpStr {
    fn default() -> Self {
        Self {
            ptr: std::ptr::null(),
            len: 0,
        }
    }
}

impl OpStr {
    pub const fn from_str(value: &str) -> Self {
        Self {
            ptr: value.as_ptr(),
            len: value.len(),
        }
    }

    /// Reads a UTF-8 string from the ABI; a null pointer with a non-zero
    /// length or invalid UTF-8 is rejected.
    pub fn as_str(&self) -> Option<&str> {
        if self.len == 0 {
            return Some("");
        }
        if self.ptr.is_null() {
            return None;
        }
        let bytes = unsafe { std::slice::from_raw_parts(self.ptr, self.len) };
        std::str::from_utf8(bytes).ok()
    }

    pub fn as_lossy_string(&self) -> String {
        if self.len == 0 || self.ptr.is_null() {
            return String::new();
        }
        let bytes = unsafe { std::slice::from_raw_parts(self.ptr, self.len) };
        String::from_utf8_lossy(bytes).into_owned()
    }
}

#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct OpRect {
    pub x: i32,
    pub y: i32,
    pub w: i32,
    pub h: i32,
}

impl OpRect {
    pub const fn new(x: i32, y: i32, w: i32, h: i32) -> Self {
        Self { x, y, w, h }
    }

    pub fn is_empty(self) -> bool {
        self.w <= 0 || self.h <= 0
    }
}

pub type OpDocGetPixels = unsafe extern "C" fn(
    *mut c_void,
    u64,
    u64,
    OpRect,
    *mut *mut c_void,
    *mut usize,
    *mut usize,
    *mut u32,
) -> u32;
pub type OpDocCommitPixels =
    unsafe extern "C" fn(*mut c_void, u64, u64, OpRect, *const c_void, usize, usize, u32) -> u32;
pub type OpDocCreateLayer = unsafe extern "C" fn(*mut c_void, u64, OpStr, *mut u64) -> u32;
pub type OpDocDeleteLayer = unsafe extern "C" fn(*mut c_void, u64, u64) -> u32;
pub type OpUndoBegin = unsafe extern "C" fn(*mut c_void, OpStr) -> u32;
pub type OpUndoNoArg = unsafe extern "C" fn(*mut c_void) -> u32;
pub type OpLog = unsafe extern "C" fn(*mut c_void, OpStr);
pub type OpAllocBuffer = unsafe extern "C" fn(*mut c_void, usize) -> *mut c_void;
pub type OpFreeBuffer = unsafe extern "C" fn(*mut c_void, *mut c_void);

/// Host-owned function table handed to the plug-in at `negotiate`/`init`.
/// `alloc_buffer`/`free_buffer` are appended after the documented prefix so
/// the host allocator contract has a callback pair without breaking older
/// plug-ins that only inspect the prefix.
#[repr(C)]
pub struct OpHostApi {
    pub abi_major: u32,
    pub abi_minor: u32,
    pub struct_size: usize,
    pub host_ctx: *mut c_void,
    pub doc_get_pixels: Option<OpDocGetPixels>,
    pub doc_commit_pixels: Option<OpDocCommitPixels>,
    pub doc_create_layer: Option<OpDocCreateLayer>,
    pub doc_delete_layer: Option<OpDocDeleteLayer>,
    pub undo_begin: Option<OpUndoBegin>,
    pub undo_commit: Option<OpUndoNoArg>,
    pub undo_abort: Option<OpUndoNoArg>,
    pub log: Option<OpLog>,
    pub alloc_buffer: Option<OpAllocBuffer>,
    pub free_buffer: Option<OpFreeBuffer>,
}

#[repr(C)]
#[derive(Clone, Copy, Debug)]
pub struct OpProcessRequest {
    pub struct_size: usize,
    pub selector: u32,
    pub doc: u64,
    pub layer: u64,
    pub roi: OpRect,
    pub params: *mut c_void,
}

impl OpProcessRequest {
    pub fn new(selector: u32, doc: u64, layer: u64, roi: OpRect) -> Self {
        Self {
            struct_size: size_of::<Self>(),
            selector,
            doc,
            layer,
            roi,
            params: std::ptr::null_mut(),
        }
    }
}

#[repr(C)]
#[derive(Clone, Copy, Debug)]
pub struct OpProcessResult {
    pub struct_size: usize,
    pub flags: u32,
    pub message: OpStr,
}

impl Default for OpProcessResult {
    fn default() -> Self {
        Self {
            struct_size: size_of::<Self>(),
            flags: 0,
            message: OpStr::default(),
        }
    }
}

pub type OpNegotiate = unsafe extern "C" fn(*const OpHostApi, u64) -> u32;
pub type OpInit = unsafe extern "C" fn(*const OpHostApi, *mut u64) -> u32;
pub type OpProcess =
    unsafe extern "C" fn(u64, *const OpProcessRequest, *mut OpProcessResult) -> u32;
pub type OpShutdown = unsafe extern "C" fn(u64);

#[repr(C)]
pub struct OpPluginApi {
    pub abi_major: u32,
    pub abi_minor: u32,
    pub struct_size: usize,
    pub id: OpStr,
    pub name: OpStr,
    pub category: OpStr,
    pub version: OpStr,
    pub wanted_caps: u64,
    pub granted_caps: u64,
    pub negotiate: Option<OpNegotiate>,
    pub init: Option<OpInit>,
    pub process: Option<OpProcess>,
    pub shutdown: Option<OpShutdown>,
}

/// Smallest prefix the host needs to call `shutdown`; a shorter struct is
/// treated as an ABI version error.
pub const OP_PLUGIN_API_MIN_SIZE: usize =
    offset_of!(OpPluginApi, shutdown) + size_of::<Option<OpShutdown>>();

const _: () = {
    assert!(size_of::<OpStr>() == 2 * size_of::<usize>());
    assert!(size_of::<OpRect>() == 16);
    assert!(offset_of!(OpPluginApi, abi_major) == 0);
    assert!(offset_of!(OpPluginApi, abi_minor) == 4);
    assert!(OP_PLUGIN_API_MIN_SIZE <= size_of::<OpPluginApi>());
    assert!(offset_of!(OpHostApi, host_ctx) > 0);
    assert!(offset_of!(OpProcessRequest, params) > offset_of!(OpProcessRequest, roi));
};

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn status_codes_match_the_shared_error_registry() {
        assert_eq!(OP_OK, 0);
        assert_eq!(OP_ERR_VERSION, 1);
        assert_eq!(OP_ERR_CAPABILITY, 2);
        assert_eq!(OP_ERR_INVALID_ARG, 3);
        assert_eq!(OP_ERR_CANCELLED, 4);
        assert_eq!(OP_ERR_HOST, 5);
        assert_eq!(OP_ERR_PANIC, 6);
    }

    #[test]
    fn op_str_rejects_null_and_invalid_utf8() {
        assert_eq!(OpStr::default().as_str(), Some(""));
        assert_eq!(
            OpStr {
                ptr: std::ptr::null(),
                len: 2
            }
            .as_str(),
            None
        );
        let bad = [0xffu8, 0xfe];
        assert!(OpStr {
            ptr: bad.as_ptr(),
            len: bad.len()
        }
        .as_str()
        .is_none());
    }
}
