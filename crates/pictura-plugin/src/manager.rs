//! Plug-in manager: loading, enable/disable state, errors, About data and
//! dispatch.

use std::collections::BTreeSet;
use std::fmt;
use std::path::Path;

use crate::abi::*;
use crate::discovery::{self, Candidate, ADOBE_UNSUPPORTED_MESSAGE};
use crate::dispatch::{self, DispatchOutcome, SelectorRoute};
use crate::host_api::HostState;
use crate::kind::PluginKind;
use crate::loader::{CAbiAdapter, LoadError, Plugin};
use crate::registry::{
    build_menu_models, registration_capabilities, AboutPlugin, MenuModels, PluginErrorRecord,
    PluginRecord, PluginRegistration, PluginRegistry, PluginSnapshot, DEFAULT_FILTER_MENU_LIMIT,
};
use crate::sandbox::HostCaps;

#[derive(Clone, Debug, PartialEq, Eq)]
pub enum DispatchError {
    NotFound(String),
    Disabled(String),
    CapabilityDenied(DispatchOutcome),
    Panic(DispatchOutcome),
    Failed(DispatchOutcome),
}

impl DispatchError {
    pub fn status(&self) -> u32 {
        match self {
            Self::NotFound(_) | Self::Disabled(_) => OP_ERR_INVALID_ARG,
            Self::CapabilityDenied(outcome) | Self::Panic(outcome) | Self::Failed(outcome) => {
                outcome.status
            }
        }
    }

    pub fn outcome(&self) -> Option<&DispatchOutcome> {
        match self {
            Self::NotFound(_) | Self::Disabled(_) => None,
            Self::CapabilityDenied(outcome) | Self::Panic(outcome) | Self::Failed(outcome) => {
                Some(outcome)
            }
        }
    }
}

impl fmt::Display for DispatchError {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            Self::NotFound(id) => write!(f, "plug-in {id} is not loaded"),
            Self::Disabled(id) => write!(f, "plug-in {id} is disabled"),
            Self::CapabilityDenied(outcome) => {
                write!(f, "capability denied ({})", outcome.status)
            }
            Self::Panic(outcome) => write!(f, "plug-in panicked ({})", outcome.status),
            Self::Failed(outcome) => write!(f, "plug-in failed ({})", outcome.status),
        }
    }
}

impl std::error::Error for DispatchError {}

pub struct PluginManager {
    host: Box<HostState>,
    host_caps: HostCaps,
    registry: PluginRegistry,
    errors: Vec<PluginErrorRecord>,
    warnings: Vec<String>,
    disabled: BTreeSet<String>,
}

impl PluginManager {
    pub fn new(host_caps: HostCaps) -> Self {
        Self {
            host: Box::new(HostState::new(host_caps)),
            host_caps,
            registry: PluginRegistry::new(),
            errors: Vec::new(),
            warnings: Vec::new(),
            disabled: BTreeSet::new(),
        }
    }

    pub fn host(&self) -> &HostState {
        &self.host
    }

    pub fn host_mut(&mut self) -> &mut HostState {
        &mut self.host
    }

    pub fn host_caps(&self) -> HostCaps {
        self.host_caps
    }

    pub fn errors(&self) -> &[PluginErrorRecord] {
        &self.errors
    }

    pub fn warnings(&self) -> &[String] {
        &self.warnings
    }

    pub fn plugins(&self) -> Vec<PluginRegistration> {
        self.registry.registrations()
    }

    pub fn load_directories(
        &mut self,
        base: Option<&Path>,
        additional: Option<&Path>,
        disabled: &BTreeSet<String>,
    ) {
        self.registry.clear();
        self.errors.clear();
        self.warnings.clear();
        self.disabled = disabled.clone();
        self.host.clear_logs();
        let mut roots = Vec::new();
        if let Some(base) = base {
            roots.push(base.to_path_buf());
        }
        if let Some(additional) = additional {
            if !additional.as_os_str().is_empty()
                && roots.first().map(|root| root.as_path()) != Some(additional)
            {
                roots.push(additional.to_path_buf());
            }
        }
        let candidates = discovery::discover(&roots);
        for candidate in candidates {
            match candidate {
                Candidate::AdobeBinary(path) => {
                    self.errors.push(PluginErrorRecord {
                        plugin_id: None,
                        source_path: Some(path.display().to_string()),
                        message: ADOBE_UNSUPPORTED_MESSAGE.to_owned(),
                    });
                }
                Candidate::Library(path) => self.load_library(&path),
            }
        }
    }

    fn load_library(&mut self, path: &Path) {
        let host_caps = self.host_caps;
        let loaded = {
            let api = self.host.host_api();
            CAbiAdapter::load(path, &api, host_caps.raw())
        };
        let mut adapter = match loaded {
            Ok(adapter) => adapter,
            Err(LoadError::NotPlugin) => {
                log::debug!("skipping non-plug-in binary {}", path.display());
                return;
            }
            Err(error) => {
                self.errors.push(PluginErrorRecord {
                    plugin_id: None,
                    source_path: Some(path.display().to_string()),
                    message: error.to_string(),
                });
                return;
            }
        };
        let metadata = adapter.metadata().clone();
        if self.registry.contains(&metadata.id) {
            self.errors.push(PluginErrorRecord {
                plugin_id: Some(metadata.id.clone()),
                source_path: Some(path.display().to_string()),
                message: format!("duplicate plug-in id {}; later copy skipped", metadata.id),
            });
            adapter.shutdown();
            return;
        }
        let kind = adapter.kind();
        let loaded = adapter.loaded();
        let wanted_caps = loaded.wanted_caps;
        let granted_caps = loaded.granted_caps;
        let warnings = loaded.warnings.clone();
        let format_extension = (kind == PluginKind::Format).then(|| metadata.format_extension());
        let enabled = !self.disabled.contains(&metadata.id);
        for warning in &warnings {
            self.warnings.push(warning.clone());
        }
        let registration = PluginRegistration {
            id: metadata.id,
            kind,
            name: metadata.name,
            category: metadata.category,
            version: metadata.version,
            wanted_caps,
            granted_caps,
            capabilities: registration_capabilities(granted_caps),
            source_path: path.display().to_string(),
            enabled,
            warnings,
            format_extension,
        };
        self.registry.push(PluginRecord {
            registration,
            adapter,
        });
    }

    pub fn set_enabled(&mut self, id: &str, enabled: bool) -> bool {
        let Some(record) = self.registry.get_mut(id) else {
            return false;
        };
        record.registration.enabled = enabled;
        if enabled {
            self.disabled.remove(id);
        } else {
            self.disabled.insert(id.to_owned());
        }
        true
    }

    pub fn snapshot(&self) -> PluginSnapshot {
        self.snapshot_with_limit(DEFAULT_FILTER_MENU_LIMIT)
    }

    pub fn snapshot_with_limit(&self, filter_limit: usize) -> PluginSnapshot {
        let plugins = self.registry.registrations();
        let menus = build_menu_models(&plugins, filter_limit);
        PluginSnapshot {
            plugins,
            errors: self.errors.clone(),
            warnings: self.warnings.clone(),
            menus,
        }
    }

    pub fn menu_models(&self) -> MenuModels {
        build_menu_models(&self.registry.registrations(), DEFAULT_FILTER_MENU_LIMIT)
    }

    pub fn menu_models_with_limit(&self, filter_limit: usize) -> MenuModels {
        build_menu_models(&self.registry.registrations(), filter_limit)
    }

    pub fn about(&self, id: &str) -> Option<AboutPlugin> {
        let record = self.registry.get(id)?;
        let registration = &record.registration;
        Some(AboutPlugin {
            id: registration.id.clone(),
            name: registration.name.clone(),
            version: registration.version.clone(),
            category: registration.category.clone(),
            capabilities: registration.capabilities.clone(),
            wanted_caps: registration.wanted_caps,
            granted_caps: registration.granted_caps,
            source_path: registration.source_path.clone(),
            enabled: registration.enabled,
        })
    }

    pub fn dispatch_filter(
        &mut self,
        id: &str,
        doc: u64,
        layer: u64,
        roi: OpRect,
    ) -> Result<DispatchOutcome, DispatchError> {
        self.dispatch(id, SelectorRoute::Filter, doc, layer, roi)
    }

    pub fn dispatch(
        &mut self,
        id: &str,
        route: SelectorRoute,
        doc: u64,
        layer: u64,
        roi: OpRect,
    ) -> Result<DispatchOutcome, DispatchError> {
        let Some(record) = self.registry.get(id) else {
            return Err(DispatchError::NotFound(id.to_owned()));
        };
        if !record.registration.enabled {
            return Err(DispatchError::Disabled(id.to_owned()));
        }
        let source_path = record.registration.source_path.clone();
        let granted_caps = record.registration.granted_caps;
        self.host.set_active_caps(granted_caps);
        let outcome = {
            let record = self.registry.get_mut(id).expect("checked above");
            dispatch::dispatch_route(
                &mut record.adapter,
                route,
                doc,
                layer,
                roi,
                std::ptr::null_mut(),
            )
        };
        self.host.set_active_caps(self.host_caps.raw());
        if outcome.status == OP_ERR_PANIC {
            if let Some(record) = self.registry.get_mut(id) {
                record.registration.enabled = false;
            }
            self.disabled.insert(id.to_owned());
            self.errors.push(PluginErrorRecord {
                plugin_id: Some(id.to_owned()),
                source_path: Some(source_path),
                message: "plug-in panicked in process; disabled".to_owned(),
            });
            return Err(DispatchError::Panic(outcome));
        }
        if outcome.status == OP_ERR_CAPABILITY {
            return Err(DispatchError::CapabilityDenied(outcome));
        }
        if !outcome.is_ok() {
            return Err(DispatchError::Failed(outcome));
        }
        Ok(outcome)
    }

    pub fn dispatch_about(
        &mut self,
        id: &str,
        doc: u64,
        layer: u64,
    ) -> Result<DispatchOutcome, DispatchError> {
        let Some(record) = self.registry.get(id) else {
            return Err(DispatchError::NotFound(id.to_owned()));
        };
        if !record.registration.enabled {
            return Err(DispatchError::Disabled(id.to_owned()));
        }
        let source_path = record.registration.source_path.clone();
        let granted_caps = record.registration.granted_caps;
        self.host.set_active_caps(granted_caps);
        let outcome = {
            let record = self.registry.get_mut(id).expect("checked above");
            dispatch::dispatch_about(&mut record.adapter, doc, layer)
        };
        self.host.set_active_caps(self.host_caps.raw());
        if outcome.status == OP_ERR_PANIC {
            if let Some(record) = self.registry.get_mut(id) {
                record.registration.enabled = false;
            }
            self.disabled.insert(id.to_owned());
            self.errors.push(PluginErrorRecord {
                plugin_id: Some(id.to_owned()),
                source_path: Some(source_path),
                message: "plug-in panicked in process; disabled".to_owned(),
            });
            return Err(DispatchError::Panic(outcome));
        }
        if outcome.status == OP_ERR_CAPABILITY {
            return Err(DispatchError::CapabilityDenied(outcome));
        }
        if !outcome.is_ok() {
            return Err(DispatchError::Failed(outcome));
        }
        Ok(outcome)
    }

    pub fn take_logs(&mut self) -> Vec<String> {
        self.host.take_logs()
    }
}
