use super::*;
use std::fs;
use std::sync::atomic::AtomicU64;

struct Fixtures(PathBuf);

impl Fixtures {
    fn new() -> Self {
        static NEXT: AtomicU64 = AtomicU64::new(0);
        let path = std::env::temp_dir().join(format!(
            "pictura-package-fixtures-{}-{}",
            std::process::id(),
            NEXT.fetch_add(1, Ordering::Relaxed)
        ));
        fs::create_dir(&path).unwrap();
        Self(path)
    }

    fn red(&self) -> PathBuf {
        let path = self.0.join("red.png");
        fs::write(
            &path,
            pictura_codec::encode_png_rgba(&[255, 0, 0, 255], 1, 1).unwrap(),
        )
        .unwrap();
        path
    }
}

impl Drop for Fixtures {
    fn drop(&mut self) {
        let _ = fs::remove_dir_all(&self.0);
    }
}

fn settings() -> Settings {
    let config = PackageConfig {
        layout: "pictura-picture-package 1\nname Test Package\npage-mm 25 25\nslot-mm 0 0 12 25\nslot-mm 13 0 12 25\n".into(),
        source: String::new(),
        folder: String::new(),
        label_text: String::new(),
        font: String::new(),
        ppi: 72,
        font_size: 6,
        label_mode: 0,
        mode: 0,
        rotate: false,
        flatten: false,
    };
    Settings::new(
        &config,
        Vec::new(),
        Vec::new(),
        ConversionOptions::default(),
    )
    .unwrap()
}

#[test]
fn package_admits_source_and_retained_pages() {
    assert!(page_budget(2550, 3300, 2, 1, true).is_ok());
    assert!(page_budget(8192, 8192, 1, 1, false).is_err());
    assert!(page_budget(800, 600, 64, 5, false).is_err());
    assert!(page_budget(800, 600, 1, 49, false).is_err());
    assert!(page_budget(800, 600, 1, 0, false).is_err());
    assert!(page_budget(800, 600, usize::MAX, usize::MAX, true).is_err());
    assert!(
        page_budget(800, 600, 2, 2, true).unwrap() > page_budget(800, 600, 2, 1, true).unwrap()
    );
    let dir = Fixtures::new();
    let red = dir.red();
    let settings = settings();
    let input = Input::Folder(vec![red.clone(), dir.0.join("not-present.png")]);
    let progress = AtomicU32::new(0);
    let cancel = AtomicBool::new(false);
    let result = build_package_with_admission(&settings, input, &cancel, &progress, |pages| {
        assert_eq!(pages, 2);
        Err("refused package memory".into())
    });
    assert!(matches!(result, Err(error) if error == "refused package memory"));
    assert_eq!(progress.load(Ordering::Acquire), 0);
    let mut prepared = build_package(
        &settings,
        Input::Folder(vec![red.clone(), red]),
        &cancel,
        &progress,
    )
    .unwrap_or_else(|error| panic!("{error}"));
    let expected = page_budget(settings.width, settings.height, 2, 2, false).unwrap();
    assert_eq!(prepared._reservation.bytes(), expected);
    assert!(prepared.documents[0].take().is_some());
    assert_eq!(prepared._reservation.bytes(), expected);
    assert!(prepared.documents[1].take().is_some());
    assert_eq!(prepared._reservation.bytes(), expected);
}

#[test]
fn package_rejects_unusable_metadata() {
    let dir = Fixtures::new();
    let first = dir.red();
    let mut baseline = Vec::new();
    pictura_codec::write_jpeg_rgb(&mut baseline, &[50, 50, 50, 20, 20, 20], 2, 1, 80).unwrap();
    let second = dir.0.join("invalid.jpg");
    for extra in [
        b"\xff\xe2\0\x11ICC_PROFILE\0\x01\x01x".as_slice(),
        b"\xff\xe1\0\x1eExif\0\0II\x2a\0\x08\0\0\0\x01\0\x12\x01\x03\0\x01\0\0\0\x09\0\0\0"
            .as_slice(),
    ] {
        let mut malformed = baseline[..2].to_vec();
        malformed.extend_from_slice(extra);
        malformed.extend_from_slice(&baseline[2..]);
        fs::write(&second, &malformed).unwrap();
        let progress = AtomicU32::new(0);
        let result = build_package(
            &settings(),
            Input::Folder(vec![first.clone(), second.clone()]),
            &AtomicBool::new(false),
            &progress,
        );
        assert!(matches!(result, Err(reason) if reason.contains("invalid.jpg")));
        assert_eq!(progress.load(Ordering::Acquire), 500);
        assert_eq!(fs::read(&second).unwrap(), malformed);
    }
}

#[test]
fn package_outputs_profiled_transparency_white_and_print_resolution() {
    let dir = Fixtures::new();
    let source = dir.0.join("clear.png");
    fs::write(
        &source,
        pictura_codec::encode_png_rgba(&[255, 0, 0, 0], 1, 1).unwrap(),
    )
    .unwrap();
    let mut settings = settings();
    settings.mode = ColorMode::Grayscale;
    settings.rotate = true;
    let prepared = build_package(
        &settings,
        Input::Folder(vec![source]),
        &AtomicBool::new(false),
        &AtomicU32::new(0),
    )
    .unwrap_or_else(|error| panic!("{error}"));
    let document = prepared.documents[0].as_ref().unwrap();
    assert_eq!((document.width, document.height), (71, 71));
    assert_eq!(document.mode, ColorMode::Grayscale);
    assert_eq!(
        pictura_codec::document_resolution(document).unwrap().ppi,
        72.0
    );
    let current = crate::cxxqt_object::helpers_composite::current_buffer(document, false);
    let rgba = crate::cxxqt_object::helpers_composite::buffer_to_rgba_bytes(&current);
    assert!(rgba
        .as_chunks::<4>()
        .0
        .iter()
        .all(|pixel| *pixel == [255; 4]));
}
