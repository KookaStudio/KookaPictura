use super::*;

const LETTER: &str = "pictura-picture-package 1\nname Two 4 × 6 prints\npage-mm 215.900 279.400\nslot-mm 15.000 20.000 152.400 101.600\nslot-mm 15.000 140.000 152.400 101.600\n";

#[test]
fn package_layout_round_trip() {
    let layout = Layout::parse(LETTER.as_bytes()).unwrap();
    assert_eq!(layout.to_text().unwrap(), LETTER);
    assert_eq!(layout, Layout::parse(LETTER.trim_end().as_bytes()).unwrap());
    assert_eq!(
        layout,
        Layout::parse(LETTER.replace('\n', "\r\n").as_bytes()).unwrap()
    );
    let mut edited = layout.clone();
    edited.name = "Portraits".into();
    edited.slots.reverse();
    assert_eq!(
        Layout::parse(edited.to_text().unwrap().as_bytes()).unwrap(),
        edited
    );
}

#[test]
fn package_layout_rejects_invalid_input() {
    assert!(Layout::parse(&[0xff]).is_err());
    assert!(Layout::parse(&vec![b' '; MAX_LAYOUT_BYTES + 1]).is_err());
    for corrupt in [
        LETTER.replace("package 1", "package 2"),
        LETTER.replace("slot-mm 15.000 140.000", "slot-mm 15.000 20.000"),
        LETTER.replace("slot-mm 15.000 140.000", "slot-mm 175.000 140.000"),
        LETTER.replace("215.900", "215.9000"),
        LETTER.replace("215.900", "215,900"),
        LETTER.replace("152.400", "0"),
        LETTER.replace("name Two", "name  Two"),
        format!("{LETTER}{}", "slot-mm 0 0 1 1\n".repeat(65)),
    ] {
        assert!(Layout::parse(corrupt.as_bytes()).is_err(), "{corrupt}");
    }
    let edges = b"pictura-picture-package 1\nname Edges\npage-mm 100 100\nslot-mm 0 0 50 100\nslot-mm 50 0 50 100\n";
    assert!(Layout::parse(edges).is_ok());
}

#[test]
fn package_geometry_and_color() {
    let layout = Layout::parse(LETTER.as_bytes()).unwrap();
    let (width, height, slots) = layout.pixels(300).unwrap();
    assert_eq!((width, height), (2550, 3300));
    assert_eq!(
        slots[0],
        PixelSlot {
            x: 177,
            y: 236,
            width: 1800,
            height: 1200
        }
    );
    let shared = b"pictura-picture-package 1\nname Edges\npage-mm 100 100\nslot-mm 10 5 10 90\nslot-mm 20 5 10 90\n";
    let (_, _, slots) = Layout::parse(shared).unwrap().pixels(72).unwrap();
    assert_eq!(slots[0].x + slots[0].width, slots[1].x);
    let tiny = b"pictura-picture-package 1\nname Tiny\npage-mm 25 25\nslot-mm 0 0 0.001 0.001\n";
    assert!(Layout::parse(tiny).unwrap().pixels(36).is_err());
}

#[test]
#[cfg(unix)]
fn package_layout_rejects_fifo_without_waiting_for_a_writer() {
    use std::ffi::CString;
    use std::os::unix::ffi::OsStrExt as _;
    let path =
        std::env::temp_dir().join(format!("pictura-package-layout-{}.kpl", std::process::id()));
    let name = CString::new(path.as_os_str().as_bytes()).unwrap();
    // The path is NUL-terminated and remains alive for the call.
    assert_eq!(unsafe { libc::mkfifo(name.as_ptr(), 0o600) }, 0);
    let read = Layout::read(&path);
    std::fs::remove_file(path).unwrap();
    assert!(matches!(read, Err(reason) if reason.contains("regular file")));
}
