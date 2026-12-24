use super::*;
use pictura_core::CrsSettings;
use std::path::PathBuf;

fn pascal(s: &str) -> Vec<u8> {
    let b = s.as_bytes();
    let mut v = vec![b.len() as u8];
    v.extend_from_slice(b);
    v
}

fn unicode(s: &str) -> Vec<u8> {
    let units: Vec<u16> = s.encode_utf16().collect();
    let mut v = (units.len() as u32).to_be_bytes().to_vec();
    for unit in units {
        v.extend_from_slice(&unit.to_be_bytes());
    }
    v
}

fn empty_descriptor() -> Vec<u8> {
    let mut d = Vec::new();
    d.extend_from_slice(&16u32.to_be_bytes());
    d.extend_from_slice(&0u32.to_be_bytes()); // name
    d.extend_from_slice(&0u32.to_be_bytes()); // classID key length
    d.extend_from_slice(b"null");
    d.extend_from_slice(&0u32.to_be_bytes()); // item count
    d
}

fn plld(uuid: &str) -> Vec<u8> {
    let mut v = b"plcL".to_vec();
    v.extend_from_slice(&3u32.to_be_bytes());
    v.extend_from_slice(&pascal(uuid));
    v
}

fn linked_layer(kind: &[u8; 4], version: u32, uuid: &str, filename: &str, data: &[u8]) -> Vec<u8> {
    let mut v = Vec::new();
    v.extend_from_slice(kind);
    v.extend_from_slice(&version.to_be_bytes());
    v.extend_from_slice(&pascal(uuid));
    v.extend_from_slice(&unicode(filename));
    v.extend_from_slice(b"8BPB");
    v.extend_from_slice(b"8BIM");
    v.extend_from_slice(&(data.len() as u64).to_be_bytes());
    v.push(0); // no open_file descriptor
    match kind {
        b"liFD" => v.extend_from_slice(data),
        b"liFE" => {
            v.extend_from_slice(&empty_descriptor());
            if version > 3 {
                v.extend_from_slice(&[0u8; 16]);
            }
            v.extend_from_slice(&0u64.to_be_bytes());
        }
        b"liFA" => v.extend_from_slice(&[0u8; 8]),
        _ => {}
    }
    if version >= 5 {
        v.extend_from_slice(&unicode("\0"));
    }
    if version >= 6 {
        v.extend_from_slice(&0f64.to_be_bytes());
    }
    if version >= 7 {
        v.push(0);
    }
    v
}

/// A document-level tagged block: exact length, padded externally to 4.
fn tagged(key: &[u8; 4], data: &[u8]) -> Vec<u8> {
    let mut v = b"8BIM".to_vec();
    v.extend_from_slice(key);
    v.extend_from_slice(&(data.len() as u32).to_be_bytes());
    v.extend_from_slice(data);
    v.extend_from_slice(&vec![0u8; (4 - data.len() % 4) % 4]);
    v
}

fn linked_list(blocks: &[Vec<u8>]) -> Vec<u8> {
    let mut v = Vec::new();
    for b in blocks {
        v.extend_from_slice(&(b.len() as u64).to_be_bytes());
        v.extend_from_slice(b);
        v.extend_from_slice(&vec![0u8; (4 - b.len() % 4) % 4]);
    }
    v
}

#[test]
fn cancelled_linked_psd_payload_stops_during_copy() {
    use pictura_core::job::{self, JobProgress};

    let input = vec![231; 100_003];
    let encoded = linked_layer(b"liFD", 4, "nested", "nested.psd", &input);
    let token = JobProgress::new();
    let cancelled = job::scope(&token, || {
        LINK_CHUNK_HOOK.with(|hook| {
            hook.set(Some(|completed| {
                assert_eq!(completed, 32 * 1024);
                job::current().expect("scoped linked payload").cancel();
            }))
        });
        let result = parse_linked_layer(&encoded);
        LINK_CHUNK_HOOK.with(|hook| hook.set(None));
        result
    });
    assert!(matches!(cancelled, Err(PsdError::Cancelled)));
    let decoded = parse_linked_layer(&encoded).unwrap();
    assert_eq!(decoded.payload.as_deref(), Some(input.as_slice()));
    assert_eq!(decoded.payload_digest, pictura_core::content_digest(&input));
}

fn config_layer(uuid: &str) -> Layer {
    crate::layer_from_parts(pictura_core::LayerParts {
        name: "L".into(),
        extra_blocks: vec![LayerBlock {
            key: *b"PlLd",
            data: plld(uuid).into(),
        }],
        ..Default::default()
    })
}

fn fnv1a(bytes: &[u8]) -> u64 {
    let mut h: u64 = 0xcbf2_9ce4_8422_2325;
    for &b in bytes {
        h ^= b as u64;
        h = h.wrapping_mul(0x100_0000_01b3);
    }
    h
}

#[test]
fn external_record_is_reported_without_embedded_payload() {
    let uuid = "11111111-2222-3333-4444-555555555555";
    let record = linked_layer(b"liFE", 3, uuid, "linked.psd", &[]);
    let section = tagged(b"lnk2", &linked_list(&[record]));

    let mut layers = LayerStack::from_layers(vec![config_layer(uuid)]);
    resolve_smart_objects(&mut layers, &section, false);
    let so = layers[0].smart_object().expect("resolved");
    assert_eq!(so.kind, SmartObjectKind::External);
    assert!(so.payload().is_none(), "external payload is not exposed");
    assert_eq!(so.filename, "linked.psd");
}

#[test]
fn config_without_matching_record_is_unresolved() {
    let mut layers =
        LayerStack::from_layers(vec![config_layer("aaaaaaaa-bbbb-cccc-dddd-eeeeeeeeeeee")]);
    resolve_smart_objects(&mut layers, &tagged(b"lnk2", &linked_list(&[])), false);
    let so = layers[0].smart_object().expect("resolved");
    assert_eq!(so.kind, SmartObjectKind::Unresolved);
    assert_eq!(so.uuid, "aaaaaaaa-bbbb-cccc-dddd-eeeeeeeeeeee");
    assert!(so.payload().is_none());
}

#[test]
fn embedded_record_exposes_payload() {
    let uuid = "99999999-8888-7777-6666-555555555555";
    let record = linked_layer(b"liFD", 7, uuid, "Layer 1.psb", b"8BPS\x00\x02raw");
    let section = tagged(b"lnk2", &linked_list(&[record]));

    let mut layers = LayerStack::from_layers(vec![config_layer(uuid)]);
    resolve_smart_objects(&mut layers, &section, false);
    let so = layers[0].smart_object().expect("resolved");
    assert_eq!(so.kind, SmartObjectKind::Embedded);
    assert_eq!(so.filename, "Layer 1.psb");
    assert_eq!(so.filetype, *b"8BPB");
    assert_eq!(so.creator, *b"8BIM");
    assert_eq!(so.payload(), Some(&b"8BPS\x00\x02raw"[..]));
}

#[test]
fn embedded_payload_with_crs_xmp_is_exposed() {
    let uuid = "12345678-1234-1234-1234-123456789abc";
    let xmp = b"<x:xmpmeta xmlns:x=\"adobe:ns:meta/\"><rdf:RDF \
xmlns:rdf=\"http://www.w3.org/1999/02/22-rdf-syntax-ns#\"><rdf:Description \
crs:Exposure2012=\"+0.50\"/></rdf:RDF></x:xmpmeta>";
    let record = linked_layer(b"liFD", 7, uuid, "raw.psb", xmp);
    let section = tagged(b"lnk2", &linked_list(&[record]));

    let mut layers = LayerStack::from_layers(vec![config_layer(uuid)]);
    resolve_smart_objects(&mut layers, &section, false);
    let so = layers[0].smart_object().expect("resolved");
    assert_eq!(so.kind, SmartObjectKind::Embedded);
    let crs = so.crs_xmp.as_ref().expect("crs xmp is exposed");
    assert!(
        crs.windows(4).any(|window| window == b"crs:"),
        "the packet carries a crs: property"
    );
    assert_eq!(
        so.crs,
        Some(CrsSettings {
            exposure: Some(0.5),
            ..Default::default()
        })
    );
}

#[test]
fn malformed_record_degrades_without_panic() {
    assert!(parse_linked_layers(&[0, 0, 0, 0, 0, 0, 0, 5, 1, 2, 3]).is_err());
    let section = tagged(b"lnk2", &[0, 0, 0, 0, 0, 0, 0, 5, 1, 2, 3]);
    assert!(collect_linked_records(&section, false).unwrap().is_empty());
}

#[test]
fn remove_linked_source_drops_one_record_and_preserves_the_rest() {
    let keep = "11111111-2222-3333-4444-555555555555";
    let drop = "99999999-8888-7777-6666-555555555555";
    let record_keep = linked_layer(b"liFD", 7, keep, "keep.psb", b"keep");
    let record_drop = linked_layer(b"liFD", 7, drop, "drop.psb", b"drop!");
    let unrelated = tagged(b"abcd", b"unrelated-bytes");
    let section = [
        tagged(b"lnk2", &linked_list(&[record_keep.clone(), record_drop])),
        unrelated.clone(),
    ]
    .concat();

    let cleaned = remove_linked_source(&section, drop, false).expect("a record was removed");
    let expected = [tagged(b"lnk2", &linked_list(&[record_keep])), unrelated].concat();
    assert_eq!(
        cleaned, expected,
        "survivor and unrelated block are byte-preserved"
    );

    assert!(
        !cleaned.windows(drop.len()).any(|w| w == drop.as_bytes()),
        "the removed uuid no longer appears"
    );
    let records = collect_linked_records(&cleaned, false).unwrap();
    assert_eq!(records.len(), 1);
    assert_eq!(records[0].uuid, keep);

    assert_eq!(remove_linked_source(&section, "no-such-uuid", false), None);
}

#[test]
fn remove_linked_source_copies_a_malformed_block_verbatim() {
    let drop = "99999999-8888-7777-6666-555555555555";
    let malformed = tagged(b"lnk2", &[0, 0, 0, 0, 0, 0, 0, 5, 1, 2, 3]);
    let good = tagged(
        b"lnk2",
        &linked_list(&[linked_layer(b"liFD", 7, drop, "drop.psb", b"drop")]),
    );
    let section = [malformed.clone(), good].concat();

    let cleaned = remove_linked_source(&section, drop, false).expect("the good block changed");
    assert!(
        cleaned.starts_with(&malformed),
        "a malformed block is copied byte-for-byte"
    );
}

#[test]
fn fixture_smart_object_resolves_embedded_payload() {
    let path =
        PathBuf::from(env!("CARGO_MANIFEST_DIR")).join("../../assets/test_with_smart_object01.psd");
    let Ok(bytes) = std::fs::read(&path) else {
        eprintln!("skipping: {} not found", path.display());
        return;
    };
    let doc = crate::read_psd(&bytes).expect("fixture parses");
    let layer = doc
        .layers
        .iter()
        .find(|l| l.name == "Layer 1")
        .expect("Layer 1 present");
    let so = layer.smart_object().expect("smart object resolved");
    assert_eq!(so.kind, SmartObjectKind::Embedded);
    assert!(!so.uuid.is_empty(), "authored uuid is present");
    assert_eq!(
        so.uuid,
        crate::smart_writer::author_uuid(so),
        "the uuid is the deterministic function of filename + payload"
    );
    assert_eq!(so.filename, "Layer 1.psb");
    assert_eq!(&so.filetype, b"8BPB");
    assert_eq!(&so.creator, b"8BIM");
    assert!(!so.config_descriptor.is_empty());
    assert!(so.smart_filters.is_empty(), "fixture 01 has no filterFX");

    let payload = so.payload().expect("embedded payload");
    assert_eq!(&payload[..4], b"8BPS");
    assert_eq!(payload[4], 0);
    assert_eq!(payload[5], 2, "version 2 embedded source");
    assert!(payload.len() > 8, "payload is a real (minimal) PSB");
    let payload_hash = fnv1a(payload);
    assert!(so.crs_xmp.is_none(), "fixture XMP carries no crs: property");

    // The preserved blocks must still re-emit and re-resolve: writing the
    // read document keeps the object intact byte-for-byte.
    let written = crate::write_psd(&doc).expect("fixture writes");
    let back = crate::read_psd(&written).expect("written fixture re-reads");
    let so2 = back
        .layers
        .iter()
        .find(|l| l.name == "Layer 1")
        .and_then(|l| l.smart_object())
        .expect("smart object survives a write");
    assert_eq!(so2.uuid, so.uuid);
    assert_eq!(so2.kind, SmartObjectKind::Embedded);
    assert_eq!(fnv1a(so2.payload().unwrap()), payload_hash);
}

#[test]
fn fixture_config_descriptor_survives_write() {
    let path =
        PathBuf::from(env!("CARGO_MANIFEST_DIR")).join("../../assets/test_with_smart_object01.psd");
    let Ok(bytes) = std::fs::read(&path) else {
        eprintln!("skipping: {} not found", path.display());
        return;
    };
    let doc = crate::read_psd(&bytes).expect("fixture parses");
    let original = doc
        .layers
        .iter()
        .find(|l| l.name == "Layer 1")
        .and_then(|l| l.smart_object())
        .expect("smart object resolved")
        .config_descriptor
        .clone();

    let back = crate::read_psd(&crate::write_psd(&doc).expect("fixture writes"))
        .expect("written fixture re-reads");
    let reread = back
        .layers
        .iter()
        .find(|l| l.name == "Layer 1")
        .and_then(|l| l.smart_object())
        .expect("smart object survives a write")
        .config_descriptor
        .clone();
    assert_eq!(reread, original, "config descriptor bytes are unchanged");
}

#[test]
fn fixture_camera_raw_filter_options_parse() {
    let path =
        PathBuf::from(env!("CARGO_MANIFEST_DIR")).join("../../assets/test_with_smart_object02.psd");
    let Ok(bytes) = std::fs::read(&path) else {
        eprintln!("skipping: {} not found", path.display());
        return;
    };
    let doc = crate::read_psd(&bytes).expect("fixture parses");
    let so = doc
        .layers
        .iter()
        .find(|l| l.name == "Layer 1 copy")
        .and_then(|l| l.smart_object())
        .expect("smart object resolved");

    assert_eq!(so.smart_filters.len(), 1, "exactly one smart filter");
    assert!(so.smart_filters_enabled, "the group is enabled by default");
    let filter = &so.smart_filters[0];
    assert_eq!(filter.filter_id, 2683);
    assert_eq!(filter.name, "Camera Raw Filter");
    assert!(filter.enabled);
    assert!(!filter.options.is_empty());

    let DescValue::Object { items, .. } =
        crate::camera_raw_options(&filter.options).expect("Fltr parses")
    else {
        panic!("Fltr is an object");
    };
    assert!(matches!(
        get_object_item(&items, b"Ex12"),
        Some(DescValue::Double(_))
    ));
    assert_eq!(get_object_item(&items, b"Cr12"), Some(&DescValue::Long(12)));
    assert_eq!(
        get_object_item(&items, b"Temp"),
        Some(&DescValue::Long(-30))
    );
    assert_eq!(get_object_item(&items, b"Vibr"), Some(&DescValue::Long(13)));
    assert_eq!(get_object_item(&items, b"Dhze"), Some(&DescValue::Long(14)));
}
