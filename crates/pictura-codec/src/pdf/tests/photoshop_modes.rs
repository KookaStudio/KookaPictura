//! Photoshop's editing data for Indexed, Bitmap, and Duotone documents
//! (OpenSpec change `photoshop-pdf-remaining-editing-data`).

use pictura_core::Document;

use super::photoshop::{block_keys, both_psds, keys, preserve, private_stream, PRIVATE_KEYS};
use super::{bitmap_doc, indexed_doc, write};
use crate::pdf::import::objects::{decode_stream, Object, PdfObjects};
use crate::pdf::photoshop::split;
use crate::pdf::read::private_data;
use crate::pdf::{embedded_psd, photoshop_psd};

fn be16(b: &[u8], at: usize) -> u16 {
    u16::from_be_bytes([b[at], b[at + 1]])
}

/// A flat PSD with one raw plane and `color_mode_data`.
pub(super) fn flat_psd(
    mode: u16,
    width: u32,
    height: u32,
    color_mode_data: &[u8],
    plane: &[u8],
) -> Vec<u8> {
    let mut p = b"8BPS".to_vec();
    p.extend_from_slice(&1u16.to_be_bytes());
    p.extend_from_slice(&[0; 6]);
    p.extend_from_slice(&1u16.to_be_bytes());
    p.extend_from_slice(&height.to_be_bytes());
    p.extend_from_slice(&width.to_be_bytes());
    p.extend_from_slice(&8u16.to_be_bytes());
    p.extend_from_slice(&mode.to_be_bytes());
    p.extend_from_slice(&(color_mode_data.len() as u32).to_be_bytes());
    p.extend_from_slice(color_mode_data);
    p.extend_from_slice(&0u32.to_be_bytes());
    p.extend_from_slice(&0u32.to_be_bytes());
    p.extend_from_slice(&0u16.to_be_bytes());
    p.extend_from_slice(plane);
    p
}

/// Duotone Options for Black and an RGB red ink, both with linear curves.
pub(super) fn duotone_options() -> Vec<u8> {
    let mut d = vec![0u8; crate::duotone::DUOTONE_DATA_SIZE];
    d[0..2].copy_from_slice(&1u16.to_be_bytes());
    d[2..4].copy_from_slice(&2u16.to_be_bytes());
    d[16..18].copy_from_slice(&0xffffu16.to_be_bytes()); // ink 2: RGB red
    for (i, name) in ["Black", "Red Ink"].iter().enumerate() {
        d[44 + i * 64] = name.len() as u8;
        d[45 + i * 64..45 + i * 64 + name.len()].copy_from_slice(name.as_bytes());
    }
    for i in 0..4 {
        for k in 0..13 {
            let v: i16 = match (i < 2, k) {
                (true, 0) => 0,
                (true, 12) => 1000,
                _ => -1,
            };
            d[300 + i * 28 + k * 2..302 + i * 28 + k * 2].copy_from_slice(&v.to_be_bytes());
        }
    }
    d
}

/// A flat Duotone document as Pictura opens it from a PSD.
pub(super) fn duotone_doc() -> Document {
    let plane: Vec<u8> = (0..8u8).map(|v| v * 36).collect();
    crate::read::read_psd(&flat_psd(8, 4, 2, &duotone_options(), &plane)).expect("a Duotone PSD")
}

/// The first name of a colour space, itself or its array's first element, with
/// the device and ICC spaces one family: whether a profile is embedded is the
/// document's choice, not the layout's.
pub(super) fn space_family(file: &PdfObjects, space: &Object) -> String {
    let name = match file.resolve(space) {
        Object::Name(n) => String::from_utf8_lossy(n).into_owned(),
        Object::Array(items) => match file.resolve(&items[0]) {
            Object::Name(n) => String::from_utf8_lossy(n).into_owned(),
            _ => String::new(),
        },
        _ => String::new(),
    };
    match name.as_str() {
        "ICCBased" | "DeviceGray" | "DeviceRGB" | "DeviceCMYK" => "device".into(),
        _ => name,
    }
}

// pdf_photoshop_data_indexed
#[test]
fn pdf_photoshop_data_rebuilds_indexed() {
    let pdf = write(&indexed_doc(), &preserve());
    let file = PdfObjects::parse(&pdf).expect("parses");
    let private = private_data(&file, "AdobePhotoshop").expect("Photoshop's data");
    let mut expected_keys = PRIVATE_KEYS.map(String::from).to_vec();
    expected_keys.push("TransparentIndex".into());
    expected_keys.sort();
    assert_eq!(keys(private), expected_keys);
    assert_eq!(
        private.get("TransparentIndex").and_then(Object::as_int),
        Some(255)
    );
    let (_, blocks) = private_stream(&file, private, "StandardImageFileData");
    assert_eq!(
        block_keys(&blocks),
        ["FMsk"],
        "no layer blocks, as Photoshop"
    );
    let (composite, _) = private_stream(&file, private, "CompositeImage");
    let space = composite.get("ColorSpace").unwrap();
    assert_eq!(space_family(&file, space), "Indexed");

    let (pictura, adobe) = (embedded_psd(&pdf).unwrap(), photoshop_psd(&pdf).unwrap());
    assert_eq!(be16(&adobe, 24), 2, "Indexed header");
    let (expected, rebuilt) = (
        split(&pictura, 72.0, 0).unwrap(),
        split(&adobe, 72.0, 0).unwrap(),
    );
    assert_eq!(rebuilt.color_mode_data, expected.color_mode_data, "palette");
    assert_eq!(rebuilt.samples(), expected.samples(), "indices");
}

// pdf_photoshop_data_bitmap
#[test]
fn pdf_photoshop_data_rebuilds_bitmap() {
    let pdf = write(&bitmap_doc(), &preserve());
    let file = PdfObjects::parse(&pdf).expect("parses");
    let private = private_data(&file, "AdobePhotoshop").expect("Photoshop's data");
    let (_, blocks) = private_stream(&file, private, "StandardImageFileData");
    assert_eq!(block_keys(&blocks), ["FMsk"]);
    let Object::Stream(composite, _) = file.resolve(private.get("CompositeImage").unwrap()) else {
        panic!("a composite stream");
    };
    assert!(composite.get("Filter").unwrap().is_name("CCITTFaxDecode"));
    assert_eq!(
        composite.get("BitsPerComponent").and_then(Object::as_int),
        Some(1)
    );
    let parms = file.resolve_dict(composite.get("DecodeParms")).unwrap();
    assert_eq!(parms.get("K").and_then(Object::as_int), Some(-1));
    assert_eq!(parms.get("BlackIs1"), Some(&Object::Bool(false)));

    let (pictura, adobe) = both_psds(&bitmap_doc(), &preserve());
    assert_eq!((be16(&adobe, 22), be16(&adobe, 24)), (1, 0), "1-bit Bitmap");
    let (expected, rebuilt) = (
        crate::read::read_psd(&pictura).unwrap(),
        crate::read::read_psd(&adobe).unwrap(),
    );
    assert_eq!(rebuilt.composite, expected.composite, "the bits survive G4");
}

// pdf_photoshop_data_duotone
#[test]
fn pdf_photoshop_data_rebuilds_duotone() {
    let doc = duotone_doc();
    let pdf = write(&doc, &preserve());
    let file = PdfObjects::parse(&pdf).expect("parses");
    let private = private_data(&file, "AdobePhotoshop").expect("Photoshop's data");
    let (_, resources) = private_stream(&file, private, "ImageResources");
    let (found, _) = crate::image_resources::decode_section(&resources);
    let options = found
        .iter()
        .find(|r| r.id == 1018)
        .expect("Duotone options");
    assert_eq!(
        options.data,
        duotone_options()[2..],
        "the options without the version"
    );

    let (composite, _) = private_stream(&file, private, "CompositeImage");
    let Object::Array(indexed) = file.resolve(composite.get("ColorSpace").unwrap()) else {
        panic!("an array space");
    };
    assert!(indexed[0].is_name("Indexed"));
    let Object::Array(device_n) = file.resolve(&indexed[1]) else {
        panic!("a DeviceN base");
    };
    assert!(device_n[0].is_name("DeviceN"));
    let Object::Array(names) = file.resolve(&device_n[1]) else {
        panic!("colorant names");
    };
    let names: Vec<String> = names
        .iter()
        .map(|n| match n {
            Object::Name(n) => String::from_utf8_lossy(n).into_owned(),
            _ => String::new(),
        })
        .collect();
    assert_eq!(names, ["Black", "Red Ink", "None", "None", "None"]);
    let Object::Stream(dict, data) = file.resolve(&indexed[3]) else {
        panic!("a lookup stream");
    };
    let lookup = decode_stream(&file, dict, data).unwrap();
    assert_eq!(lookup.len(), 256 * 5);
    assert_eq!(&lookup[..5], &[255, 255, 0, 0, 0], "gray 0: both inks full");
    assert_eq!(
        &lookup[255 * 5..],
        &[0, 0, 255, 255, 255],
        "gray 255: paper"
    );

    let (pictura, adobe) = (embedded_psd(&pdf).unwrap(), photoshop_psd(&pdf).unwrap());
    assert_eq!(be16(&adobe, 24), 8, "Duotone header");
    let (expected, rebuilt) = (
        split(&pictura, 72.0, 0).unwrap(),
        split(&adobe, 72.0, 0).unwrap(),
    );
    assert_eq!(rebuilt.color_mode_data, duotone_options());
    assert_eq!(rebuilt.samples(), expected.samples());
    let reread = crate::read::read_psd(&adobe).expect("reads");
    assert_eq!(reread.source.mode(), Some(pictura_core::ColorMode::Duotone));
}

// pdf_photoshop_data_ceiling
#[test]
fn pdf_photoshop_data_leaves_multichannel_to_pictura() {
    let unparsed = crate::read::read_psd(&flat_psd(8, 2, 1, b"Duo!", &[10, 20])).unwrap();
    let pdf = write(&unparsed, &preserve());
    assert!(embedded_psd(&pdf).is_some());
    assert!(
        photoshop_psd(&pdf).is_none(),
        "Duotone options that do not parse: no Adobe data"
    );
    // Photoshop offers no Photoshop PDF for Multichannel, and neither does Pictura.
    let multichannel = crate::read::read_psd(&flat_psd(7, 2, 1, &[], &[10, 20])).unwrap();
    let refused = crate::pdf::write_pdf(
        &multichannel,
        multichannel.composite.buffer(),
        &preserve(),
        &super::env(),
    );
    assert!(refused.is_err());
}
