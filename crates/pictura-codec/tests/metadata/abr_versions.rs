//! ABR container versions, laid out as Photoshop's own exports are.

use super::bristle_presets::{object, preset};
use pictura_codec::action_descriptor::{write_action_descriptor, ActionValue};
use pictura_codec::preset_library::{
    decode, encode_native, Brush, Format, Kind, Library, Payload, Preset,
};

const ID: &str = "7e6cdda0-060f-11e6-8a24-a2d159eeb1c5";

fn section(out: &mut Vec<u8>, key: &[u8; 4], data: &[u8]) {
    out.extend_from_slice(b"8BIM");
    out.extend_from_slice(key);
    out.extend_from_slice(&(data.len() as u32).to_be_bytes());
    out.extend_from_slice(data);
    out.resize(out.len().next_multiple_of(4), 0);
}

fn library(major: u16, minor: u16) -> Vec<u8> {
    let mut sample = vec![ID.len() as u8];
    sample.extend_from_slice(ID.as_bytes());
    // Nonzero filler, so bounds read from the wrong offset are never valid.
    sample.resize(sample.len() + if minor == 1 { 10 } else { 264 }, 0xff);
    for bound in [5i32, 7, 7, 10] {
        sample.extend_from_slice(&bound.to_be_bytes());
    }
    sample.extend_from_slice(&[0, 8, 1]);
    // Two PackBits rows: a run of three, then three literals.
    sample.extend_from_slice(&[0, 2, 0, 4, 0xfe, 200, 2, 1, 2, 3]);
    let mut samples = (sample.len() as u32).to_be_bytes().to_vec();
    samples.extend(sample);
    samples.resize(samples.len().next_multiple_of(4), 0);

    let tip = object(
        "sampledBrush",
        vec![("sampledData", ActionValue::Text(format!("{ID}\0")))],
    );
    let brush = ActionValue::Descriptor(Box::new(preset("Smoke 1\0", tip)));
    let root = object("null", vec![("Brsh", ActionValue::List(vec![brush]))]);
    let mut desc = 16u32.to_be_bytes().to_vec();
    desc.extend(write_action_descriptor(&root, false));

    let mut out = [major.to_be_bytes(), minor.to_be_bytes()].concat();
    section(&mut out, b"samp", &samples);
    section(&mut out, b"patt", &[]);
    section(&mut out, b"desc", &desc);
    out
}

#[test]
fn abr_versions_decode_sampled_tips() {
    for major in [6, 7, 9, 10] {
        for minor in [1, 2] {
            let result = decode(Kind::Brushes, Format::Abr, &library(major, minor)).unwrap();
            assert!(
                result.diagnostics.is_empty(),
                "{major}.{minor}: {:?}",
                result.diagnostics
            );
            let [entry] = &result.library.entries[..] else {
                panic!("{major}.{minor}: {} brushes", result.library.entries.len())
            };
            assert_eq!(entry.name, "Smoke 1");
            let Payload::Brush(brush) = &entry.payload else {
                panic!("not a sampled brush")
            };
            assert_eq!((brush.width, brush.height), (3, 2));
            assert_eq!(brush.coverage, [200, 200, 200, 1, 2, 3]);
        }
    }
    for (major, minor) in [(6, 0), (6, 3), (8, 1), (11, 2)] {
        let failure = decode(Kind::Brushes, Format::Abr, &library(major, minor)).unwrap_err();
        assert!(failure
            .message
            .contains(&format!("version {major}.{minor}")));
    }
}

const MAGIC: &[u8] = b"KPPRESET\0\x01";

/// A one-brush native set whose payload is `tag`, the size, and `pixels`.
fn native_set(tag: u8, width: u32, height: u32, pixels: &[u8]) -> Vec<u8> {
    let settings = write_action_descriptor(&object("null", vec![]), false);
    let mut record = 3u32.to_be_bytes().to_vec();
    record.extend_from_slice(b"Tip");
    record.extend_from_slice(&0u32.to_be_bytes());
    record.push(tag);
    for value in [width, height, pixels.len() as u32] {
        record.extend_from_slice(&value.to_be_bytes());
    }
    record.extend_from_slice(pixels);
    record.extend_from_slice(&(settings.len() as u32).to_be_bytes());
    record.extend(settings);
    let mut out = MAGIC.to_vec();
    out.push(Kind::Brushes as u8);
    out.extend_from_slice(&1u32.to_be_bytes());
    out.extend_from_slice(&(record.len() as u32).to_be_bytes());
    out.extend(record);
    out
}

#[test]
fn native_brush_tips_are_compressed() {
    let coverage: Vec<u8> = (0..256 * 256).map(|i| (i / 256) as u8).collect();
    let library = Library {
        kind: Kind::Brushes,
        entries: vec![Preset {
            name: "Tip".into(),
            payload: Payload::Brush(Brush {
                width: 256,
                height: 256,
                coverage: coverage.clone(),
                settings: object("null", vec![]),
            }),
            opaque: Vec::new(),
        }],
    };
    let packed = encode_native(&library).unwrap();
    assert!(packed.len() < coverage.len() / 10, "{}", packed.len());
    let read = decode(Kind::Brushes, Format::Native, &packed).unwrap();
    assert_eq!(read.library, library);

    // Sets saved before compression hold the pixels as they are.
    let old = native_set(8, 256, 256, &coverage);
    let read = decode(Kind::Brushes, Format::Native, &old).unwrap();
    assert_eq!(read.library, library);
}

#[test]
fn native_brush_tips_reject_bad_compressed_data() {
    // An empty zlib stream, so the pixels never match the declared size.
    let empty = [0x78, 0x9c, 3, 0, 0, 0, 0, 1];
    for (width, height, pixels) in [
        (2, 2, &empty[..]),
        (2, 2, &b"not zlib"[..]),
        (0, 2, &empty[..]),
        (u32::MAX, u32::MAX, &empty[..]),
        (30_000, 30_000, &empty[..]),
    ] {
        let set = native_set(10, width, height, pixels);
        assert!(decode(Kind::Brushes, Format::Native, &set).is_err());
    }
}
