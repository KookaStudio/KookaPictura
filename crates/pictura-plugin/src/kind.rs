//! Plug-in kind taxonomy and capability derivation.

use crate::abi::*;
use serde::{Deserialize, Serialize};

#[derive(Clone, Copy, Debug, Eq, PartialEq, Hash, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum PluginKind {
    Filter,
    Import,
    Export,
    Format,
    Automation,
    Extension,
    General,
    ColorPicker,
    Parser,
    Selection,
}

impl PluginKind {
    pub const ALL: &'static [Self] = &[
        Self::Filter,
        Self::Import,
        Self::Export,
        Self::Format,
        Self::Automation,
        Self::Extension,
        Self::General,
        Self::ColorPicker,
        Self::Parser,
        Self::Selection,
    ];

    pub fn label(self) -> &'static str {
        match self {
            Self::Filter => "Filter",
            Self::Import => "Import",
            Self::Export => "Export",
            Self::Format => "Format",
            Self::Automation => "Automation",
            Self::Extension => "Extension",
            Self::General => "General",
            Self::ColorPicker => "Color Picker",
            Self::Parser => "Parser",
            Self::Selection => "Selection",
        }
    }

    /// The capability bits that identify this kind. Filter also needs pixel
    /// access in practice, but only `OP_CAP_FILTER` is required to classify it.
    pub fn capability(self) -> u64 {
        match self {
            Self::Filter => OP_CAP_FILTER,
            Self::Import => OP_CAP_IMPORT,
            Self::Export => OP_CAP_EXPORT,
            Self::Format => OP_CAP_FORMAT_READ | OP_CAP_FORMAT_WRITE,
            Self::Automation => OP_CAP_AUTOMATION,
            Self::Extension => OP_CAP_DOC_MUTATE,
            Self::General | Self::ColorPicker | Self::Parser | Self::Selection => 0,
        }
    }

    pub fn from_caps(caps: u64) -> Self {
        if caps & OP_CAP_FILTER != 0 {
            Self::Filter
        } else if caps & OP_CAP_IMPORT != 0 {
            Self::Import
        } else if caps & OP_CAP_EXPORT != 0 {
            Self::Export
        } else if caps & (OP_CAP_FORMAT_READ | OP_CAP_FORMAT_WRITE) != 0 {
            Self::Format
        } else if caps & OP_CAP_AUTOMATION != 0 {
            Self::Automation
        } else if caps & OP_CAP_DOC_MUTATE != 0 {
            Self::Extension
        } else {
            Self::General
        }
    }

    pub fn required_capabilities(self) -> u64 {
        self.capability()
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn kinds_derive_from_capabilities() {
        assert_eq!(PluginKind::from_caps(OP_CAP_FILTER), PluginKind::Filter);
        assert_eq!(PluginKind::from_caps(OP_CAP_IMPORT), PluginKind::Import);
        assert_eq!(PluginKind::from_caps(OP_CAP_EXPORT), PluginKind::Export);
        assert_eq!(
            PluginKind::from_caps(OP_CAP_FORMAT_READ | OP_CAP_FORMAT_WRITE),
            PluginKind::Format
        );
        assert_eq!(
            PluginKind::from_caps(OP_CAP_AUTOMATION),
            PluginKind::Automation
        );
        assert_eq!(
            PluginKind::from_caps(OP_CAP_DOC_MUTATE),
            PluginKind::Extension
        );
        assert_eq!(PluginKind::from_caps(0), PluginKind::General);
    }
}
