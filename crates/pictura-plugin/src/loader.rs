//! Dynamic loader and the in-tree/dynamic plug-in trait boundary.

use std::ffi::c_void;
use std::fmt;
use std::mem::ManuallyDrop;
use std::panic::{catch_unwind, AssertUnwindSafe};
use std::path::Path;

use libloading::Library;
use pictura_error::ErrorCode;

use crate::abi::*;
use crate::host_api::HostState;
use crate::kind::PluginKind;
use crate::metadata::PluginMetadata;
use crate::sandbox::HostCaps;

#[derive(Clone, Debug)]
pub struct ProcessRequest {
    pub selector: u32,
    pub doc: u64,
    pub layer: u64,
    pub roi: OpRect,
    pub params: *mut c_void,
}

impl ProcessRequest {
    pub fn new(selector: u32, doc: u64, layer: u64, roi: OpRect) -> Self {
        Self {
            selector,
            doc,
            layer,
            roi,
            params: std::ptr::null_mut(),
        }
    }
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct ProcessOutcome {
    pub status: u32,
    pub flags: u32,
    pub message: String,
}

impl ProcessOutcome {
    pub fn ok(flags: u32) -> Self {
        Self {
            status: OP_OK,
            flags,
            message: String::new(),
        }
    }

    pub fn error(status: u32, message: impl Into<String>) -> Self {
        Self {
            status,
            flags: 0,
            message: message.into(),
        }
    }

    pub fn is_ok(&self) -> bool {
        self.status == OP_OK
    }
}

pub trait Plugin {
    fn metadata(&self) -> &PluginMetadata;
    fn kind(&self) -> PluginKind;
    fn granted_caps(&self) -> u64;
    fn process(&mut self, request: &ProcessRequest) -> ProcessOutcome;
    fn shutdown(&mut self);
}

#[derive(Debug)]
pub enum LoadError {
    NotPlugin,
    VersionMismatch { plugin_major: u32, host_major: u32 },
    InvalidAbi(String),
    InvalidMetadata(String),
    CapabilityDenied(String),
    NegotiateFailed(u32),
    InitFailed(u32),
    Panicked,
}

impl fmt::Display for LoadError {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            Self::NotPlugin => write!(f, "not a Kooka Pictura plug-in"),
            Self::VersionMismatch {
                plugin_major,
                host_major,
            } => write!(
                f,
                "ABI major mismatch: plug-in {plugin_major}, host {host_major}"
            ),
            Self::InvalidAbi(detail) => write!(f, "invalid plug-in ABI: {detail}"),
            Self::InvalidMetadata(detail) => write!(f, "invalid plug-in metadata: {detail}"),
            Self::CapabilityDenied(detail) => write!(f, "capability denied: {detail}"),
            Self::NegotiateFailed(status) => write!(f, "plug-in negotiation failed ({status})"),
            Self::InitFailed(status) => write!(f, "plug-in initialization failed ({status})"),
            Self::Panicked => write!(f, "plug-in panicked during load"),
        }
    }
}

pub struct LoadedPlugin {
    library: ManuallyDrop<Library>,
    api: *const OpPluginApi,
    process: Option<OpProcess>,
    shutdown: Option<OpShutdown>,
    ctx: u64,
    pub metadata: PluginMetadata,
    pub warnings: Vec<String>,
    pub wanted_caps: u64,
    pub granted_caps: u64,
    pub abi_minor: u32,
    shutdown_done: bool,
}

// The manager serializes all plug-in calls under its mutex; the library is
// pinned for the process lifetime.
unsafe impl Send for LoadedPlugin {}

impl LoadedPlugin {
    pub fn load(path: &Path, host: &mut HostState, host_caps: HostCaps) -> Result<Self, LoadError> {
        let result = Self::load_inner(path, host, host_caps);
        host.set_active_caps(host_caps.raw());
        result
    }

    fn load_inner(
        path: &Path,
        host: &mut HostState,
        host_caps: HostCaps,
    ) -> Result<Self, LoadError> {
        let host_api = host.host_api();
        let host_caps = host_caps.raw();
        let library = unsafe { Library::new(path) }.map_err(|_| LoadError::NotPlugin)?;
        let entry = unsafe {
            library.get::<unsafe extern "C" fn() -> *const OpPluginApi>(OP_ENTRY_SYMBOL_1)
        }
        .map_err(|_| LoadError::NotPlugin)?;
        let api = match catch_unwind(AssertUnwindSafe(|| unsafe { entry() })) {
            Ok(api) => api,
            Err(_) => return Err(LoadError::Panicked),
        };
        if api.is_null() {
            return Err(LoadError::NotPlugin);
        }
        let header = unsafe { &*api };
        let plugin_major = header.abi_major;
        let plugin_minor = header.abi_minor;
        let struct_size = header.struct_size;
        if plugin_major != OP_ABI_MAJOR {
            return Err(LoadError::VersionMismatch {
                plugin_major,
                host_major: OP_ABI_MAJOR,
            });
        }
        if struct_size < OP_PLUGIN_API_MIN_SIZE {
            return Err(LoadError::InvalidAbi(format!(
                "struct_size {struct_size} is smaller than the required {OP_PLUGIN_API_MIN_SIZE}"
            )));
        }
        let id = header
            .id
            .as_str()
            .ok_or_else(|| LoadError::InvalidMetadata("id is not UTF-8".into()))?;
        let name = header
            .name
            .as_str()
            .ok_or_else(|| LoadError::InvalidMetadata("name is not UTF-8".into()))?;
        let category = header
            .category
            .as_str()
            .ok_or_else(|| LoadError::InvalidMetadata("category is not UTF-8".into()))?;
        let version = header
            .version
            .as_str()
            .ok_or_else(|| LoadError::InvalidMetadata("version is not UTF-8".into()))?;
        let parsed = PluginMetadata::parse(id, name, category, version)
            .map_err(LoadError::InvalidMetadata)?;
        let wanted_caps = header.wanted_caps;
        let negotiate = header.negotiate;
        let init = header.init;
        let process = header.process;
        let shutdown = header.shutdown;
        let kind = PluginKind::from_caps(wanted_caps);
        let granted_caps = wanted_caps & host_caps;
        let required = kind.required_capabilities();
        if required != 0 && granted_caps & required != required {
            return Err(LoadError::CapabilityDenied(format!(
                "{} requires capability bits {required:#x}",
                parsed.metadata.id
            )));
        }
        host.set_active_caps(granted_caps);
        if let Some(negotiate) = negotiate {
            match catch_unwind(AssertUnwindSafe(|| unsafe {
                negotiate(&host_api as *const OpHostApi, host_caps)
            })) {
                Ok(OP_OK) => {}
                Ok(OP_ERR_CAPABILITY) => {
                    return Err(LoadError::CapabilityDenied(format!(
                        "{} negotiation returned capability denied",
                        parsed.metadata.id
                    )));
                }
                Ok(status) => return Err(LoadError::NegotiateFailed(status)),
                Err(_) => return Err(LoadError::Panicked),
            }
        }
        let mut ctx = 0u64;
        if let Some(init) = init {
            match catch_unwind(AssertUnwindSafe(|| unsafe { init(&host_api, &mut ctx) })) {
                Ok(OP_OK) => {}
                Ok(OP_ERR_PANIC) => return Err(LoadError::Panicked),
                Ok(status) => return Err(LoadError::InitFailed(status)),
                Err(_) => return Err(LoadError::Panicked),
            }
        }
        Ok(Self {
            library: ManuallyDrop::new(library),
            api,
            process,
            shutdown,
            ctx,
            metadata: parsed.metadata,
            warnings: parsed.warnings,
            wanted_caps,
            granted_caps,
            abi_minor: plugin_minor,
            shutdown_done: false,
        })
    }

    pub fn api_ptr(&self) -> *const OpPluginApi {
        self.api
    }

    pub fn process(&mut self, request: &ProcessRequest) -> ProcessOutcome {
        let Some(process) = self.process else {
            return ProcessOutcome::error(OP_ERR_HOST, "plug-in has no process entry");
        };
        let request = OpProcessRequest {
            struct_size: std::mem::size_of::<OpProcessRequest>(),
            selector: request.selector,
            doc: request.doc,
            layer: request.layer,
            roi: request.roi,
            params: request.params,
        };
        let mut result = OpProcessResult::default();
        let call = catch_unwind(AssertUnwindSafe(|| unsafe {
            process(self.ctx, &request, &mut result)
        }));
        match call {
            Ok(status) => ProcessOutcome {
                status,
                flags: result.flags,
                message: result.message.as_lossy_string(),
            },
            Err(_) => ProcessOutcome::error(OP_ERR_PANIC, "plug-in panicked in process"),
        }
    }

    pub fn shutdown_now(&mut self) {
        if self.shutdown_done {
            return;
        }
        self.shutdown_done = true;
        if let Some(shutdown) = self.shutdown {
            let ctx = self.ctx;
            let _ = catch_unwind(AssertUnwindSafe(|| unsafe { shutdown(ctx) }));
        }
    }
}

impl Drop for LoadedPlugin {
    fn drop(&mut self) {
        self.shutdown_now();
        // ManuallyDrop keeps the library mapped: no dlclose for a Rust cdylib.
        let _ = &self.library;
    }
}

/// Adapts a dynamically loaded C-ABI plug-in to the shared `Plugin` trait.
pub struct CAbiAdapter {
    loaded: LoadedPlugin,
    kind: PluginKind,
}

impl CAbiAdapter {
    pub fn load(path: &Path, host: &mut HostState, host_caps: HostCaps) -> Result<Self, LoadError> {
        let loaded = LoadedPlugin::load(path, host, host_caps)?;
        let kind = PluginKind::from_caps(loaded.granted_caps);
        Ok(Self { loaded, kind })
    }

    pub fn loaded(&self) -> &LoadedPlugin {
        &self.loaded
    }

    pub fn loaded_mut(&mut self) -> &mut LoadedPlugin {
        &mut self.loaded
    }
}

impl Plugin for CAbiAdapter {
    fn metadata(&self) -> &PluginMetadata {
        &self.loaded.metadata
    }

    fn kind(&self) -> PluginKind {
        self.kind
    }

    fn granted_caps(&self) -> u64 {
        self.loaded.granted_caps
    }

    fn process(&mut self, request: &ProcessRequest) -> ProcessOutcome {
        self.loaded.process(request)
    }

    fn shutdown(&mut self) {
        self.loaded.shutdown_now();
    }
}

/// Convert a status code into the shared error code when it is known.
pub fn status_error_code(status: u32) -> Option<ErrorCode> {
    pictura_error::OpStatus::from_raw(status).code()
}
