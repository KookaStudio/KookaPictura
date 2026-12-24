use super::*;

fn settings() -> GalleryOptions {
    GalleryOptions {
        title: "Photos".into(),
        subtitle: "Late summer".into(),
        list: false,
        htm: false,
        dimensions: true,
        large: 1600,
        thumbnail: 240,
        quality: 85,
    }
}

#[test]
fn gallery_styles_write_resolvable_links() {
    for htm in [false, true] {
        let grid = GalleryOptions { htm, ..settings() };
        let list = GalleryOptions {
            list: true,
            ..grid.clone()
        };
        let extension = grid.extension();
        let card = index_card(&grid, 1, "one.png", (2, 1));
        assert!(card.contains(&format!("pages/0001.{extension}")));
        assert!(card.contains("thumbnails/0001.jpg"));
        let first = detail_page(&grid, 1, 2, "one.png", (2, 1));
        let last = detail_page(&grid, 2, 2, "two.png", (2, 1));
        assert!(first.contains(&format!("../index.{extension}")));
        assert!(first.contains(&format!("0002.{extension}")));
        assert!(!first.contains("Previous"));
        assert!(last.contains(&format!("0001.{extension}")));
        assert!(!last.contains("Next"));
        assert!(last.contains("../images/0002.jpg"));
        assert_ne!(index_header(&grid), index_header(&list));
    }
}

#[test]
fn gallery_escapes_all_user_text() {
    let options = GalleryOptions {
        title: "Á <script>".into(),
        subtitle: "<&\"".into(),
        ..settings()
    };
    let page = detail_page(&options, 1, 1, "áb &\"<>.png", (2, 1));
    assert!(page.contains("Á &lt;script&gt;"));
    assert!(page.contains("&lt;&amp;&quot;"));
    assert!(page.contains("áb &amp;&quot;&lt;&gt;.png"));
    assert!(!page.contains("<script>"));
}

#[test]
fn gallery_jpegs_use_srgb_and_exact_bounds() {
    let transparent = [255, 0, 0, 0, 40, 50, 60, 255];
    let (size, bytes) = scaled_rgb(&transparent, (2, 1), 10).unwrap();
    assert_eq!(size, (2, 1));
    assert_eq!(bytes, [255, 255, 255, 40, 50, 60]);
    assert_eq!(dimensions((300, 100), 99), (99, 33));
    assert_eq!(dimensions((100, 300), 99), (33, 99));
    assert_eq!(dimensions((1000, 1), 10), (10, 1));
    let options = GalleryOptions {
        dimensions: false,
        ..settings()
    };
    assert!(!detail_page(&options, 1, 1, "input", (2, 1)).contains("width=\"2\""));
}

#[test]
fn gallery_enforces_resource_limits() {
    let mut options = settings();
    options.thumbnail = options.large + 1;
    assert!(options.validate().is_err());
    assert!(scaled_rgb(&[], (u32::MAX, u32::MAX), 4096).is_err());
}

#[test]
fn gallery_aborts_without_clobbering() {
    let parent = std::env::temp_dir();
    let workspace = Stage::new(&parent).unwrap();
    let destination = workspace.0.join("gallery");
    let stage = Stage::new(&workspace.0).unwrap();
    std::fs::create_dir(stage.payload()).unwrap();
    std::fs::create_dir(&destination).unwrap();
    std::fs::write(destination.join("keep"), b"original").unwrap();
    assert!(stage.publish(&destination).is_err());
    assert_eq!(
        std::fs::read(destination.join("keep")).unwrap(),
        b"original"
    );
    assert_eq!(std::fs::read_dir(&workspace.0).unwrap().count(), 1);
}

#[test]
fn gallery_preserves_an_intervening_empty_directory() {
    let workspace = Stage::new(&std::env::temp_dir()).unwrap();
    let destination = workspace.0.join("gallery");
    let stage = Stage::new(&workspace.0).unwrap();
    let staging_path = stage.0.clone();
    fs::create_dir(stage.payload()).unwrap();
    fs::write(stage.payload().join("index.html"), b"complete").unwrap();
    fs::create_dir(&destination).unwrap();

    assert!(stage.publish(&destination).is_err());
    assert_eq!(fs::read_dir(&destination).unwrap().count(), 0);
    assert!(!staging_path.exists());
}

#[test]
#[cfg(any(target_os = "linux", target_os = "macos"))]
fn gallery_is_private_during_staging_and_keeps_default_published_permissions() {
    use std::os::unix::fs::PermissionsExt as _;
    let workspace = Stage::new(&std::env::temp_dir()).unwrap();
    let default = workspace.0.join("default");
    fs::create_dir(&default).unwrap();
    let default_mode = default.metadata().unwrap().permissions().mode() & 0o777;

    let stage = Stage::new(&workspace.0).unwrap();
    let stage_path = stage.0.clone();
    assert_eq!(
        stage_path.metadata().unwrap().permissions().mode() & 0o077,
        0
    );
    fs::create_dir(stage.payload()).unwrap();
    fs::write(stage.payload().join("index.html"), b"complete").unwrap();
    let published = workspace.0.join("published");
    stage.publish(&published).unwrap();
    assert_eq!(
        published.metadata().unwrap().permissions().mode() & 0o777,
        default_mode
    );
    assert_eq!(fs::read(published.join("index.html")).unwrap(), b"complete");
    assert!(!stage_path.exists());
}

#[test]
fn gallery_folder_uses_lowercased_unicode_order() {
    use crate::cxxqt_object::helpers::automate_raster::photo_folder;
    let workspace = Stage::new(&std::env::temp_dir()).unwrap();
    for filename in [
        "ä-2.png",
        "Straße.jpg",
        "Ä-1.png",
        "STRASSE.JPG",
        ".hidden.jpg",
    ] {
        fs::write(workspace.0.join(filename), b"").unwrap();
    }
    fs::create_dir(workspace.0.join("nested")).unwrap();
    fs::write(workspace.0.join("nested/x.png"), b"").unwrap();
    let files = photo_folder(&workspace.0, 256, &AtomicBool::new(false)).unwrap();
    let names = files
        .iter()
        .map(|file| file.file_name().unwrap().to_str().unwrap())
        .collect::<Vec<_>>();
    assert_eq!(names, ["STRASSE.JPG", "Straße.jpg", "Ä-1.png", "ä-2.png"]);
}

fn write_png(path: &Path) {
    fs::write(
        path,
        pictura_codec::encode_png_rgba(&[255, 0, 0, 255, 0, 0, 0, 0], 2, 1).unwrap(),
    )
    .unwrap();
}

#[test]
fn gallery_writes_complete_tree_with_real_jpegs() {
    let workspace = Stage::new(&std::env::temp_dir()).unwrap();
    let first = workspace.0.join("red & blue.png");
    let second = workspace.0.join("Another.png");
    write_png(&first);
    write_png(&second);
    let cancel = AtomicBool::new(false);
    let progress = AtomicU32::new(0);
    for list in [false, true] {
        let options = GalleryOptions {
            list,
            htm: list,
            thumbnail: 1,
            ..settings()
        };
        let destination = workspace.0.join(if list { "list" } else { "grid" });
        write_output(
            &[first.clone(), second.clone()],
            &destination,
            &options,
            &cancel,
            &progress,
        )
        .unwrap();
        let extension = options.extension();
        let index = fs::read_to_string(destination.join(format!("index.{extension}"))).unwrap();
        assert!(index.contains("red &amp; blue.png"));
        for ordinal in 1..=2 {
            let page = format!("pages/{ordinal:04}.{extension}");
            assert!(index.contains(&page));
            let detail = fs::read_to_string(destination.join(&page)).unwrap();
            assert!(detail.contains(&format!("../index.{extension}")));
            for (folder, dimensions) in [("images", (2, 1)), ("thumbnails", (1, 1))] {
                let bytes =
                    fs::read(destination.join(format!("{folder}/{ordinal:04}.jpg"))).unwrap();
                let (_, width, height) =
                    crate::cxxqt_object::helpers::decode_import(&bytes).unwrap();
                assert_eq!((width, height), dimensions);
                assert!(!bytes.windows(6).any(|window| window == b"Exif\0\0"));
            }
        }
        assert_eq!(progress.load(Ordering::Acquire), 1000);
    }
}

#[test]
fn gallery_rejects_bad_metadata_after_a_valid_photo() {
    let workspace = Stage::new(&std::env::temp_dir()).unwrap();
    let first = workspace.0.join("valid.png");
    write_png(&first);
    let mut baseline = Vec::new();
    pictura_codec::write_jpeg_rgb(&mut baseline, &[50, 50, 50, 20, 20, 20], 2, 1, 80).unwrap();
    let second = workspace.0.join("invalid.jpg");
    for extra in [
        b"\xff\xe2\0\x11ICC_PROFILE\0\x01\x01x".as_slice(),
        b"\xff\xe1\0\x1eExif\0\0II\x2a\0\x08\0\0\0\x01\0\x12\x01\x03\0\x01\0\0\0\x09\0\0\0"
            .as_slice(),
    ] {
        let mut malformed = baseline[..2].to_vec();
        malformed.extend_from_slice(extra);
        malformed.extend_from_slice(&baseline[2..]);
        fs::write(&second, &malformed).unwrap();
        let destination = workspace.0.join("export");
        let progress = AtomicU32::new(0);
        let reason = write_output(
            &[first.clone(), second.clone()],
            &destination,
            &settings(),
            &AtomicBool::new(false),
            &progress,
        )
        .unwrap_err();
        assert!(reason.to_string().contains("invalid.jpg"));
        assert_eq!(progress.load(Ordering::Acquire), 500);
        assert!(!destination.exists());
        assert_eq!(fs::read(&second).unwrap(), malformed);
        assert_eq!(workspace.0.read_dir().unwrap().count(), 2);
    }
}

#[test]
fn gallery_output_quota_refuses_a_write_as_a_unit() {
    let mut limit = 3;
    let mut writer = Counted {
        out: Vec::new(),
        remaining: &mut limit,
    };
    assert!(writer.write_all(b"four").is_err());
    assert!(writer.out.is_empty());
    writer.write_all(b"yes").unwrap();
    assert!(writer.write_all(b"!").is_err());
}

#[test]
fn gallery_discards_staging_on_cancel_write_failure_and_admission_refusal() {
    let workspace = Stage::new(&std::env::temp_dir()).unwrap();
    let first = workspace.0.join("first.png");
    let second = workspace.0.join("second.png");
    write_png(&first);
    write_png(&second);
    let sources = [first, second];
    let destination = workspace.0.join("gallery");
    let cancelled = AtomicBool::new(false);
    struct FaultingWriter {
        out: File,
        fail: bool,
        wrote: bool,
    }

    impl Write for FaultingWriter {
        fn write(&mut self, data: &[u8]) -> io::Result<usize> {
            if !self.fail || data.is_empty() {
                return self.out.write(data);
            }
            if self.wrote {
                return Err(io::Error::other("write fault"));
            }
            self.wrote = true;
            self.out.write(&data[..1])
        }

        fn flush(&mut self) -> io::Result<()> {
            self.out.flush()
        }
    }

    for failure in ["cancel", "write", "memory"] {
        let mut written = 0;
        let mut admits = 0;
        let error = write_output_with(
            &sources,
            &destination,
            &settings(),
            &cancelled,
            |progress| {
                written = progress;
                if progress == 500 && failure == "cancel" {
                    cancelled.store(true, Ordering::Release);
                }
            },
            |path| {
                Ok(FaultingWriter {
                    out: new_file(path)?,
                    fail: failure == "write" && path.file_name().unwrap() == "0002.jpg",
                    wrote: false,
                })
            },
            |_| {
                admits += 1;
                if failure == "memory" && admits == 3 {
                    return Err(io::Error::other("admission fault"));
                }
                Ok(())
            },
        )
        .unwrap_err();
        let target = match failure {
            "cancel" => "cancelled",
            "write" => "write fault",
            _ => "admission fault",
        };
        assert!(error.to_string().contains(target));
        assert_eq!(written, 500);
        assert!(!destination.exists());
        assert_eq!(workspace.0.read_dir().unwrap().count(), 2);
        cancelled.store(false, Ordering::Release);
    }
}

#[test]
fn gallery_exports_converted_profiles_and_exif_orientations() {
    use crate::cxxqt_object::{helpers::decode_import, pdf_export};
    use pictura_codec::{embed_raster_metadata, Profile, RasterMetadata};

    let workspace = Stage::new(&std::env::temp_dir()).unwrap();
    let exif = |orientation: u8| {
        let mut block =
            b"Exif\0\0II\x2a\0\x08\0\0\0\x01\0\x12\x01\x03\0\x01\0\0\0\0\0\0\0\0\0\0\0".to_vec();
        block[24] = orientation;
        block
    };
    let rgb: Vec<u8> = (0..32 * 16)
        .flat_map(|i| {
            if i % 32 < 16 {
                [156, 100, 74]
            } else {
                [84, 98, 166]
            }
        })
        .collect();
    let mut baseline = Vec::new();
    pictura_codec::write_jpeg_rgb(&mut baseline, &rgb, 32, 16, 100).unwrap();
    let wide_profile = Profile::adobe_rgb();
    let gray_profile = Profile::gray_gamma22();
    let gray = pdf_export::ffi::encode_jpeg(&[120; 16 * 16], 16, 16, 1, 100);
    assert!(!gray.is_empty());
    let mut paths = Vec::new();
    for (name, source, icc, orientation) in [
        ("rotated.jpg", &baseline, wide_profile.to_icc(), 6),
        ("mirrored.jpg", &baseline, wide_profile.to_icc(), 2),
        ("gray.jpg", &gray, gray_profile.to_icc(), 1),
    ] {
        let tagged = embed_raster_metadata(
            source,
            "jpg",
            &RasterMetadata {
                exif: Some(exif(orientation)),
                icc: Some(icc),
                ..Default::default()
            },
        )
        .unwrap();
        let path = workspace.0.join(name);
        fs::write(&path, tagged).unwrap();
        paths.push(path);
    }
    let destination = workspace.0.join("export");
    let options = GalleryOptions {
        quality: 100,
        ..settings()
    };
    write_output(
        &paths,
        &destination,
        &options,
        &AtomicBool::new(false),
        &AtomicU32::new(0),
    )
    .unwrap();
    let read = |ordinal| {
        let bytes = fs::read(destination.join(format!("images/{ordinal:04}.jpg"))).unwrap();
        assert!(!bytes.windows(6).any(|window| window == b"Exif\0\0"));
        decode_import(&bytes).unwrap()
    };
    let (rotated, width, height) = read(1);
    assert_eq!((width, height), (16, 32));
    let expected = pictura_color::convert_space(
        &wide_profile,
        &Profile::srgb(),
        &[156, 100, 74],
        pictura_color::Intent::RelativeColorimetric,
        false,
    )
    .unwrap();
    let pixel = ((5 * width + 8) * 4) as usize;
    for (actual, expected) in rotated[pixel..pixel + 3].iter().zip(expected) {
        assert!(
            actual.abs_diff(expected) <= 5,
            "RGB ICC conversion: {actual} vs {expected}"
        );
    }
    let bottom = ((26 * width + 8) * 4) as usize;
    assert!(rotated[bottom + 2] > rotated[bottom]);
    let (mirrored, width, height) = read(2);
    assert_eq!((width, height), (32, 16));
    let (left, right) = (
        ((8 * width + 5) * 4) as usize,
        ((8 * width + 26) * 4) as usize,
    );
    assert!(mirrored[left + 2] > mirrored[left]);
    assert!(mirrored[right] > mirrored[right + 2]);
    let (gray, width, height) = read(3);
    assert_eq!((width, height), (16, 16));
    let expected = pictura_color::convert_space(
        &gray_profile,
        &Profile::srgb(),
        &[120],
        pictura_color::Intent::RelativeColorimetric,
        false,
    )
    .unwrap();
    for (actual, expected) in gray[..3].iter().zip(expected) {
        assert!(
            actual.abs_diff(expected) <= 3,
            "gray ICC conversion: {actual} vs {expected}"
        );
    }
}
