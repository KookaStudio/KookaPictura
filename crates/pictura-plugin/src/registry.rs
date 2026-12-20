//! Registry data, menu models and About data.

use serde::{Deserialize, Serialize};

use crate::kind::PluginKind;
use crate::loader::CAbiAdapter;
use crate::sandbox::capability_names;

pub const DEFAULT_FILTER_MENU_LIMIT: usize = 64;

#[derive(Clone, Debug, PartialEq, Eq, Serialize, Deserialize)]
pub struct PluginRegistration {
    pub id: String,
    pub kind: PluginKind,
    pub name: String,
    pub category: String,
    pub version: String,
    pub wanted_caps: u64,
    pub granted_caps: u64,
    pub capabilities: Vec<String>,
    pub source_path: String,
    pub enabled: bool,
    pub warnings: Vec<String>,
    pub format_extension: Option<String>,
}

#[derive(Clone, Debug, PartialEq, Eq, Serialize, Deserialize)]
pub struct PluginErrorRecord {
    pub plugin_id: Option<String>,
    pub source_path: Option<String>,
    pub message: String,
}

#[derive(Clone, Debug, PartialEq, Eq, Serialize, Deserialize)]
pub struct MenuEntry {
    pub plugin_id: String,
    pub label: String,
    pub path: Vec<String>,
}

#[derive(Clone, Debug, PartialEq, Eq, Serialize, Deserialize)]
pub struct FormatEntry {
    pub plugin_id: String,
    pub name: String,
    pub extension: String,
    pub label: String,
}

#[derive(Clone, Debug, Default, PartialEq, Eq, Serialize, Deserialize)]
pub struct MenuModels {
    pub filter: Vec<MenuEntry>,
    pub import: Vec<MenuEntry>,
    pub export: Vec<MenuEntry>,
    pub formats: Vec<FormatEntry>,
}

#[derive(Clone, Debug, PartialEq, Eq, Serialize, Deserialize)]
pub struct PluginSnapshot {
    pub plugins: Vec<PluginRegistration>,
    pub errors: Vec<PluginErrorRecord>,
    pub warnings: Vec<String>,
    pub menus: MenuModels,
}

#[derive(Clone, Debug, PartialEq, Eq, Serialize, Deserialize)]
pub struct AboutPlugin {
    pub id: String,
    pub name: String,
    pub version: String,
    pub category: String,
    pub capabilities: Vec<String>,
    pub wanted_caps: u64,
    pub granted_caps: u64,
    pub source_path: String,
    pub enabled: bool,
}

pub(crate) struct PluginRecord {
    pub(crate) registration: PluginRegistration,
    pub(crate) adapter: CAbiAdapter,
}

pub struct PluginRegistry {
    pub(crate) records: Vec<PluginRecord>,
}

impl Default for PluginRegistry {
    fn default() -> Self {
        Self::new()
    }
}

impl PluginRegistry {
    pub fn new() -> Self {
        Self {
            records: Vec::new(),
        }
    }

    pub(crate) fn clear(&mut self) {
        self.records.clear();
    }

    pub fn len(&self) -> usize {
        self.records.len()
    }

    pub fn is_empty(&self) -> bool {
        self.records.is_empty()
    }

    pub fn contains(&self, id: &str) -> bool {
        self.records
            .iter()
            .any(|record| record.registration.id == id)
    }

    pub(crate) fn push(&mut self, record: PluginRecord) {
        self.records.push(record);
    }

    pub(crate) fn get(&self, id: &str) -> Option<&PluginRecord> {
        self.records
            .iter()
            .find(|record| record.registration.id == id)
    }

    pub(crate) fn get_mut(&mut self, id: &str) -> Option<&mut PluginRecord> {
        self.records
            .iter_mut()
            .find(|record| record.registration.id == id)
    }

    pub fn registrations(&self) -> Vec<PluginRegistration> {
        self.records
            .iter()
            .map(|record| record.registration.clone())
            .collect()
    }
}

pub fn build_menu_models(plugins: &[PluginRegistration], filter_limit: usize) -> MenuModels {
    let mut models = MenuModels::default();
    let mut filter_index = 0usize;
    for plugin in plugins.iter().filter(|plugin| plugin.enabled) {
        match plugin.kind {
            PluginKind::Filter => {
                let path = if filter_index < filter_limit {
                    vec![
                        "Filter".to_owned(),
                        plugin.category.clone(),
                        plugin.name.clone(),
                    ]
                } else {
                    vec!["Filter".to_owned(), "Other".to_owned(), plugin.name.clone()]
                };
                filter_index += 1;
                models.filter.push(MenuEntry {
                    plugin_id: plugin.id.clone(),
                    label: plugin.name.clone(),
                    path,
                });
            }
            PluginKind::Import => models.import.push(MenuEntry {
                plugin_id: plugin.id.clone(),
                label: plugin.name.clone(),
                path: vec!["File".to_owned(), "Import".to_owned(), plugin.name.clone()],
            }),
            PluginKind::Export => models.export.push(MenuEntry {
                plugin_id: plugin.id.clone(),
                label: plugin.name.clone(),
                path: vec!["File".to_owned(), "Export".to_owned(), plugin.name.clone()],
            }),
            PluginKind::Format => {
                let extension = plugin
                    .format_extension
                    .clone()
                    .unwrap_or_else(|| "plugin".to_owned());
                let label = format!("{} (*.{})", plugin.name, extension);
                models.formats.push(FormatEntry {
                    plugin_id: plugin.id.clone(),
                    name: plugin.name.clone(),
                    extension,
                    label,
                });
            }
            _ => {}
        }
    }
    models
}

pub fn registration_capabilities(granted_caps: u64) -> Vec<String> {
    capability_names(granted_caps)
}
