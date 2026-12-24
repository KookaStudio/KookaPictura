use super::OutputDirectory;
use std::fs;
use std::io::Write;
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicU64, Ordering};

static NEXT: AtomicU64 = AtomicU64::new(0);

struct Tree(PathBuf);

impl Tree {
    fn new() -> Self {
        let root = std::env::temp_dir().join(format!(
            "pictura-ip-dir-{}-{}",
            std::process::id(),
            NEXT.fetch_add(1, Ordering::Relaxed)
        ));
        fs::create_dir(&root).unwrap();
        Self(root)
    }
}

impl Drop for Tree {
    fn drop(&mut self) {
        let _ = fs::remove_dir_all(&self.0);
    }
}

#[cfg(unix)]
#[test]
fn output_directory_refuses_symlink_or_nondirectory() {
    let root = Tree::new();
    let outside = root.0.join("outside");
    fs::create_dir(&outside).unwrap();
    std::os::unix::fs::symlink(&outside, root.0.join("JPEG")).unwrap();
    assert!(OutputDirectory::open(&root.0, "JPEG").is_err());
    assert_eq!(fs::read_dir(&outside).unwrap().count(), 0);
    fs::write(root.0.join("PSD"), b"not directory").unwrap();
    assert!(OutputDirectory::open(&root.0, "PSD").is_err());
    assert!(OutputDirectory::open(&root.0, "TIFF").is_ok());
    assert!(root.0.join("TIFF").is_dir());
}

#[cfg(unix)]
#[test]
fn replacing_child_with_symlink_does_not_redirect_pinned_writes() {
    let root = Tree::new();
    let outside = root.0.join("outside");
    let moved = root.0.join("moved");
    fs::create_dir(&outside).unwrap();
    let pinned = OutputDirectory::open(&root.0, "JPEG").unwrap();
    let mut staged = pinned.stage().unwrap();
    staged.file().write_all(b"result").unwrap();

    fs::rename(root.0.join("JPEG"), &moved).unwrap();
    std::os::unix::fs::symlink(&outside, root.0.join("JPEG")).unwrap();

    let error = staged.publish(Path::new("output.jpg")).unwrap_err();
    assert!(error.to_string().contains("output folder changed"));
    drop(staged);
    assert_eq!(fs::read_dir(&outside).unwrap().count(), 0);
    assert_eq!(fs::read_dir(&moved).unwrap().count(), 0);
}

#[cfg(unix)]
#[test]
fn replaced_staging_file_is_refused() {
    let root = Tree::new();
    let pinned = OutputDirectory::open(&root.0, "JPEG").unwrap();
    let mut staged = pinned.stage().unwrap();
    staged.file().write_all(b"result").unwrap();
    let folder = root.0.join("JPEG");
    let workspace = fs::read_dir(&folder)
        .unwrap()
        .next()
        .unwrap()
        .unwrap()
        .path();
    let encoded = workspace.join("output");
    fs::remove_file(&encoded).unwrap();
    let replacement = root.0.join("replacement.jpg");
    fs::write(&replacement, b"replacement").unwrap();
    std::os::unix::fs::symlink(&replacement, encoded).unwrap();

    let error = staged.publish(Path::new("output.jpg")).unwrap_err();
    assert!(error.to_string().contains("staged file changed"));
    drop(staged);
    assert_eq!(fs::read(&replacement).unwrap(), b"replacement");
    assert_eq!(fs::read_dir(&folder).unwrap().count(), 0);
}

#[cfg(windows)]
#[test]
fn opened_output_directory_blocks_replacement() {
    let root = Tree::new();
    let pinned = OutputDirectory::open(&root.0, "JPEG").unwrap();
    let mut temp = pinned.stage().unwrap();
    temp.file().write_all(b"result").unwrap();
    assert!(fs::rename(root.0.join("JPEG"), root.0.join("moved")).is_err());
    temp.publish(Path::new("output.jpg")).unwrap();
    drop(temp);
    assert_eq!(fs::read(root.0.join("JPEG/output.jpg")).unwrap(), b"result");
    assert_eq!(fs::read_dir(root.0.join("JPEG")).unwrap().count(), 1);
}

#[cfg(windows)]
#[test]
fn opened_staging_handle_blocks_replacement() {
    let root = Tree::new();
    let pinned = OutputDirectory::open(&root.0, "JPEG").unwrap();
    let mut temp = pinned.stage().unwrap();
    temp.file().write_all(b"result").unwrap();
    let folder = root.0.join("JPEG");
    let encoded = fs::read_dir(&folder)
        .unwrap()
        .next()
        .unwrap()
        .unwrap()
        .path();
    assert!(fs::remove_file(encoded).is_err());
    let published = temp.publish(Path::new("output.jpg")).unwrap();
    drop(temp);
    assert_eq!(fs::read(published).unwrap(), b"result");
    assert_eq!(fs::read_dir(&folder).unwrap().count(), 1);
}
