//! Directory scan for native plug-ins.

use std::collections::HashSet;
use std::fs;
use std::path::{Path, PathBuf};

pub const ADOBE_UNSUPPORTED_MESSAGE: &str =
    "unsupported format (Adobe binary compatibility is a non-goal)";

#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Candidate {
    Library(PathBuf),
    AdobeBinary(PathBuf),
}

impl Candidate {
    pub fn path(&self) -> &Path {
        match self {
            Self::Library(path) | Self::AdobeBinary(path) => path,
        }
    }
}

/// Scans the roots in order, recursively. Entries (files or directories)
/// whose name begins with `~` are not entered or read.
pub fn discover(roots: &[PathBuf]) -> Vec<Candidate> {
    let mut candidates = Vec::new();
    let mut visited_dirs = HashSet::new();
    for root in roots {
        if root.as_os_str().is_empty() {
            continue;
        }
        if suppressed(root) {
            continue;
        }
        scan_dir(root, &mut candidates, &mut visited_dirs);
    }
    candidates
}

fn suppressed(path: &Path) -> bool {
    path.file_name()
        .map(|name| name.to_string_lossy().starts_with('~'))
        .unwrap_or(false)
}

fn scan_dir(dir: &Path, out: &mut Vec<Candidate>, visited: &mut HashSet<PathBuf>) {
    let Ok(metadata) = fs::metadata(dir) else {
        return;
    };
    if !metadata.is_dir() {
        return;
    }
    let canonical = fs::canonicalize(dir).unwrap_or_else(|_| dir.to_path_buf());
    if !visited.insert(canonical) {
        return;
    }
    let Ok(read) = fs::read_dir(dir) else {
        return;
    };
    let mut entries: Vec<_> = read.filter_map(Result::ok).collect();
    entries.sort_by_key(|entry| entry.file_name());
    for entry in entries {
        let path = entry.path();
        if suppressed(&path) {
            continue;
        }
        let Ok(link_meta) = fs::symlink_metadata(&path) else {
            continue;
        };
        let target_meta = if link_meta.file_type().is_symlink() {
            match fs::metadata(&path) {
                Ok(meta) => meta,
                Err(_) => continue,
            }
        } else {
            link_meta
        };
        if target_meta.is_dir() {
            scan_dir(&path, out, visited);
        } else if target_meta.is_file() {
            if is_adobe_binary(&path) {
                out.push(Candidate::AdobeBinary(path));
            } else if is_library(&path) {
                out.push(Candidate::Library(path));
            }
        }
    }
}

fn is_adobe_binary(path: &Path) -> bool {
    let Some(ext) = path.extension().and_then(|ext| ext.to_str()) else {
        return false;
    };
    let ext = ext.to_ascii_lowercase();
    ext.len() == 3 && ext.starts_with("8b")
}

fn is_library(path: &Path) -> bool {
    let Some(ext) = path.extension().and_then(|ext| ext.to_str()) else {
        return false;
    };
    let ext = ext.to_ascii_lowercase();
    let suffix = std::env::consts::DLL_SUFFIX.trim_start_matches('.');
    ext == suffix || matches!(ext.as_str(), "so" | "dylib" | "dll")
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::sync::atomic::{AtomicU64, Ordering};

    fn temp_dir(name: &str) -> PathBuf {
        static NEXT: AtomicU64 = AtomicU64::new(0);
        let path = std::env::temp_dir().join(format!(
            "pictura-plugin-discovery-{}-{}-{}",
            std::process::id(),
            name,
            NEXT.fetch_add(1, Ordering::Relaxed)
        ));
        fs::create_dir_all(&path).unwrap();
        path
    }

    #[test]
    fn suppresses_tilde_entries_and_recurses() {
        let root = temp_dir("root");
        let folder = root.join("sub");
        fs::create_dir(&folder).unwrap();
        fs::write(root.join("a.so"), b"x").unwrap();
        fs::write(root.join("~skip.so"), b"x").unwrap();
        let skipped_dir = root.join("~folder");
        fs::create_dir(&skipped_dir).unwrap();
        fs::write(skipped_dir.join("inside.so"), b"x").unwrap();
        fs::write(folder.join("b.so"), b"x").unwrap();
        let found = discover(std::slice::from_ref(&root));
        let names: Vec<String> = found
            .iter()
            .map(|c| c.path().file_name().unwrap().to_string_lossy().into_owned())
            .collect();
        assert_eq!(names, vec!["a.so".to_owned(), "b.so".to_owned()]);
        let _ = fs::remove_dir_all(root);
    }
}
