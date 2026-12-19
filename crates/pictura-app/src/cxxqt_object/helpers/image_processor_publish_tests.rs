use super::{publish_unique, StagedFile};
use crate::cxxqt_object::helpers::image_processor_directory::OutputDirectory;
use std::fs;
use std::io::{self, Write};
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicBool, AtomicU64, Ordering};

static NEXT: AtomicU64 = AtomicU64::new(0);

struct Tree(PathBuf);

impl Tree {
    fn new() -> Self {
        let path = std::env::temp_dir().join(format!(
            "pictura-ip-publish-{}-{}",
            std::process::id(),
            NEXT.fetch_add(1, Ordering::Relaxed)
        ));
        fs::create_dir(&path).unwrap();
        Self(path)
    }
}

impl Drop for Tree {
    fn drop(&mut self) {
        let _ = fs::remove_dir_all(&self.0);
    }
}

fn stage<'a>(directory: &'a OutputDirectory, bytes: &[u8]) -> StagedFile<'a> {
    let mut temp = directory.stage().unwrap();
    temp.file().write_all(bytes).unwrap();
    temp
}

#[test]
fn publication_exposes_complete_output_and_cleans_staging() {
    let tree = Tree::new();
    let directory = OutputDirectory::open_existing(&tree.0).unwrap();
    let mut temp = stage(&directory, b"complete output");
    let destination = temp.publish(Path::new("out.jpg")).unwrap();
    drop(temp);
    assert_eq!(fs::read(destination).unwrap(), b"complete output");
    assert_eq!(fs::read_dir(&tree.0).unwrap().count(), 1);
}

#[test]
fn intervening_destination_is_never_overwritten() {
    let tree = Tree::new();
    let directory = OutputDirectory::open_existing(&tree.0).unwrap();
    let mut temp = stage(&directory, b"new output");
    let destination = tree.0.join("out.jpg");
    assert!(!destination.exists());
    fs::write(&destination, b"intervening writer").unwrap();
    assert_eq!(
        temp.publish(Path::new("out.jpg")).unwrap_err().kind(),
        io::ErrorKind::AlreadyExists
    );
    assert_eq!(fs::read(destination).unwrap(), b"intervening writer");
    drop(temp);
    assert_eq!(fs::read_dir(&tree.0).unwrap().count(), 1);
}

#[test]
fn unique_publication_preserves_intervening_files() {
    let tree = Tree::new();
    let directory = OutputDirectory::open_existing(&tree.0).unwrap();
    let mut temp = stage(&directory, b"complete");
    let destination = tree.0.join("photo.jpg");
    fs::write(&destination, b"original").unwrap();
    fs::write(tree.0.join("photo 2.jpg"), b"intervening").unwrap();
    let written =
        publish_unique(&mut temp, Path::new("photo.jpg"), &AtomicBool::new(false)).unwrap();
    assert_eq!(written, tree.0.join("photo 3.jpg"));
    assert_eq!(fs::read(destination).unwrap(), b"original");
    assert_eq!(
        fs::read(tree.0.join("photo 2.jpg")).unwrap(),
        b"intervening"
    );
    drop(temp);
    assert_eq!(fs::read(written).unwrap(), b"complete");
    assert_eq!(fs::read_dir(&tree.0).unwrap().count(), 3);
}
