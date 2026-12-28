//! `document/raw-smart-object` (#1466) on a minimal uncompressed DNG.

use super::*;
use crate::{
    apply_pictura_raw, clear_smart_filters, composite_rgba, replace_smart_object_contents,
};
use pictura_codec::FilterStep;
use pictura_core::{Channel, RawCrop};

const WIDTH: u32 = 16;
const HEIGHT: u32 = 12;

/// A TIFF field: its type, count and bytes.
type Field = (u16, usize, Vec<u8>);

/// A little-endian, single-IFD, 16-bit RGGB DNG with a smooth ramp, whose
/// camera RGB is linear ProPhoto.
fn raw_file() -> Vec<u8> {
    let long = |v: &[u32]| {
        (
            4u16,
            v.len(),
            v.iter().flat_map(|x| x.to_le_bytes()).collect(),
        )
    };
    let short = |v: &[u16]| {
        (
            3u16,
            v.len(),
            v.iter().flat_map(|x| x.to_le_bytes()).collect(),
        )
    };
    let byte = |v: &[u8]| (1u16, v.len(), v.to_vec());
    let ratio = |typ: u16, v: &[(i32, i32)]| {
        let bytes: Vec<u8> = v
            .iter()
            .flat_map(|(n, d)| [n.to_le_bytes(), d.to_le_bytes()].concat())
            .collect();
        (typ, v.len(), bytes)
    };
    let mut samples = Vec::new();
    for y in 0..HEIGHT {
        for x in 0..WIDTH {
            let v = 8000 + (x * 40000 / WIDTH) as u16 + (y * 9000 / HEIGHT) as u16;
            samples.extend(v.to_le_bytes());
        }
    }
    let matrix = pictura_color::chroma::xyz_d50_to_pro_photo();
    let matrix: Vec<(i32, i32)> = matrix
        .iter()
        .flatten()
        .map(|&v| ((v * 10000.0).round() as i32, 10000))
        .collect();
    let tags: Vec<(u16, Field)> = vec![
        (254, long(&[0])),
        (256, long(&[WIDTH])),
        (257, long(&[HEIGHT])),
        (258, short(&[16])),
        (259, short(&[1])),
        (262, short(&[32803])),
        (273, long(&[8])),
        (277, short(&[1])),
        (278, long(&[HEIGHT])),
        (279, long(&[samples.len() as u32])),
        (33421, short(&[2, 2])),
        (33422, byte(&[0, 1, 1, 2])),
        (50706, byte(&[1, 4, 0, 0])),
        (50708, (2, 9, b"Test Cam\0".to_vec())),
        (50721, ratio(10, &matrix)),
        (50728, ratio(5, &[(1, 1), (1, 1), (1, 1)])),
        (50778, short(&[23])),
    ];
    let ifd_at = 8 + samples.len() as u32;
    let mut blob_at = ifd_at + 2 + tags.len() as u32 * 12 + 4;
    let mut out = b"II*\0".to_vec();
    out.extend(ifd_at.to_le_bytes());
    out.extend(&samples);
    out.extend((tags.len() as u16).to_le_bytes());
    let mut blobs = Vec::new();
    for (tag, (typ, count, mut bytes)) in tags {
        out.extend(tag.to_le_bytes());
        out.extend(typ.to_le_bytes());
        out.extend((count as u32).to_le_bytes());
        if bytes.len() <= 4 {
            bytes.resize(4, 0);
            out.extend(bytes);
        } else {
            out.extend(blob_at.to_le_bytes());
            blob_at += bytes.len() as u32;
            blobs.extend(bytes);
        }
    }
    out.extend([0; 4]);
    out.extend(blobs);
    out
}

fn settings(temperature: f64, exposure: f64) -> PicturaRawSettings {
    let mut settings = PicturaRawSettings::default();
    settings.basic.temperature = Some(temperature);
    settings.basic.tint = Some(0.0);
    settings.basic.exposure = Some(exposure);
    settings
}

fn half_width_crop() -> RawCrop {
    RawCrop {
        x: 0.5,
        y: 0.0,
        width: 0.5,
        height: 1.0,
        angle_deg: 0.0,
    }
}

fn raw_source() -> RawSource {
    pictura_codec::decode_raw_source(&raw_file(), &ImageBudget::default()).expect("fixture decodes")
}

fn open(settings: &PicturaRawSettings) -> Document {
    open_raw_smart_object("shot", "shot.dng", raw_file(), raw_source(), settings).expect("opens")
}

/// The plain raw open's pixels at 8 bits: the oracle for the object's render.
fn plain_develop(settings: &PicturaRawSettings) -> PixelBuffer {
    develop_buffer(raw_source(), settings).expect("develops")
}

fn assert_shows(doc: &Document, expected: &PixelBuffer) {
    // The open and the edit seed the cache; the render has to reach the same
    // pixels from the payload.
    crate::purge_source_cache();
    let shown = composite_rgba(doc);
    assert_eq!(
        (shown.width, shown.height),
        (expected.width, expected.height)
    );
    assert_eq!(shown.data, expected.data);
}

fn object(doc: &Document) -> &SmartObject {
    doc.layers[0].smart_object().expect("smart object")
}

fn stored(doc: &Document) -> PicturaRawSettings {
    let filter = develop_filter(object(doc)).expect("develop filter");
    decode_pictura_raw_settings(&filter.options)
}

fn show_filter(doc: &mut Document, shown: bool) -> bool {
    pictura_codec::set_smart_filter_enabled(&mut doc.layers[0], 0, shown).is_ok()
}

fn reload(doc: &Document) -> Document {
    pictura_codec::read_psd(&pictura_codec::write_psd(doc).expect("writes")).expect("reads")
}

#[test]
fn raw_object_renders_the_develop() {
    let settings = settings(4000.0, 1.0);
    let doc = open(&settings);
    assert_eq!(
        (doc.width, doc.height, doc.depth),
        (16, 12, BitDepth::Eight)
    );
    assert_eq!(object(&doc).payload(), Some(raw_file().as_slice()));
    let expected = plain_develop(&settings);
    assert_ne!(
        expected.data,
        plain_develop(&PicturaRawSettings::default()).data
    );
    let seeded = composite_rgba(&doc);
    assert_eq!(seeded.data, expected.data);
    assert_shows(&doc, &expected);
}

#[test]
fn hiding_the_raw_filter_shows_as_shot() {
    let mut settings = settings(4000.0, 1.0);
    let mut doc = open(&settings);
    assert!(show_filter(&mut doc, false));
    assert_shows(&doc, &plain_develop(&PicturaRawSettings::default()));
    assert!(show_filter(&mut doc, true));
    assert_shows(&doc, &plain_develop(&settings));

    // A hidden crop still frames the layer; deleting it uncovers the rest.
    settings.tools.crop = Some(half_width_crop());
    let mut doc = open(&settings);
    assert_eq!(doc.width, 8);
    assert!(show_filter(&mut doc, false));
    let mut cropped = PicturaRawSettings::default();
    cropped.tools.crop = settings.tools.crop;
    assert_shows(&doc, &plain_develop(&cropped));
    assert!(clear_smart_filters(&mut doc, "0"));
    assert_eq!(doc.layers[0].rect.width(), 16);
    assert_eq!(doc.width, 8);
}

#[test]
fn filters_stack_over_the_raw_develop() {
    let settings = settings(4000.0, 0.5);
    let mut doc = open(&settings);
    let spec = pictura_filters::catalogue::descriptor("gaussian-blur").expect("catalogued");
    let step = FilterStep {
        kind: spec.id.to_string(),
        slots: spec.defaults(),
        resources: Vec::new(),
    };
    let blur = crate::smart_filter_record(&[step], false).expect("smart-capable");
    let expected = crate::apply_smart_filter_chain(
        &plain_develop(&settings),
        std::slice::from_ref(&blur),
        true,
    );
    assert_ne!(expected.data, plain_develop(&settings).data);
    assert!(crate::apply_smart_filter(&mut doc, "0", blur, None));
    assert_eq!(object(&doc).smart_filters.len(), 2);
    assert_shows(&doc, &expected);
}

#[test]
fn imported_raw_object_keeps_its_baked_pixels() {
    let mut doc = open(&settings(4000.0, 1.0));
    let mut adjust = PicturaRawSettings::default();
    adjust.basic.exposure = Some(1.0);
    pictura_codec::edit_layer(&mut doc.layers[0], |parts| {
        let so = parts.smart_object.as_mut().unwrap();
        so.smart_filters.clear();
        parts.channels = [0i16, 1, 2, -1]
            .into_iter()
            .map(|id| Channel {
                id,
                data: vec![if id < 0 { 255 } else { 77 }; (WIDTH * HEIGHT) as usize].into(),
            })
            .collect();
    });
    pictura_codec::attach_pictura_raw_filter(&mut doc.layers[0], &adjust, None).unwrap();
    let plane = (WIDTH * HEIGHT) as usize;
    let shown = composite_rgba(&doc);
    assert!(shown.data[..plane * 3].iter().all(|&v| v == 77));

    // An edit or a reset would lose settings this engine cannot read.
    let filters = object(&doc).smart_filters.clone();
    assert!(!apply_pictura_raw(
        &mut doc,
        "0",
        &settings(5000.0, 0.0),
        None
    ));
    assert!(!crate::can_reset_smart_object_transform(&doc, "0"));
    assert_eq!(object(&doc).smart_filters, filters);
    assert_eq!(composite_rgba(&doc).data, shown.data);
}

#[test]
fn deleted_raw_filter_can_be_edited_again() {
    let mut doc = open(&settings(4000.0, 1.0));
    assert!(crate::delete_smart_filter(&mut doc, "0", 0));
    let mut doc = reload(&doc);
    assert_shows(&doc, &plain_develop(&PicturaRawSettings::default()));
    let edited = settings(5000.0, 0.5);
    assert!(apply_pictura_raw(&mut doc, "0", &edited, None));
    assert_shows(&doc, &plain_develop(&edited));
}

#[test]
fn reedit_shows_a_hidden_filter_group() {
    let mut doc = reload(&open(&settings(4000.0, 1.0)));
    assert!(pictura_codec::set_smart_filters_enabled(&mut doc.layers[0], false).is_ok());
    assert_shows(&doc, &plain_develop(&PicturaRawSettings::default()));
    let edited = settings(5000.0, 0.5);
    assert!(apply_pictura_raw(&mut doc, "0", &edited, None));
    assert!(object(&doc).smart_filters_enabled);
    assert_shows(&doc, &plain_develop(&edited));
    assert_shows(&reload(&doc), &plain_develop(&edited));
}

#[test]
fn reset_transform_restores_the_developed_size() {
    let mut cropped = settings(4000.0, 0.0);
    cropped.tools.crop = Some(half_width_crop());
    let mut doc = open(&cropped);
    doc.layers[0].rect = PsdRect {
        top: 2,
        left: 1,
        bottom: 8,
        right: 5,
    };
    assert!(crate::can_reset_smart_object_transform(&doc, "0"));
    assert!(!crate::can_convert_smart_object_to_layers(&doc, "0"));
    assert!(crate::reset_smart_object_transform(&mut doc, "0"));
    assert_shows(&doc, &plain_develop(&cropped));
}

#[test]
fn reedit_crop_keeps_scale_and_centre() {
    let mut doc = open(&settings(4000.0, 0.0));
    doc.layers[0].rect = PsdRect {
        top: 2,
        left: 4,
        bottom: 8,
        right: 12,
    };
    let mut cropped = settings(4000.0, 0.0);
    cropped.tools.crop = Some(half_width_crop());
    assert!(apply_pictura_raw(&mut doc, "0", &cropped, None));
    assert_eq!(
        doc.layers[0].rect,
        PsdRect {
            top: 2,
            left: 6,
            bottom: 8,
            right: 10,
        }
    );
    assert_eq!((doc.width, doc.height), (16, 12));
}

#[test]
fn raw_object_round_trips_through_psd() {
    let mut settings = settings(4000.0, 1.0);
    settings.basic.contrast = Some(12.4);
    settings.tools.rotation = Some(1);
    let doc = open(&settings);
    assert_eq!((doc.width, doc.height), (12, 16));
    let back = reload(&doc);
    assert_eq!(object(&back).payload(), Some(raw_file().as_slice()));
    assert_eq!(object(&back).filename, "shot.dng");
    assert_eq!(stored(&back), stored(&doc));
    assert_shows(&back, &composite_rgba(&doc));
}

#[test]
fn reedit_after_reload_drops_the_crop() {
    let mut cropped = settings(4000.0, 1.0);
    cropped.tools.crop = Some(half_width_crop());
    let mut doc = reload(&open(&cropped));
    assert!(stored(&doc).tools.crop.is_some());
    let edited = settings(4000.0, 0.0);
    assert!(apply_pictura_raw(&mut doc, "0", &edited, None));
    assert_eq!(stored(&doc), stored(&open(&edited)));
    assert_eq!(doc.layers[0].rect.width(), 16);
    let back = reload(&doc);
    assert!(stored(&back).tools.crop.is_none());
    assert_eq!(object(&back).smart_filters.len(), 1);
}

#[test]
fn replacing_raw_contents_drops_the_raw_filter() {
    let mut doc = open(&settings(4000.0, 1.0));
    let white = Document::from_rgba("white", 4, 4, &[255; 64]);
    let psd = pictura_codec::write_psd(&white).unwrap();
    assert!(replace_smart_object_contents(&mut doc, "0", "white", &psd));
    assert!(object(&doc).smart_filters.is_empty());
    assert!(composite_rgba(&doc).data.iter().all(|&v| v == 255));
}
