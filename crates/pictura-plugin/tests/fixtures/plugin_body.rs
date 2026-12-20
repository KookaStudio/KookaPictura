use std::ffi::c_void;
use std::mem::size_of;
use std::panic::{catch_unwind, AssertUnwindSafe};
use std::sync::{Mutex, OnceLock};

const OP_OK: u32 = 0;
const OP_ERR_CAPABILITY: u32 = 2;
const OP_ERR_PANIC: u32 = 6;
const OP_ABI_MINOR: u32 = 0;
const OP_RESULT_NEEDS_ANOTHER_PASS: u32 = 1;
const OP_SEL_FILTER_START: u32 = 2;
const OP_SEL_FILTER_CONTINUE: u32 = 3;

#[repr(C)]
#[derive(Clone, Copy)]
struct OpStr {
    ptr: *const u8,
    len: usize,
}

#[repr(C)]
#[derive(Clone, Copy)]
struct OpRect {
    x: i32,
    y: i32,
    w: i32,
    h: i32,
}

type OpDocGetPixels = unsafe extern "C" fn(
    *mut c_void,
    u64,
    u64,
    OpRect,
    *mut *mut c_void,
    *mut usize,
    *mut usize,
    *mut u32,
) -> u32;
type OpDocCommitPixels =
    unsafe extern "C" fn(*mut c_void, u64, u64, OpRect, *const c_void, usize, usize, u32) -> u32;
type OpDocCreateLayer = unsafe extern "C" fn(*mut c_void, u64, OpStr, *mut u64) -> u32;
type OpDocDeleteLayer = unsafe extern "C" fn(*mut c_void, u64, u64) -> u32;
type OpUndo = unsafe extern "C" fn(*mut c_void, OpStr) -> u32;
type OpUndoNoArg = unsafe extern "C" fn(*mut c_void) -> u32;
type OpLog = unsafe extern "C" fn(*mut c_void, OpStr);
type OpAlloc = unsafe extern "C" fn(*mut c_void, usize) -> *mut c_void;
type OpFree = unsafe extern "C" fn(*mut c_void, *mut c_void);

#[repr(C)]
struct OpHostApi {
    abi_major: u32,
    abi_minor: u32,
    struct_size: usize,
    host_ctx: *mut c_void,
    doc_get_pixels: Option<OpDocGetPixels>,
    doc_commit_pixels: Option<OpDocCommitPixels>,
    doc_create_layer: Option<OpDocCreateLayer>,
    doc_delete_layer: Option<OpDocDeleteLayer>,
    undo_begin: Option<OpUndo>,
    undo_commit: Option<OpUndoNoArg>,
    undo_abort: Option<OpUndoNoArg>,
    log: Option<OpLog>,
    alloc_buffer: Option<OpAlloc>,
    free_buffer: Option<OpFree>,
}

#[repr(C)]
struct OpProcessRequest {
    struct_size: usize,
    selector: u32,
    doc: u64,
    layer: u64,
    roi: OpRect,
    params: *mut c_void,
}

#[repr(C)]
struct OpProcessResult {
    struct_size: usize,
    flags: u32,
    message: OpStr,
}

type OpNegotiate = unsafe extern "C" fn(*const OpHostApi, u64) -> u32;
type OpInit = unsafe extern "C" fn(*const OpHostApi, *mut u64) -> u32;
type OpProcess = unsafe extern "C" fn(u64, *const OpProcessRequest, *mut OpProcessResult) -> u32;
type OpShutdown = unsafe extern "C" fn(u64);

#[repr(C)]
struct OpPluginApi {
    abi_major: u32,
    abi_minor: u32,
    struct_size: usize,
    id: OpStr,
    name: OpStr,
    category: OpStr,
    version: OpStr,
    wanted_caps: u64,
    granted_caps: u64,
    negotiate: Option<OpNegotiate>,
    init: Option<OpInit>,
    process: Option<OpProcess>,
    shutdown: Option<OpShutdown>,
}

#[derive(Clone, Copy)]
struct Host {
    ctx: usize,
    log: Option<OpLog>,
    doc_get_pixels: Option<OpDocGetPixels>,
}

static HOST: Mutex<Option<Host>> = Mutex::new(None);

fn text(value: &'static str) -> OpStr {
    OpStr {
        ptr: value.as_ptr(),
        len: value.len(),
    }
}

fn log_line(line: &str) {
    if let Ok(guard) = HOST.lock() {
        if let Some(host) = *guard {
            if let Some(log) = host.log {
                let message = OpStr {
                    ptr: line.as_ptr(),
                    len: line.len(),
                };
                unsafe { log(host.ctx as *mut c_void, message) };
            }
        }
    }
}

unsafe extern "C" fn negotiate(_host: *const OpHostApi, _host_caps: u64) -> u32 {
    OP_OK
}

unsafe extern "C" fn init(host: *const OpHostApi, out_ctx: *mut u64) -> u32 {
    if host.is_null() || out_ctx.is_null() {
        return 3;
    }
    let api = &*host;
    if let Ok(mut guard) = HOST.lock() {
        *guard = Some(Host {
            ctx: api.host_ctx as usize,
            log: api.log,
            doc_get_pixels: api.doc_get_pixels,
        });
    }
    if FIXTURE_BEHAVIOUR == "initcap" {
        if let Some(commit) = api.doc_commit_pixels {
            let status = commit(
                api.host_ctx,
                1,
                1,
                OpRect {
                    x: 0,
                    y: 0,
                    w: 1,
                    h: 1,
                },
                std::ptr::null(),
                0,
                4,
                1,
            );
            if status != OP_ERR_CAPABILITY {
                *out_ctx = 0;
                return 5;
            }
        }
    }
    *out_ctx = 1;
    OP_OK
}

unsafe fn process_inner(
    _ctx: u64,
    request: *const OpProcessRequest,
    result: *mut OpProcessResult,
) -> u32 {
    if request.is_null() || result.is_null() {
        return 3;
    }
    let request = &*request;
    let result = &mut *result;
    if FIXTURE_BEHAVIOUR == "panic" {
        panic!("fixture plug-in panicked");
    }
    log_line(&format!("selector:{}", request.selector));
    if FIXTURE_BEHAVIOUR == "network" && request.selector == OP_SEL_FILTER_START {
        if let Ok(guard) = HOST.lock() {
            if let Some(host) = *guard {
                if let Some(get_pixels) = host.doc_get_pixels {
                    let mut buffer: *mut c_void = std::ptr::null_mut();
                    let mut len = 0usize;
                    let mut row_bytes = 0usize;
                    let mut format = 0u32;
                    return get_pixels(
                        host.ctx as *mut c_void,
                        request.doc,
                        request.layer,
                        OpRect {
                            x: 0,
                            y: 0,
                            w: 1,
                            h: 1,
                        },
                        &mut buffer,
                        &mut len,
                        &mut row_bytes,
                        &mut format,
                    );
                }
            }
        }
        return OP_ERR_CAPABILITY;
    }
    if FIXTURE_BEHAVIOUR == "filter" {
        if request.selector == OP_SEL_FILTER_START {
            result.flags = OP_RESULT_NEEDS_ANOTHER_PASS;
        } else if request.selector == OP_SEL_FILTER_CONTINUE {
            result.flags = 0;
        }
    }
    OP_OK
}

unsafe extern "C" fn process(
    ctx: u64,
    request: *const OpProcessRequest,
    result: *mut OpProcessResult,
) -> u32 {
    match catch_unwind(AssertUnwindSafe(|| process_inner(ctx, request, result))) {
        Ok(status) => status,
        Err(_) => OP_ERR_PANIC,
    }
}

unsafe extern "C" fn shutdown(_ctx: u64) {}

static API: OnceLock<usize> = OnceLock::new();

#[no_mangle]
pub extern "C" fn kookapictura_plugin_entry_v1() -> *const OpPluginApi {
    let stored = *API.get_or_init(|| {
        let api = Box::new(OpPluginApi {
            abi_major: FIXTURE_ABI_MAJOR,
            abi_minor: OP_ABI_MINOR,
            struct_size: size_of::<OpPluginApi>(),
            id: text(FIXTURE_ID),
            name: text(FIXTURE_NAME),
            category: text(FIXTURE_CATEGORY),
            version: text(FIXTURE_VERSION),
            wanted_caps: FIXTURE_WANTED_CAPS,
            granted_caps: 0,
            negotiate: Some(negotiate),
            init: Some(init),
            process: Some(process),
            shutdown: Some(shutdown),
        });
        Box::into_raw(api) as usize
    });
    stored as *const OpPluginApi
}
