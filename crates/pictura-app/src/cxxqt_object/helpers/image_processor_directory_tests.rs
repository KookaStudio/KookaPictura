use super::OutputDirectory;
use std::sync::atomic::{AtomicU64, Ordering};

static NEXT: AtomicU64 = AtomicU64::new(0);

#[test]
fn output_directory_refuses_symlink_or_nondirectory() {
    let root = std::env::temp_dir().join(format!("pictura-ip-dir-{}-{}", std::process::id(), NEXT.fetch_add(1, Ordering::Relaxed)));
    let dest = root.join("dest"); let outside = root.join("outside");
    std::fs::create_dir_all(&dest).unwrap(); std::fs::create_dir(&outside).unwrap();
    std::os::unix::fs::symlink(&outside, dest.join("JPEG")).unwrap();
    assert!(OutputDirectory::open(&dest, "JPEG").is_err());
    assert_eq!(std::fs::read_dir(&outside).unwrap().count(), 0);
    std::fs::write(dest.join("PSD"), b"not directory").unwrap();
    assert!(OutputDirectory::open(&dest, "PSD").is_err());
    let valid = OutputDirectory::open(&dest, "TIFF").unwrap();
    assert!(valid.pinned().is_dir());
    drop(valid); std::fs::remove_dir_all(root).unwrap();
}

#[test]
fn replacing_child_with_symlink_does_not_redirect_pinned_writes() {
    let root = std::env::temp_dir().join(format!("pictura-ip-dir-replace-{}-{}", std::process::id(), NEXT.fetch_add(1, Ordering::Relaxed)));
    let dest = root.join("dest"); let outside = root.join("outside");
    std::fs::create_dir_all(&dest).unwrap(); std::fs::create_dir(&outside).unwrap();
    let pinned = OutputDirectory::open(&dest, "JPEG").unwrap();
    std::fs::rename(dest.join("JPEG"), dest.join("moved")).unwrap();
    std::os::unix::fs::symlink(&outside, dest.join("JPEG")).unwrap();
    std::fs::write(pinned.pinned().join("output.jpg"), b"result").unwrap();
    assert_eq!(std::fs::read(dest.join("moved/output.jpg")).unwrap(), b"result");
    assert_eq!(std::fs::read_dir(&outside).unwrap().count(), 0);
    drop(pinned); std::fs::remove_dir_all(root).unwrap();
}
