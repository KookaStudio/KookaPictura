use super::{publish_no_clobber, publish_unique};
use std::fs;
use std::sync::atomic::{AtomicU64, Ordering};

static NEXT: AtomicU64 = AtomicU64::new(0);

struct Tree(std::path::PathBuf);
impl Tree {
    fn new() -> Self {
        let path = std::env::temp_dir().join(format!("pictura-ip-publish-{}-{}", std::process::id(), NEXT.fetch_add(1, Ordering::Relaxed)));
        fs::create_dir(&path).unwrap();
        Self(path)
    }
}
impl Drop for Tree {
    fn drop(&mut self) { let _ = fs::remove_dir_all(&self.0); }
}

#[test]
fn publication_exposes_complete_output_and_retains_caller_owned_temporary() {
    let tree = Tree::new();
    let temp = tree.0.join("temp");
    let destination = tree.0.join("out.jpg");
    fs::write(&temp, b"complete output").unwrap();
    publish_no_clobber(&temp, &destination).unwrap();
    assert_eq!(fs::read(destination).unwrap(), b"complete output");
    assert_eq!(fs::read(temp).unwrap(), b"complete output");
}

#[test]
fn intervening_destination_is_never_overwritten() {
    let tree = Tree::new();
    let temp = tree.0.join("temp");
    let destination = tree.0.join("out.jpg");
    fs::write(&temp, b"new output").unwrap();
    assert!(!destination.exists());
    fs::write(&destination, b"intervening writer").unwrap();
    assert_eq!(publish_no_clobber(&temp, &destination).unwrap_err().kind(), std::io::ErrorKind::AlreadyExists);
    assert_eq!(fs::read(destination).unwrap(), b"intervening writer");
    assert_eq!(fs::read(temp).unwrap(), b"new output");
}

#[test]
fn unique_publication_preserves_intervening_files() {
    let tree = Tree::new();
    let temp = tree.0.join("temp");
    let destination = tree.0.join("photo.jpg");
    fs::write(&temp, b"complete").unwrap();
    fs::write(&destination, b"original").unwrap();
    fs::write(tree.0.join("photo 2.jpg"), b"intervening").unwrap();
    let written = publish_unique(&temp, &destination, &std::sync::atomic::AtomicBool::new(false)).unwrap();
    assert_eq!(written, tree.0.join("photo 3.jpg"));
    assert_eq!(fs::read(destination).unwrap(), b"original");
    assert_eq!(fs::read(tree.0.join("photo 2.jpg")).unwrap(), b"intervening");
    assert_eq!(fs::read(written).unwrap(), b"complete");
}
