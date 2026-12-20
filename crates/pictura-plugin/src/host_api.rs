//! Host-owned state and the `OpHostApi` callback table.
//!
//! Handles are generational-looking numeric ids into host maps; no internal
//! Rust layout crosses the ABI. Every callback is wrapped in `catch_unwind`
//! and re-checks the capability bit for the operation.

use std::collections::{BTreeMap, HashMap};
use std::ffi::c_void;
use std::panic::{catch_unwind, AssertUnwindSafe};

use crate::abi::*;
use crate::sandbox::{check, HostCaps};

const MAX_BUFFER_BYTES: usize = 64 * 1024 * 1024;

#[derive(Clone, Debug)]
pub struct HostLayer {
    pub width: u32,
    pub height: u32,
    pub pixels: Vec<u8>,
}

#[derive(Clone, Debug)]
pub struct HostDocument {
    pub width: u32,
    pub height: u32,
    pub layers: BTreeMap<u64, HostLayer>,
}

pub struct HostState {
    caps: HostCaps,
    active_caps: u64,
    docs: BTreeMap<u64, HostDocument>,
    next_doc: u64,
    next_layer: u64,
    logs: Vec<String>,
    buffers: HashMap<usize, Box<[u8]>>,
    undo_snapshot: Option<BTreeMap<u64, HostDocument>>,
}

impl HostState {
    pub fn new(caps: HostCaps) -> Self {
        Self {
            caps,
            active_caps: caps.raw(),
            docs: BTreeMap::new(),
            next_doc: 1,
            next_layer: 1,
            logs: Vec::new(),
            buffers: HashMap::new(),
            undo_snapshot: None,
        }
    }

    pub fn caps(&self) -> HostCaps {
        self.caps
    }

    /// The capability set checked by callbacks for the plug-in currently
    /// being called. The manager sets this to the plug-in's granted bits.
    pub fn set_active_caps(&mut self, caps: u64) {
        self.active_caps = caps;
    }

    pub fn active_caps(&self) -> u64 {
        self.active_caps
    }

    pub fn add_document(&mut self, width: u32, height: u32) -> u64 {
        let doc_id = self.next_doc;
        self.next_doc += 1;
        let layer_id = self.next_layer;
        self.next_layer += 1;
        let pixels = vec![255u8; width as usize * height as usize * 4];
        let mut layers = BTreeMap::new();
        layers.insert(
            layer_id,
            HostLayer {
                width,
                height,
                pixels,
            },
        );
        self.docs.insert(
            doc_id,
            HostDocument {
                width,
                height,
                layers,
            },
        );
        doc_id
    }

    pub fn add_layer(&mut self, doc: u64, pixels: Vec<u8>) -> Option<u64> {
        let document = self.docs.get_mut(&doc)?;
        if pixels.len() != document.width as usize * document.height as usize * 4 {
            return None;
        }
        let layer_id = self.next_layer;
        self.next_layer += 1;
        document.layers.insert(
            layer_id,
            HostLayer {
                width: document.width,
                height: document.height,
                pixels,
            },
        );
        Some(layer_id)
    }

    pub fn first_layer(&self, doc: u64) -> Option<u64> {
        self.docs.get(&doc)?.layers.keys().next().copied()
    }

    pub fn ensure_document(&mut self) -> (u64, u64) {
        if let Some(doc) = self.docs.keys().next().copied() {
            if let Some(layer) = self.first_layer(doc) {
                return (doc, layer);
            }
        }
        let doc = self.add_document(64, 64);
        let layer = self.first_layer(doc).expect("new document has a layer");
        (doc, layer)
    }

    pub fn layer_pixels(&self, doc: u64, layer: u64) -> Option<&[u8]> {
        self.docs
            .get(&doc)?
            .layers
            .get(&layer)
            .map(|layer| layer.pixels.as_slice())
    }

    pub fn set_layer_pixels(&mut self, doc: u64, layer: u64, pixels: Vec<u8>) -> bool {
        let Some(document) = self.docs.get_mut(&doc) else {
            return false;
        };
        let expected = document.width as usize * document.height as usize * 4;
        if pixels.len() != expected {
            return false;
        }
        let Some(entry) = document.layers.get_mut(&layer) else {
            return false;
        };
        entry.pixels = pixels;
        true
    }

    pub fn logs(&self) -> &[String] {
        &self.logs
    }

    pub fn clear_logs(&mut self) {
        self.logs.clear();
    }

    pub fn take_logs(&mut self) -> Vec<String> {
        std::mem::take(&mut self.logs)
    }

    pub fn buffer_count(&self) -> usize {
        self.buffers.len()
    }

    /// Builds the host table pointing at this state. The caller keeps the
    /// state at a stable address (for example in a `Box`) for as long as the
    /// plug-in may call through the table.
    pub fn host_api(&mut self) -> OpHostApi {
        OpHostApi {
            abi_major: OP_ABI_MAJOR,
            abi_minor: OP_ABI_MINOR,
            struct_size: std::mem::size_of::<OpHostApi>(),
            host_ctx: self as *mut HostState as *mut c_void,
            doc_get_pixels: Some(host_doc_get_pixels),
            doc_commit_pixels: Some(host_doc_commit_pixels),
            doc_create_layer: Some(host_doc_create_layer),
            doc_delete_layer: Some(host_doc_delete_layer),
            undo_begin: Some(host_undo_begin),
            undo_commit: Some(host_undo_commit),
            undo_abort: Some(host_undo_abort),
            log: Some(host_log),
            alloc_buffer: Some(host_alloc_buffer),
            free_buffer: Some(host_free_buffer),
        }
    }
}

unsafe fn state<'a>(host_ctx: *mut c_void) -> Option<&'a mut HostState> {
    if host_ctx.is_null() {
        None
    } else {
        Some(&mut *(host_ctx as *mut HostState))
    }
}

fn guard_call(operation: impl FnOnce() -> u32) -> u32 {
    catch_unwind(AssertUnwindSafe(operation)).unwrap_or(OP_ERR_PANIC)
}

unsafe extern "C" fn host_doc_get_pixels(
    host_ctx: *mut c_void,
    doc: u64,
    layer: u64,
    roi: OpRect,
    out_buf: *mut *mut c_void,
    out_len: *mut usize,
    out_row_bytes: *mut usize,
    out_format: *mut u32,
) -> u32 {
    guard_call(|| {
        let Some(state) = state(host_ctx) else {
            return OP_ERR_INVALID_ARG;
        };
        if let Err(status) = check(state.active_caps, OP_CAP_PIXEL_READ) {
            return status;
        }
        if roi.is_empty()
            || out_buf.is_null()
            || out_len.is_null()
            || out_row_bytes.is_null()
            || out_format.is_null()
        {
            return OP_ERR_INVALID_ARG;
        }
        let Some(document) = state.docs.get(&doc) else {
            return OP_ERR_INVALID_ARG;
        };
        let Some(entry) = document.layers.get(&layer) else {
            return OP_ERR_INVALID_ARG;
        };
        if roi.x < 0
            || roi.y < 0
            || roi.x.checked_add(roi.w).is_none()
            || roi.y.checked_add(roi.h).is_none()
            || roi.x + roi.w > document.width as i32
            || roi.y + roi.h > document.height as i32
        {
            return OP_ERR_INVALID_ARG;
        }
        let row_bytes = roi.w as usize * 4;
        let len = row_bytes * roi.h as usize;
        if len > MAX_BUFFER_BYTES {
            return OP_ERR_INVALID_ARG;
        }
        let mut buffer = vec![0u8; len];
        let doc_row = document.width as usize * 4;
        for row in 0..roi.h as usize {
            let src_start = (roi.y as usize + row) * doc_row + roi.x as usize * 4;
            let dst_start = row * row_bytes;
            if let Some(src) = entry.pixels.get(src_start..src_start + row_bytes) {
                buffer[dst_start..dst_start + row_bytes].copy_from_slice(src);
            }
        }
        let boxed: Box<[u8]> = buffer.into_boxed_slice();
        let ptr = boxed.as_ptr() as *mut u8;
        state.buffers.insert(ptr as usize, boxed);
        *out_buf = ptr as *mut c_void;
        *out_len = len;
        *out_row_bytes = row_bytes;
        *out_format = OP_FORMAT_RGBA8;
        OP_OK
    })
}

unsafe extern "C" fn host_doc_commit_pixels(
    host_ctx: *mut c_void,
    doc: u64,
    layer: u64,
    roi: OpRect,
    buf: *const c_void,
    len: usize,
    row_bytes: usize,
    format: u32,
) -> u32 {
    guard_call(|| {
        let Some(state) = state(host_ctx) else {
            return OP_ERR_INVALID_ARG;
        };
        if let Err(status) = check(state.active_caps, OP_CAP_PIXEL_WRITE) {
            return status;
        }
        if roi.is_empty() || buf.is_null() || format != OP_FORMAT_RGBA8 {
            return OP_ERR_INVALID_ARG;
        }
        let expected_row = roi.w as usize * 4;
        if row_bytes < expected_row || len < row_bytes.saturating_mul(roi.h as usize) {
            return OP_ERR_INVALID_ARG;
        }
        if roi.x.checked_add(roi.w).is_none() || roi.y.checked_add(roi.h).is_none() {
            return OP_ERR_INVALID_ARG;
        }
        let Some(document) = state.docs.get_mut(&doc) else {
            return OP_ERR_INVALID_ARG;
        };
        if roi.x < 0
            || roi.y < 0
            || roi.x + roi.w > document.width as i32
            || roi.y + roi.h > document.height as i32
        {
            return OP_ERR_INVALID_ARG;
        }
        let Some(entry) = document.layers.get_mut(&layer) else {
            return OP_ERR_INVALID_ARG;
        };
        let input = std::slice::from_raw_parts(buf as *const u8, len);
        let doc_row = document.width as usize * 4;
        for row in 0..roi.h as usize {
            let src_start = row * row_bytes;
            let dst_start = (roi.y as usize + row) * doc_row + roi.x as usize * 4;
            entry.pixels[dst_start..dst_start + expected_row]
                .copy_from_slice(&input[src_start..src_start + expected_row]);
        }
        OP_OK
    })
}

unsafe extern "C" fn host_doc_create_layer(
    host_ctx: *mut c_void,
    doc: u64,
    name: OpStr,
    out_layer: *mut u64,
) -> u32 {
    guard_call(|| {
        let Some(state) = state(host_ctx) else {
            return OP_ERR_INVALID_ARG;
        };
        if let Err(status) = check(state.active_caps, OP_CAP_DOC_MUTATE) {
            return status;
        }
        if out_layer.is_null() || name.as_str().is_none() {
            return OP_ERR_INVALID_ARG;
        }
        let Some(document) = state.docs.get(&doc) else {
            return OP_ERR_INVALID_ARG;
        };
        let width = document.width;
        let height = document.height;
        let layer_id = state.next_layer;
        state.next_layer += 1;
        let pixels = vec![0u8; width as usize * height as usize * 4];
        if let Some(document) = state.docs.get_mut(&doc) {
            document.layers.insert(
                layer_id,
                HostLayer {
                    width,
                    height,
                    pixels,
                },
            );
        }
        *out_layer = layer_id;
        OP_OK
    })
}

unsafe extern "C" fn host_doc_delete_layer(host_ctx: *mut c_void, doc: u64, layer: u64) -> u32 {
    guard_call(|| {
        let Some(state) = state(host_ctx) else {
            return OP_ERR_INVALID_ARG;
        };
        if let Err(status) = check(state.active_caps, OP_CAP_DOC_MUTATE) {
            return status;
        }
        let Some(document) = state.docs.get_mut(&doc) else {
            return OP_ERR_INVALID_ARG;
        };
        if document.layers.remove(&layer).is_some() {
            OP_OK
        } else {
            OP_ERR_INVALID_ARG
        }
    })
}

unsafe extern "C" fn host_undo_begin(host_ctx: *mut c_void, label: OpStr) -> u32 {
    guard_call(|| {
        let Some(state) = state(host_ctx) else {
            return OP_ERR_INVALID_ARG;
        };
        if label.as_str().is_none() {
            return OP_ERR_INVALID_ARG;
        }
        state.undo_snapshot = Some(state.docs.clone());
        OP_OK
    })
}

unsafe extern "C" fn host_undo_commit(host_ctx: *mut c_void) -> u32 {
    guard_call(|| {
        let Some(state) = state(host_ctx) else {
            return OP_ERR_INVALID_ARG;
        };
        state.undo_snapshot = None;
        OP_OK
    })
}

unsafe extern "C" fn host_undo_abort(host_ctx: *mut c_void) -> u32 {
    guard_call(|| {
        let Some(state) = state(host_ctx) else {
            return OP_ERR_INVALID_ARG;
        };
        if let Some(snapshot) = state.undo_snapshot.take() {
            state.docs = snapshot;
        }
        OP_OK
    })
}

unsafe extern "C" fn host_log(host_ctx: *mut c_void, message: OpStr) {
    let _ = catch_unwind(AssertUnwindSafe(|| {
        let Some(state) = state(host_ctx) else {
            return;
        };
        let text = message.as_lossy_string();
        state.logs.push(text.chars().take(1024).collect());
        if state.logs.len() > 4096 {
            state.logs.drain(0..1024);
        }
    }));
}

unsafe extern "C" fn host_alloc_buffer(host_ctx: *mut c_void, len: usize) -> *mut c_void {
    catch_unwind(AssertUnwindSafe(|| {
        if len == 0 || len > MAX_BUFFER_BYTES {
            return std::ptr::null_mut();
        }
        let Some(state) = state(host_ctx) else {
            return std::ptr::null_mut();
        };
        let boxed: Box<[u8]> = vec![0u8; len].into_boxed_slice();
        let ptr = boxed.as_ptr() as *mut u8;
        state.buffers.insert(ptr as usize, boxed);
        ptr as *mut c_void
    }))
    .unwrap_or(std::ptr::null_mut())
}

unsafe extern "C" fn host_free_buffer(host_ctx: *mut c_void, ptr: *mut c_void) {
    let _ = catch_unwind(AssertUnwindSafe(|| {
        if ptr.is_null() {
            return;
        }
        if let Some(state) = state(host_ctx) {
            state.buffers.remove(&(ptr as usize));
        }
    }));
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn overflowing_roi_is_rejected_as_invalid_arg() {
        let mut state = HostState::new(HostCaps::default());
        let doc = state.add_document(4, 4);
        let layer = state.first_layer(doc).unwrap();
        let api = state.host_api();
        let roi = OpRect::new(i32::MAX, i32::MAX, 1, 1);
        let mut out = std::ptr::null_mut();
        let mut len = 0;
        let mut row = 0;
        let mut format = 0;
        let status = unsafe {
            (api.doc_get_pixels.unwrap())(
                api.host_ctx,
                doc,
                layer,
                roi,
                &mut out,
                &mut len,
                &mut row,
                &mut format,
            )
        };
        assert_eq!(status, OP_ERR_INVALID_ARG);
        let status = unsafe {
            (api.doc_commit_pixels.unwrap())(
                api.host_ctx,
                doc,
                layer,
                roi,
                [0u8; 4].as_ptr() as *const c_void,
                4,
                4,
                OP_FORMAT_RGBA8,
            )
        };
        assert_eq!(status, OP_ERR_INVALID_ARG);
    }

    #[test]
    fn empty_roi_is_rejected_and_one_pixel_is_allowed() {
        let mut state = HostState::new(HostCaps::default());
        let doc = state.add_document(4, 4);
        let layer = state.first_layer(doc).unwrap();
        let api = state.host_api();
        let mut out = std::ptr::null_mut();
        let mut len = 0;
        let mut row = 0;
        let mut format = 0;
        let status = unsafe {
            (api.doc_get_pixels.unwrap())(
                api.host_ctx,
                doc,
                layer,
                OpRect::new(0, 0, 0, 0),
                &mut out,
                &mut len,
                &mut row,
                &mut format,
            )
        };
        assert_eq!(status, OP_ERR_INVALID_ARG);
        let status = unsafe {
            (api.doc_get_pixels.unwrap())(
                api.host_ctx,
                doc,
                layer,
                OpRect::new(0, 0, 1, 1),
                &mut out,
                &mut len,
                &mut row,
                &mut format,
            )
        };
        assert_eq!(status, OP_OK);
        assert_eq!(len, 4);
        assert_eq!(format, OP_FORMAT_RGBA8);
    }
}
