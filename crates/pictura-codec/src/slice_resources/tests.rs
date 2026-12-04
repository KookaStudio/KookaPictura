use super::*;
use crate::{read_psd, write_psd};
use pictura_core::{BitDepth, ColorMode};

fn rect() -> PsdRect {
    PsdRect {
        left: 2,
        top: 3,
        right: 12,
        bottom: 13,
    }
}

fn current_slice() -> DocumentSlice {
    DocumentSlice {
        rect: rect(),
        name: "Prøduct".into(),
        url: "https://example.test/a?x=3&y=4".into(),
        alt: "Demo <sample>".into(),
        ..DocumentSlice::default()
    }
}

fn fixture(resource: &[u8]) -> Document {
    let mut doc = Document::new(16, 16, ColorMode::Rgb, BitDepth::Eight);
    doc.image_resources =
        encode_image_resources(&[frame_image_resource(SLICES, "", resource)]).into();
    resolve(&mut doc);
    doc
}

#[test]
fn slice_metadata_survives_psd_save_and_reopen() {
    let original = current_slice();
    for data in [
        encode_v6(std::slice::from_ref(&original), (16, 16)).unwrap(),
        encode_v8(std::slice::from_ref(&original)),
    ] {
        let doc = fixture(&data);
        assert_eq!(doc.slices.len(), 1);
        assert_eq!(doc.slices[0].name, original.name);
        let reopened = read_psd(&write_psd(&doc).unwrap()).unwrap();
        assert_eq!(reopened.slices, doc.slices);
        assert_eq!(reopened.image_resources, doc.image_resources);

        let mut edited = reopened;
        edited.slices[0].rect.left += 1;
        let reopened = read_psd(&write_psd(&edited).unwrap()).unwrap();
        assert_eq!(reopened.slices, edited.slices);
    }
}

#[test]
fn slice_resource_edits_preserve_unmanaged_data() {
    let original = current_slice();
    let data = encode_v8(std::slice::from_ref(&original));
    let mut descriptor = Reader::new(&data[4..]);
    let mut descriptor = read_descriptor(&mut descriptor).unwrap();
    let DescValue::List(items) = item_mut(&mut descriptor, b"slices").expect("slice list") else {
        panic!("slice list type");
    };
    set_item(&mut items[0], b"future", DescValue::Long(42));
    items.push(DescValue::Bool(false));
    let payload = [8u32.to_be_bytes().to_vec(), write_descriptor(&descriptor)].concat();
    let mut doc = fixture(&payload);
    doc.slices[0].rect.left += 1;
    let edited = resources_for_output(&doc, doc.image_resources.to_vec()).unwrap();
    let blocks = decode_section(&edited).0;
    let mut reader = Reader::new(&blocks[0].data[4..]);
    let saved = read_descriptor(&mut reader).unwrap();
    let DescValue::List(items) = item(&saved, b"slices").expect("slice list") else {
        panic!("slice list type");
    };
    assert_eq!(item(&items[0], b"future"), Some(&DescValue::Long(42)));
    assert_eq!(items.get(1), Some(&DescValue::Bool(false)));

    let mut unsupported = encode_v6(&[original], (16, 16)).unwrap();
    unsupported.extend_from_slice(&[0xAA, 0xBB, 0xCC]);
    let mut doc = fixture(&unsupported);
    assert_eq!(doc.slices.len(), 1);
    let unchanged = resources_for_output(&doc, doc.image_resources.to_vec()).unwrap();
    assert_eq!(decode_section(&unchanged).0[0].data, unsupported);
    doc.slices[0].rect.left += 1;
    assert!(resources_for_output(&doc, doc.image_resources.to_vec()).is_err());
}
