use super::super::image_processor_prepare::OutputFormat;
use super::write_output;
use pictura_core::Document;
use pictura_script::image_processor::model::ImageProcessorSettings;
use std::sync::atomic::{AtomicBool, AtomicU64, Ordering};

static NEXT: AtomicU64 = AtomicU64::new(0);

#[test]
fn writes_all_selected_formats_without_replacing_existing_output() {
    let dir = std::env::temp_dir().join(format!(
        "pictura-ip-write-{}-{}",
        std::process::id(),
        NEXT.fetch_add(1, Ordering::Relaxed)
    ));
    std::fs::create_dir(&dir).unwrap();
    let source = Document::from_rgba("source", 8, 4, &vec![120; 8 * 4 * 4]);
    let mut settings = ImageProcessorSettings::default();
    settings.jpeg.enabled = true;
    settings.psd.enabled = true;
    settings.tiff.enabled = true;
    settings.quality = 3;
    settings.tiff_lzw = true;
    settings.maximize_compatibility = true;
    let jpg = write_output(
        &source,
        OutputFormat::Jpeg,
        &settings,
        &dir.join("source.jpg"),
        &AtomicBool::new(false),
        None,
    )
    .unwrap();
    let psd = write_output(
        &source,
        OutputFormat::Psd,
        &settings,
        &dir.join("source.psd"),
        &AtomicBool::new(false),
        None,
    )
    .unwrap();
    let tif = write_output(
        &source,
        OutputFormat::Tiff,
        &settings,
        &dir.join("source.tif"),
        &AtomicBool::new(false),
        None,
    )
    .unwrap();
    assert!(std::fs::read(&jpg).unwrap().starts_with(&[0xff, 0xd8]));
    let reopened = pictura_codec::read_psd(&std::fs::read(psd).unwrap()).unwrap();
    assert_eq!((reopened.width, reopened.height), (8, 4));
    assert!(pictura_codec::probe_image(
        &std::fs::read(tif).unwrap(),
        pictura_codec::ImageBudget::default()
    )
    .is_ok());
    let next = write_output(
        &source,
        OutputFormat::Jpeg,
        &settings,
        &dir.join("source.jpg"),
        &AtomicBool::new(false),
        None,
    )
    .unwrap();
    assert_ne!(next, jpg);
    std::fs::remove_dir_all(dir).unwrap();
}

#[test]
fn metadata_refusal_after_encoding_cleans_temporary_output() {
    let dir = std::env::temp_dir().join(format!(
        "pictura-ip-metadata-{}-{}",
        std::process::id(),
        NEXT.fetch_add(1, Ordering::Relaxed)
    ));
    std::fs::create_dir(&dir).unwrap();
    let source = Document::from_rgba("source", 2, 1, &[128; 8]);
    let mut settings = ImageProcessorSettings::default();
    settings.jpeg.enabled = true;
    super::REFUSE_METADATA.with(|flag| flag.set(true));
    let result = write_output(
        &source,
        OutputFormat::Jpeg,
        &settings,
        &dir.join("source.jpg"),
        &AtomicBool::new(false),
        None,
    );
    super::REFUSE_METADATA.with(|flag| flag.set(false));
    assert!(result.is_err());
    assert_eq!(std::fs::read_dir(&dir).unwrap().count(), 0);
    std::fs::remove_dir(dir).unwrap();
}

#[test]
fn cancelled_output_is_not_published() {
    let dir = std::env::temp_dir().join(format!(
        "pictura-ip-write-cancel-{}-{}",
        std::process::id(),
        NEXT.fetch_add(1, Ordering::Relaxed)
    ));
    std::fs::create_dir(&dir).unwrap();
    let source = Document::from_rgba("source", 2, 1, &[128; 8]);
    let mut settings = ImageProcessorSettings::default();
    settings.jpeg.enabled = true;
    assert!(write_output(
        &source,
        OutputFormat::Jpeg,
        &settings,
        &dir.join("source.jpg"),
        &AtomicBool::new(true),
        None
    )
    .is_err());
    assert_eq!(std::fs::read_dir(&dir).unwrap().count(), 0);
    std::fs::remove_dir(dir).unwrap();
}

#[test]
fn cancellation_after_encoding_removes_temporary_and_never_publishes() {
    let dir = std::env::temp_dir().join(format!(
        "pictura-ip-encode-cancel-{}-{}",
        std::process::id(),
        NEXT.fetch_add(1, Ordering::Relaxed)
    ));
    std::fs::create_dir(&dir).unwrap();
    let source = Document::from_rgba("source", 2, 1, &[128; 8]);
    let mut settings = ImageProcessorSettings::default();
    settings.jpeg.enabled = true;
    let cancelled = AtomicBool::new(false);
    super::CANCEL_AFTER_ENCODE.with(|flag| flag.set(1));
    let result = write_output(
        &source,
        OutputFormat::Jpeg,
        &settings,
        &dir.join("source.jpg"),
        &cancelled,
        None,
    );
    super::CANCEL_AFTER_ENCODE.with(|flag| flag.set(0));
    assert!(result.is_err());
    assert_eq!(std::fs::read_dir(&dir).unwrap().count(), 0);
    std::fs::remove_dir(dir).unwrap();
}
