//! Plug-in metadata and the 47-byte CS6 name limit.

use serde::{Deserialize, Serialize};

pub const NAME_MAX_BYTES: usize = 47;
pub const DEFAULT_CATEGORY: &str = "Kooka Pictura Plugins";

#[derive(Clone, Debug, PartialEq, Eq, Serialize, Deserialize)]
pub struct PluginMetadata {
    pub id: String,
    pub name: String,
    pub category: String,
    pub version: String,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct ParsedMetadata {
    pub metadata: PluginMetadata,
    pub warnings: Vec<String>,
}

pub fn truncate_name(name: &str) -> (String, bool) {
    if name.len() <= NAME_MAX_BYTES {
        return (name.to_owned(), false);
    }
    let mut end = 0;
    for (index, ch) in name.char_indices() {
        let next = index + ch.len_utf8();
        if next > NAME_MAX_BYTES {
            break;
        }
        end = next;
    }
    (name[..end].to_owned(), true)
}

impl PluginMetadata {
    pub fn parse(
        id: &str,
        name: &str,
        category: &str,
        version: &str,
    ) -> Result<ParsedMetadata, String> {
        if id.is_empty()
            || id.len() > 256
            || id.contains('\0')
            || id.chars().any(char::is_whitespace)
        {
            return Err(format!("invalid plug-in id {id:?}"));
        }
        if name.is_empty() || name.contains('\0') {
            return Err(format!("invalid plug-in name for {id}"));
        }
        let (shown_name, truncated) = truncate_name(name);
        let mut warnings = Vec::new();
        if truncated {
            warnings.push(format!(
                "{id}: plug-in name is {} bytes; truncated to {NAME_MAX_BYTES} bytes for menus",
                name.len()
            ));
        }
        let category = if category.trim().is_empty() {
            DEFAULT_CATEGORY.to_owned()
        } else {
            category.to_owned()
        };
        let version = if version.trim().is_empty() {
            "0.0.0".to_owned()
        } else {
            version.to_owned()
        };
        Ok(ParsedMetadata {
            metadata: Self {
                id: id.to_owned(),
                name: shown_name,
                category,
                version,
            },
            warnings,
        })
    }

    /// File-format extension used by the Open/Save type list. The ABI has no
    /// dedicated field yet, so the last reverse-DNS id segment is the stable
    /// fallback.
    pub fn format_extension(&self) -> String {
        let tail = self.id.rsplit('.').next().unwrap_or(&self.id);
        if !tail.is_empty() && tail.chars().all(|c| c.is_ascii_alphanumeric()) {
            tail.to_ascii_lowercase()
        } else {
            "plugin".to_owned()
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn truncation_respects_utf8_boundaries() {
        let (name, truncated) = truncate_name("ééééééééééééééééééééééééé");
        assert!(truncated);
        assert!(name.len() <= NAME_MAX_BYTES);
        assert!(name.chars().all(|c| c == 'é'));
        assert!(!truncate_name("Short").1);
    }
}
