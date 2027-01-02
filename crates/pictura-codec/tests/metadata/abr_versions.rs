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

fn legacy(version: u16) -> Vec<u8> {
    let mut bytes = [version.to_be_bytes(), 2u16.to_be_bytes()].concat();
    for kind in [1u16, 2] {
        let mut record = vec![0, 0, 0, 0, 0, 25];
        if version == 2 {
            record.extend_from_slice(&[0, 0, 0, 2, 0, 65, 0, 0]);
        }
        if kind == 1 {
            for field in [17i16, 75, -45, 80] {
                record.extend_from_slice(&field.to_be_bytes());
            }
        } else {
            record.extend_from_slice(&[0; 9]);
            for bound in [0u32, 0, 1, 2] {
                record.extend_from_slice(&bound.to_be_bytes());
            }
            record.extend_from_slice(&[0, 8, 0, 42, 255]);
        }
        bytes.extend_from_slice(&kind.to_be_bytes());
        bytes.extend_from_slice(&(record.len() as u32).to_be_bytes());
        bytes.extend(record);
    }
    bytes
}

#[test]
fn legacy_brush_records() {
    use pictura_codec::preset_library::{item, number, object};
    for version in [1, 2] {
        let mut bytes = legacy(version);
        let entries = decode(Kind::Brushes, Format::Abr, &bytes)
            .unwrap()
            .library
            .entries;
        let Payload::Procedural(settings) = &entries[0].payload else {
            panic!()
        };
        let tip = item(settings, b"Brsh").and_then(object).unwrap();
        assert_eq!(number(tip, b"Angl"), Some(-45.0));
        assert_eq!(number(tip, b"Hrdn"), Some(80.0));
        let Payload::Brush(sample) = &entries[1].payload else {
            panic!()
        };
        assert_eq!(sample.coverage, [42, 255]);
        assert_eq!(entries[1].name, if version == 2 { "A" } else { "Brush 2" });
        bytes.pop();
        assert!(decode(Kind::Brushes, Format::Abr, &bytes).is_err());
    }
}

#[test]
fn exchange_brushes() {
    use pictura_codec::preset_library::{encode_abr, encode_pat, item, number};
    let mut set = decode(Kind::Brushes, Format::Abr, &legacy(1))
        .unwrap()
        .library;
    set.entries.push(Preset {
        name: "Crayon ☼".into(),
        payload: Payload::Procedural(preset(
            "Old",
            object("dTips", vec![("softness", ActionValue::Integer(70))]),
        )),
        opaque: vec![],
    });
    let Payload::Procedural(settings) = &mut set.entries[2].payload else {
        panic!()
    };
    settings.items.push((
        super::bristle_presets::key("Txtr"),
        ActionValue::Descriptor(Box::new(object(
            "Ptrn",
            vec![("Idnt", ActionValue::Text(ID.into()))],
        ))),
    ));
    let pat = encode_pat(&Library {
        kind: Kind::Patterns,
        entries: vec![Preset {
            name: "Tile".into(),
            opaque: vec![],
            payload: Payload::Pattern(pictura_codec::PatternPixels {
                width: 2,
                height: 1,
                rgba: vec![12, 12, 12, 255, 91, 91, 91, 255],
                pattern_id: ID.into(),
            }),
        }],
    })
    .unwrap();
    let body = &pat[10..];
    let mut tile = (body.len() as u32).to_be_bytes().to_vec();
    tile.extend_from_slice(body);
    tile.resize(tile.len().next_multiple_of(4), 0);
    let mut encoded = encode_abr(&set).unwrap();
    section(&mut encoded, b"patt", &tile);
    assert_eq!(&encoded[..4], &[0, 10, 0, 1]);
    let mut invalid = encoded.clone();
    let mut malformed = vec![36];
    malformed.extend_from_slice(ID.as_bytes());
    malformed.resize(47, 0);
    for bound in [0u32, 0, 5000, 5000] {
        malformed.extend_from_slice(&bound.to_be_bytes());
    }
    malformed.extend_from_slice(&[0, 8, 255]);
    let mut record = (malformed.len() as u32).to_be_bytes().to_vec();
    record.extend(malformed);
    record.resize(record.len().next_multiple_of(4), 0);
    for _ in 0..6 {
        section(&mut invalid, b"samp", &record);
    }
    assert!(decode(Kind::Brushes, Format::Abr, &invalid).is_err());
    let read = decode(Kind::Brushes, Format::Abr, &encoded).unwrap();
    assert_eq!(read.diagnostics.len(), 1);
    assert!(read.diagnostics[0].message.contains("cannot be painted"));
    let exported = encode_abr(&read.library).unwrap();
    assert!(exported.windows(tile.len()).any(|data| data == tile));
    let rows = &read.library.entries;
    assert_eq!(rows.len(), 3);
    assert_eq!(rows[2].name, "Crayon ☼");
    let Payload::Brush(sample) = &rows[1].payload else {
        panic!()
    };
    assert_eq!(sample.coverage, [42, 255]);
    let Payload::Procedural(settings) = &rows[2].payload else {
        panic!()
    };
    let tip = item(settings, b"Brsh")
        .and_then(pictura_codec::preset_library::object)
        .unwrap();
    assert_eq!(number(tip, b"softness"), Some(70.0));
    let native = encode_native(&read.library).unwrap();
    assert_eq!(
        decode(Kind::Brushes, Format::Native, &native)
            .unwrap()
            .library,
        read.library
    );
}
