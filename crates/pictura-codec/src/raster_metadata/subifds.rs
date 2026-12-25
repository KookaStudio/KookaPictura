use super::*;
use crate::{
    parse_exif, read_metadata, read_psd, sfw_metadata, write_psd, Exif, ExifValue, MetadataLevel,
    WebMetadata,
};

const JPEG: &[u8] = b"\xff\xd8\xff\xd9";
const TIFF: &[u8] = b"II*\0\x08\0\0\0\0\0\0\0\0\0";

fn fixture() -> Vec<u8> {
    let mut raw = b"II*\0\x08\0\0\0".to_vec();
    append_directory(&mut raw, &[(0x8769, 4, 1, 38), (0x8825, 4, 1, 56)]);
    append_directory(&mut raw, &[(0xa005, 4, 1, 86)]);
    append_directory(&mut raw, &[(1, 2, 2, u32::from(b'S')), (2, 5, 3, 116)]);
    append_directory(
        &mut raw,
        &[
            (1, 2, 4, u32::from_le_bytes(*b"R98\0")),
            (2, 7, 4, u32::from_le_bytes(*b"0100")),
        ],
    );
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

fn append_directory(raw: &mut Vec<u8>, entries: &[(u16, u16, u32, u32)]) -> u32 {
    let offset = raw.len() as u32;
    raw.extend((entries.len() as u16).to_le_bytes());
    for &(tag, typ, count, value) in entries {
        raw.extend(tag.to_le_bytes());
        raw.extend(typ.to_le_bytes());
        raw.extend(count.to_le_bytes());
        raw.extend(value.to_le_bytes());
    }
    raw.extend([0; 4]);
    offset
}

#[test]
fn safe_camera_metadata() {
    let mut raw = fixture();
    let preview = b"private thumbnail";
    let at = raw.len() as u32;
    raw.extend(preview);
    let next = append_directory(
        &mut raw,
        &[(0x0201, 4, 1, at), (0x0202, 4, 1, preview.len() as u32)],
    );
    raw[34..38].copy_from_slice(&next.to_le_bytes());
    let check = |raw: &[u8]| {
        let jpeg = embed_raster_metadata(JPEG, "jpg", &metadata(raw.to_vec())).unwrap();
        let psd = write_psd(&open(&jpeg)).unwrap();
        assert!(!psd.windows(preview.len()).any(|bytes| bytes == preview));
        let doc = read_psd(&psd).unwrap();
        assert_children(&read_metadata(&doc).exif);
        raster_metadata(&doc).exif.unwrap()
    };
    check(&raw);

    raw[34..38].fill(0);
    let note = raw.len() as u32;
    raw.extend(b"vendor");
    let camera = append_directory(
        &mut raw,
        &[
            (0x927c, 7, 6, note),
            (0xa001, 3, 1, 1),
            (0xa002, 4, 1, 4000),
            (0xa003, 4, 1, 3000),
            (0xa005, 4, 1, 86),
        ],
    );
    let root = append_directory(
        &mut raw,
        &[
            (0x011a, 5, 1, 116),
            (0x011b, 5, 1, 116),
            (0x0128, 3, 1, 2),
            (0x8769, 4, 1, camera),
            (0x8825, 4, 1, 56),
        ],
    );
    raw[4..8].copy_from_slice(&root.to_le_bytes());
    for packet in [check(&raw), raster_metadata(&open(&raw)).exif.unwrap()] {
        let exif = parse_exif(&packet);
        assert_children(&exif);
        for tag in [0x011a, 0x011b, 0x0128, 0x927c, 0xa001, 0xa002, 0xa003] {
            assert_eq!(exif.get(tag), None);
        }
        assert!(!packet.windows(6).any(|bytes| bytes == b"vendor"));
    }
    let saved = embed_raster_metadata(TIFF, "tiff", &metadata(raw)).unwrap();
    assert!(parse_exif(&saved).get(0x927c).is_none());
}

#[test]
fn oversized_exif() {
    let mut raw = fixture();
    let at = raw.len() as u32;
    raw.extend(vec![1; 70000]);
    let camera = append_directory(&mut raw, &[(0x9286, 7, 70000, at), (0xa005, 4, 1, 86)]);
    raw[18..22].copy_from_slice(&camera.to_le_bytes());
    let jpeg = embed_raster_metadata(JPEG, "jpg", &raster_metadata(&open(&raw))).unwrap();
    assert_children(&read_metadata(&open(&jpeg)).exif);
    let jpeg = embed_raster_metadata(JPEG, "jpg", &metadata(vec![1; 70000])).unwrap();
    assert!(jpeg::resources(&jpeg).unwrap().exif.is_none());
}

#[test]
fn photoshop_exif_fallback() {
    let mut raw = TIFF.to_vec();
    let resource = frame_image_resource(EXIF_DATA_3, "", &fixture());
    let block = encode_image_resources(&[resource]);
    let at = raw.len() as u32;
    raw.extend(&block);
    let resolution = raw.len() as u32;
    raw.extend(72u32.to_le_bytes());
    raw.extend(1u32.to_le_bytes());
    let root = append_directory(
        &mut raw,
        &[
            (0x011a, 5, 1, resolution),
            (34377, 7, block.len() as u32, at),
        ],
    );
    raw[4..8].copy_from_slice(&root.to_le_bytes());
    assert_children(&read_metadata(&open(&raw)).exif);
}

#[test]
fn embedded_camera_metadata() {
    let mut raw = fixture();
    let preview = b"private preview!";
    let at = raw.len() as u32;
    raw.extend(preview);
    let len = preview.len() as u32;
    let thumbnail = append_directory(&mut raw, &[(0x0201, 4, 1, at), (0x0202, 4, 1, len)]);
    let camera = append_directory(
        &mut raw,
        &[
            (0x9286, 7, len, at),
            (0xa002, 4, 1, 4000),
            (0xa005, 4, 1, 86),
        ],
    );
    let root = append_directory(
        &mut raw,
        &[
            (0x0112, 3, 1, 6),
            (0x8769, 4, 1, camera),
            (0x8825, 4, 1, 56),
        ],
    );
    raw[4..8].copy_from_slice(&root.to_le_bytes());
    let next = raw.len() - 4;
    raw[next..].copy_from_slice(&thumbnail.to_le_bytes());
    let block = encode_image_resources(&[
        frame_image_resource(
            EXIF_DATA_3,
            "legacy",
            &[b"Exif\0\0".as_slice(), &raw].concat(),
        ),
        frame_image_resource(EXIF_DATA_1, "duplicate", &raw),
    ]);
    let mut jpeg = vec![0xff, 0xd8, 0xff, 0xed];
    jpeg.extend(((block.len() + 16) as u16).to_be_bytes());
    jpeg.extend(b"Photoshop 3.0\0");
    jpeg.extend(&block);
    jpeg.extend([0xff, 0xd9]);
    let mut duplicate = embed_raster_metadata(JPEG, "jpeg", &metadata(fixture())).unwrap();
    duplicate.truncate(duplicate.len() - 2);
    duplicate.extend(&jpeg[2..]);
    let mut tiff = TIFF.to_vec();
    let at = tiff.len() as u32;
    tiff.extend(&block);
    let root = append_directory(&mut tiff, &[(34377, 7, block.len() as u32, at)]);
    tiff[4..8].copy_from_slice(&root.to_le_bytes());

    let check = |doc: &Document| {
        let saved = embed_raster_metadata(JPEG, "jpg", &raster_metadata(doc)).unwrap();
        assert!(!saved.windows(preview.len()).any(|bytes| bytes == preview));
        let exif = parse_exif(jpeg::resources(&saved).unwrap().exif.unwrap());
        assert_children(&exif);
        assert!(exif.get(0x9286).is_none());
        assert!(exif.get(0xa002).is_none());
        assert_eq!(raster_orientation(&saved), 1);
    };
    assert_eq!(raster_orientation(&jpeg), 6);
    assert_eq!(raster_orientation(&tiff), 6);
    for source in [jpeg, duplicate, tiff] {
        let doc = open(&source);
        let saved = write_psd(&doc).unwrap();
        assert!(!saved.windows(preview.len()).any(|bytes| bytes == preview));
        check(&doc);
    }
    let mut existing = Document::from_rgba("prior PSD", 1, 1, &[255; 4]);
    existing.image_resources = block.into();
    check(&read_psd(&write_psd(&existing).unwrap()).unwrap());
}
