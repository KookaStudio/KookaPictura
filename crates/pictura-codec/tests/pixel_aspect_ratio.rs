use pictura_codec::{
    decode_image_resources, document_pixel_aspect_ratio, encode_image_resources,
    frame_image_resource, read_psd, set_document_pixel_aspect_ratio, write_psb, write_psd,
};
use pictura_core::{BitDepth, ColorMode, Document};

#[test]
fn pixel_aspect_ratio_native_roundtrip() {
    let mut doc = read_psd(include_bytes!("fixtures/metadata.psd")).expect("fixture");
    let before = decode_image_resources(&doc);
    assert!(set_document_pixel_aspect_ratio(&mut doc, 1.21));
    assert!(!set_document_pixel_aspect_ratio(&mut doc, 1.21));

    for bytes in [write_psd(&doc).unwrap(), write_psb(&doc).unwrap()] {
        let back = read_psd(&bytes).unwrap();
        assert_eq!(document_pixel_aspect_ratio(&back), 1.21);
        assert_eq!((back.width, back.height), (doc.width, doc.height));
        let resources = decode_image_resources(&back);
        for resource in &before {
            assert!(resources.contains(resource));
        }
        let ratio = resources.iter().find(|r| r.id == 1064).unwrap();
        assert_eq!(&ratio.data[..4], &2u32.to_be_bytes());
    }
}

#[test]
fn pixel_aspect_ratio_defaults_and_legacy_resources() {
    let mut doc = Document::new(1, 1, ColorMode::Rgb, BitDepth::Eight);
    assert_eq!(document_pixel_aspect_ratio(&doc), 1.0);
    for (version, ratio, expected) in [
        (1u32, 0.91f64, 0.91),
        (2, 0.005, 0.005),
        (2, 101.0, 101.0),
        (3, 0.91, 1.0),
        (2, f64::NAN, 1.0),
    ] {
        let mut data = version.to_be_bytes().to_vec();
        data.extend_from_slice(&ratio.to_be_bytes());
        doc.image_resources =
            encode_image_resources(&[frame_image_resource(1064, "", &data)]).into();
        assert_eq!(document_pixel_aspect_ratio(&doc), expected);
    }
    doc.image_resources =
        encode_image_resources(&[frame_image_resource(1064, "", &2u32.to_be_bytes())]).into();
    assert_eq!(document_pixel_aspect_ratio(&doc), 1.0);
    assert!(!set_document_pixel_aspect_ratio(&mut doc, 0.0));
}
