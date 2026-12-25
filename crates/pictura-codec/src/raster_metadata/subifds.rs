use super::*;
use crate::{
    parse_exif, read_metadata, read_psd, sfw_metadata, write_psd, Exif, ExifValue, MetadataLevel,
    WebMetadata,
};

const JPEG: &[u8] = b"\xff\xd8\xff\xd9";
const TIFF: &[u8] = b"II*\0\x08\0\0\0\0\0\0\0\0\0";

fn fixture() -> Vec<u8> {
    let mut raw = b"II*\0\x08\0\0\0".to_vec();
    let mut directory = |entries: &[(u16, u16, u32, u32)]| {
        raw.extend((entries.len() as u16).to_le_bytes());
        for &(tag, typ, count, value) in entries {
            raw.extend(tag.to_le_bytes());
            raw.extend(typ.to_le_bytes());
            raw.extend(count.to_le_bytes());
            raw.extend(value.to_le_bytes());
        }
        raw.extend([0; 4]);
    };
    directory(&[(0x8769, 4, 1, 38), (0x8825, 4, 1, 56)]);
    directory(&[(0xa005, 4, 1, 86)]);
    directory(&[(1, 2, 2, u32::from(b'S')), (2, 5, 3, 116)]);
    directory(&[
        (1, 2, 4, u32::from_le_bytes(*b"R98\0")),
        (2, 7, 4, u32::from_le_bytes(*b"0100")),
    ]);
    for value in [51u32, 1, 30, 1, 0, 1] {
        raw.extend(value.to_le_bytes());
    }
    raw
}

fn assert_children(exif: &Exif) {
    assert_eq!(exif.gps().unwrap().latitude, Some(-51.5));
    assert_eq!(
        exif.interoperability(),
        &[
            (1, ExifValue::Ascii("R98".into())),
            (2, ExifValue::Undefined(b"0100".to_vec())),
        ]
    );
    assert!(exif.get(1).is_none());
}

fn open(bytes: &[u8]) -> Document {
    let mut doc = Document::from_rgba("photo", 1, 1, &[255; 4]);
    doc.image_resources = raster_image_resources(bytes).unwrap().into();
    doc
}

fn metadata(raw: Vec<u8>) -> RasterMetadata {
    RasterMetadata {
        exif: Some(raw),
        ..Default::default()
    }
}

#[test]
fn jpeg_psd_subifds() {
    let original = fixture();
    let jpeg = embed_raster_metadata(JPEG, "jpg", &metadata(original.clone())).unwrap();
    let doc = read_psd(&write_psd(&open(&jpeg)).unwrap()).unwrap();
    assert_children(&read_metadata(&doc).exif);
    let saved = embed_raster_metadata(JPEG, "jpg", &raster_metadata(&doc)).unwrap();
    assert_eq!(
        jpeg::resources(&saved).unwrap().exif,
        Some(original.as_slice())
    );
}

#[test]
fn tiff_subifds() {
    let mut metadata = metadata([b"Exif\0\0".as_slice(), &fixture()].concat());
    for destination in [b"MM\0*\0\0\0\x08\0\0\0\0\0\0".as_slice(), TIFF] {
        let saved = embed_raster_metadata(destination, "tif", &metadata).unwrap();
        assert_children(&parse_exif(&saved));
        let doc = open(&saved);
        assert_children(&read_metadata(&doc).exif);
        metadata = raster_metadata(&doc);
    }
}

#[test]
fn bad_subifd() {
    // A bogus array at offset 8 would use 120 of 140 bytes before GPS decoding.
    for (count, offset) in [(2u32, 86), (30, 8), (1, u32::MAX)] {
        let mut raw = fixture();
        raw[44..48].copy_from_slice(&count.to_le_bytes());
        raw[48..52].copy_from_slice(&offset.to_le_bytes());
        let saved = embed_raster_metadata(TIFF, "tiff", &metadata(raw.clone())).unwrap();
        for bytes in [&raw, &saved] {
            let exif = parse_exif(bytes);
            assert!(exif.interoperability().is_empty());
            assert_eq!(exif.gps().unwrap().latitude, Some(-51.5));
        }
    }
}

#[test]
fn filtered_subifds() {
    let web = WebMetadata {
        exif: Some(fixture()),
        ..Default::default()
    };
    for level in [
        MetadataLevel::None,
        MetadataLevel::AllExceptCamera,
        MetadataLevel::Copyright,
        MetadataLevel::CopyrightContact,
    ] {
        assert!(sfw_metadata(&web, level).exif.is_none());
    }
    assert_eq!(sfw_metadata(&web, MetadataLevel::All).exif, web.exif);
}
