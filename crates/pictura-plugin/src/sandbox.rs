//! Capability enforcement for the in-process plug-in sandbox.

use crate::abi::*;

/// The capability set the host is willing to grant. Network and filesystem
/// access are denied unless explicitly enabled.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HostCaps(u64);

impl Default for HostCaps {
    fn default() -> Self {
        Self(OP_CAP_ALL & !(OP_CAP_NETWORK | OP_CAP_FILESYSTEM))
    }
}

impl HostCaps {
    pub const fn new(bits: u64) -> Self {
        Self(bits)
    }

    pub const fn all() -> Self {
        Self(OP_CAP_ALL)
    }

    pub const fn raw(self) -> u64 {
        self.0
    }

    pub const fn contains(self, capability: u64) -> bool {
        self.0 & capability == capability
    }

    pub const fn intersect(self, wanted: u64) -> u64 {
        self.0 & wanted
    }

    pub fn deny_network(self) -> Self {
        Self(self.0 & !OP_CAP_NETWORK)
    }
}

/// Check a call against the granted capability bits.
pub fn check(granted: u64, required: u64) -> Result<(), u32> {
    if granted & required == required {
        Ok(())
    } else {
        Err(OP_ERR_CAPABILITY)
    }
}

pub fn capability_names(caps: u64) -> Vec<String> {
    let mut names = Vec::new();
    let entries = [
        (OP_CAP_FILTER, "Filter"),
        (OP_CAP_IMPORT, "Import"),
        (OP_CAP_EXPORT, "Export"),
        (OP_CAP_FORMAT_READ, "Format Read"),
        (OP_CAP_FORMAT_WRITE, "Format Write"),
        (OP_CAP_AUTOMATION, "Automation"),
        (OP_CAP_PIXEL_READ, "Pixel Read"),
        (OP_CAP_PIXEL_WRITE, "Pixel Write"),
        (OP_CAP_DOC_MUTATE, "Document Mutate"),
        (OP_CAP_FILESYSTEM, "Filesystem"),
        (OP_CAP_NETWORK, "Network"),
    ];
    for (bit, name) in entries {
        if caps & bit != 0 {
            names.push(name.to_owned());
        }
    }
    names
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn default_caps_deny_network_and_filesystem() {
        let caps = HostCaps::default();
        assert!(caps.contains(OP_CAP_FILTER));
        assert!(!caps.contains(OP_CAP_NETWORK));
        assert!(!caps.contains(OP_CAP_FILESYSTEM));
        assert_eq!(check(caps.raw(), OP_CAP_FILTER), Ok(()));
        assert_eq!(check(caps.raw(), OP_CAP_NETWORK), Err(OP_ERR_CAPABILITY));
    }
}
