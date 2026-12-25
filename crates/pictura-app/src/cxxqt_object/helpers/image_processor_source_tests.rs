use super::{decode_jpeg_source, decode_psd_source, jpeg_is_rgb8};
use std::path::Path;

#[test]
fn jpeg_source_uses_bounded_probe_and_decode() {
    let path =
        Path::new(env!("CARGO_MANIFEST_DIR")).join("../pictura-codec/tests/fixtures/one.jpg");
    let source = decode_jpeg_source(&path).expect("valid JPEG fixture");
    assert!(source.document.width > 0);
    assert!(source.document.height > 0);
}

#[test]
fn jpeg_source_refuses_missing_file() {
    let path = Path::new(env!("CARGO_MANIFEST_DIR")).join("no-such-image-processor-file.jpg");
    assert!(decode_jpeg_source(&path).is_err());
}

#[test]
fn jpeg_source_rejects_non_rgb_and_non_eight_bit_headers() {
    let mut header = vec![
        0xff, 0xd8, 0xff, 0xc0, 0, 17, 8, 0, 1, 0, 1, 3, 1, 0x11, 0, 2, 0x11, 0, 3, 0x11, 0,
    ];
    assert!(jpeg_is_rgb8(&header));
    header[11] = 4;
    assert!(!jpeg_is_rgb8(&header));
    header[11] = 3;
    header[6] = 12;
    assert!(!jpeg_is_rgb8(&header));
    assert!(!jpeg_is_rgb8(&header[..9]));
}

fn jpeg_fixture() -> Vec<u8> {
    let rgb = [
        255, 0, 0, 0, 255, 0, 0, 0, 255, 255, 255, 0, 0, 255, 255, 255, 0, 255,
    ];
    super::super::super::pdf_export::ffi::encode_jpeg(&rgb, 3, 2, 3, 100)
}

fn temp_jpeg(bytes: &[u8], tag: &str) -> std::path::PathBuf {
    let path = std::env::temp_dir().join(format!("pictura-ip-{tag}-{}.jpg", std::process::id()));
    std::fs::write(&path, bytes).unwrap();
    path
}

fn exif_orientation(value: u8) -> Vec<u8> {
    let mut exif = b"II\x2a\0\x08\0\0\0\x01\0\x12\x01\x03\0\x01\0\0\0\x01\0\0\0\0\0\0\0".to_vec();
    exif[18] = value;
    exif.extend(b"2026:12:02 12:34:56\0");
    exif
}

#[test]
fn jpeg_source_applies_orientation_and_preserves_exif() {
    let original = jpeg_fixture();
    let normal_path = temp_jpeg(&original, "normal");
    let normal = decode_jpeg_source(&normal_path).unwrap();
    let original_rgba = super::super::super::helpers_composite::buffer_to_rgba_bytes(
        normal.document.composite.buffer(),
    );
    let (w, h) = (
        normal.document.width as usize,
        normal.document.height as usize,
    );
    for (orientation, tag) in [(2, "mirror"), (6, "rotate")] {
        let metadata = pictura_codec::RasterMetadata {
            exif: Some(exif_orientation(orientation)),
            ..Default::default()
        };
        let encoded = pictura_codec::embed_raster_metadata(&original, "jpeg", &metadata).unwrap();
        let path = temp_jpeg(&encoded, tag);
        let decoded = decode_jpeg_source(&path).unwrap();
        let rgba = super::super::super::helpers_composite::buffer_to_rgba_bytes(
            decoded.document.composite.buffer(),
        );
        let (out_w, out_h) = if orientation == 6 { (h, w) } else { (w, h) };
        assert_eq!(
            (
                decoded.document.width as usize,
                decoded.document.height as usize
            ),
            (out_w, out_h)
        );
        for y in 0..h {
            for x in 0..w {
                let (dx, dy) = if orientation == 2 {
                    (w - 1 - x, y)
                } else {
                    (h - 1 - y, x)
                };
                assert_eq!(
                    &rgba[(dy * out_w + dx) * 4..][..4],
                    &original_rgba[(y * w + x) * 4..][..4]
                );
            }
        }
        let exif = pictura_codec::raster_metadata(&decoded.document)
            .exif
            .unwrap();
        assert_eq!(exif, exif_orientation(1));
        std::fs::remove_file(path).unwrap();
    }
    std::fs::remove_file(normal_path).unwrap();
}

fn app2(profile: &[u8], sequence: u8, count: u8) -> Vec<u8> {
    let mut payload = b"ICC_PROFILE\0".to_vec();
    payload.extend([sequence, count]);
    payload.extend(profile);
    let mut out = vec![0xff, 0xe2];
    out.extend(((payload.len() + 2) as u16).to_be_bytes());
    out.extend(payload);
    out
}

#[test]
fn jpeg_source_rejects_bad_icc_and_reassembles_reordered_segments() {
    let jpeg = jpeg_fixture();
    let mut incomplete = jpeg[..2].to_vec();
    incomplete.extend(app2(b"bad", 1, 2));
    incomplete.extend(&jpeg[2..]);
    let path = temp_jpeg(&incomplete, "bad-icc");
    assert!(decode_jpeg_source(&path).is_err());
    std::fs::remove_file(path).unwrap();
    let profile = pictura_codec::Profile::adobe_rgb().to_icc();
    let mid = profile.len() / 2;
    let mut reordered = jpeg[..2].to_vec();
    reordered.extend(app2(&profile[mid..], 2, 2));
    reordered.extend(app2(&profile[..mid], 1, 2));
    reordered.extend(&jpeg[2..]);
    let path = temp_jpeg(&reordered, "reordered-icc");
    let decoded = decode_jpeg_source(&path).unwrap();
    assert_eq!(
        decoded.document.source.working_profile().as_deref(),
        Some(profile.as_slice())
    );
    std::fs::remove_file(path).unwrap();
}

#[test]
fn psd_source_uses_bounded_document_decode() {
    let doc = pictura_core::Document::from_rgba("source", 3, 2, &[120; 24]);
    let encoded = pictura_codec::write_psd(&doc).unwrap();
    let path = std::env::temp_dir().join(format!("pictura-ip-psd-{}.psd", std::process::id()));
    std::fs::write(&path, encoded).unwrap();
    let source = decode_psd_source(&path).unwrap();
    assert_eq!((source.document.width, source.document.height), (3, 2));
    std::fs::remove_file(path).unwrap();
}

#[test]
fn file_open_applies_jpeg_orientation_once() {
    let metadata = pictura_codec::RasterMetadata {
        exif: Some(exif_orientation(6)),
        ..Default::default()
    };
    let encoded = pictura_codec::embed_raster_metadata(&jpeg_fixture(), "jpeg", &metadata).unwrap();
    let path = temp_jpeg(&encoded, "file-open");
    let opened =
        super::super::super::open_jobs::decode_image(path.to_str().unwrap(), false, &|_, _| {})
            .unwrap();
    std::fs::remove_file(path).unwrap();
    assert_eq!((opened.doc.width, opened.doc.height), (2, 3));
    let saved = pictura_codec::raster_metadata(&opened.doc);
    assert_eq!(saved.exif, Some(exif_orientation(1)));
}
