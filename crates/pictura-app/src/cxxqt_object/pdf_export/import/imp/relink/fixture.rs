//! Synthetic linked-source fixtures for the Qt command and history tests.

use super::{safe_io, Document, QString};
use pictura_codec::{write_descriptor, DescValue};
use pictura_core::{
    BitDepth, Channel, ColorMode, FilterMask, LayerBlock, LayerParts, LayerStack,
    PicturaRawSettings, PsdRect, SmartObject, SmartObjectKind,
};

fn dict(items: impl IntoIterator<Item = (&'static [u8], DescValue)>) -> DescValue {
    DescValue::Object {
        name: String::new(),
        class_id: b"null".to_vec(),
        items: items
            .into_iter()
            .map(|(key, value)| (key.to_vec(), value))
            .collect(),
    }
}

fn unicode(out: &mut Vec<u8>, value: &str) {
    let units: Vec<_> = value.encode_utf16().chain([0]).collect();
    out.extend_from_slice(&(units.len() as u32).to_be_bytes());
    for unit in units {
        out.extend_from_slice(&unit.to_be_bytes());
    }
}

fn link_record(
    data: &mut Vec<u8>,
    id: &str,
    vector: bool,
    version: u32,
    recorded: Option<&str>,
    embedded: Option<&[u8]>,
) {
    let (name, filetype) = if embedded.is_some_and(|bytes| bytes.starts_with(b"8BPS\0\x02")) {
        ("source.psb", b"8BPB")
    } else if embedded.is_some() || recorded.is_some_and(|url| url.ends_with(".psd")) {
        ("source.psd", b"8BPS")
    } else if vector {
        ("missing.pdf", b"PDF ")
    } else {
        ("missing.png", b"PNG ")
    };
    let mut record = if embedded.is_some() { b"liFD" } else { b"liFE" }.to_vec();
    record.extend_from_slice(&version.to_be_bytes());
    record.push(id.len() as u8);
    record.extend_from_slice(id.as_bytes());
    unicode(&mut record, name);
    record.extend_from_slice(filetype);
    record.extend_from_slice(b"8BIM");
    record.extend_from_slice(&(embedded.map_or(0, <[u8]>::len) as u64).to_be_bytes());
    record.push(0);
    if let Some(payload) = embedded {
        record.extend_from_slice(payload);
    } else {
        let default = format!("file:///missing/{name}");
        let path = recorded.unwrap_or(&default).to_owned();
        record.extend_from_slice(&write_descriptor(&dict([
            (b"fullPath".as_slice(), DescValue::Text(path)),
            (b"relPath".as_slice(), DescValue::Text(name.to_owned())),
        ])));
        if version > 3 {
            record.extend_from_slice(&2000u32.to_be_bytes());
            record.extend_from_slice(&[1, 1, 0, 0]);
            record.extend_from_slice(&0f64.to_be_bytes());
        }
        record.extend_from_slice(&0u64.to_be_bytes());
    }
    data.extend_from_slice(&(record.len() as u64).to_be_bytes());
    data.extend_from_slice(&record);
    data.resize(data.len() + (4 - record.len() % 4) % 4, 0);
}

pub fn linked_source_fixture_for_test(
    path: &QString,
    recorded: &QString,
    independent: &QString,
    embedded: bool,
    version: u32,
    missing_preview: bool,
) -> bool {
    if !matches!(version, 2..=4) {
        return false;
    }
    let source = if embedded {
        let mut doc = Document::new(4, 4, ColorMode::Rgb, BitDepth::Eight);
        if doc
            .composite
            .edit_data(|data| data[32..48].fill(255))
            .is_err()
        {
            return false;
        }
        let bytes = if path.to_string().ends_with(".psb") {
            pictura_codec::write_psb(&doc)
        } else {
            pictura_codec::write_psd(&doc)
        };
        let Ok(bytes) = bytes else {
            return false;
        };
        Some(bytes)
    } else {
        None
    };
    let recorded = recorded.to_string();
    let independent = independent.to_string();
    fixture(
        path,
        false,
        false,
        version,
        (
            Some(&recorded),
            (!independent.is_empty()).then_some(independent.as_str()),
        ),
        source.as_deref(),
        missing_preview,
    )
}

pub fn relink_fixture_for_test(path: &QString, vector: bool, filter: bool) -> bool {
    fixture(path, vector, filter, 3, (None, None), None, false)
}

fn fixture(
    path: &QString,
    vector: bool,
    filter: bool,
    version: u32,
    recorded: (Option<&str>, Option<&str>),
    embedded: Option<&[u8]>,
    missing_preview: bool,
) -> bool {
    const SHARED: &str = "11111111-1111-4111-8111-111111111111";
    const SINGLE: &str = "22222222-2222-4222-8222-222222222222";
    let mut doc = Document::new(12, 4, ColorMode::Rgb, BitDepth::Eight);
    let path = path.to_string();
    let psb = path.ends_with(".psb");
    doc.is_psb = psb;
    let mut links = Vec::new();
    link_record(&mut links, SHARED, vector, version, recorded.0, embedded);
    link_record(&mut links, SINGLE, vector, 3, recorded.1, None);
    let mut extra = b"8BIMlnk2".to_vec();
    if psb {
        extra.extend_from_slice(&(links.len() as u64).to_be_bytes());
    } else {
        extra.extend_from_slice(&(links.len() as u32).to_be_bytes());
    }
    extra.extend_from_slice(&links);
    doc.layer_section_extra = extra.into();
    let sizes = if vector { (100, 50) } else { (4, 4) };
    doc.layers = LayerStack::from_layers(
        [SHARED, SHARED, SINGLE]
            .into_iter()
            .enumerate()
            .map(|(index, uuid)| {
                let rect = PsdRect {
                    left: index as i32 * 4,
                    top: 0,
                    right: index as i32 * 4 + 4,
                    bottom: 4,
                };
                let width = (b"Wdth".as_slice(), DescValue::Long(sizes.0));
                let height = (b"Hght".as_slice(), DescValue::Long(sizes.1));
                let descriptor = dict([
                    (b"Idnt".as_slice(), DescValue::Text(uuid.to_owned())),
                    (
                        b"PgNm".as_slice(),
                        DescValue::Long(if vector { 2 } else { 1 }),
                    ),
                    (b"Crop".as_slice(), DescValue::Text("mediaBox".to_owned())),
                    (b"Sz  ".as_slice(), dict([width, height])),
                ]);
                let mut config = b"soLD".to_vec();
                config.extend_from_slice(&4u32.to_be_bytes());
                config.extend_from_slice(&write_descriptor(&descriptor));
                config.resize(config.len().next_multiple_of(4), 0);
                let channels: Vec<Channel> = [0, 1, 2, -1]
                    .into_iter()
                    .zip([255, 0, 0, 255])
                    .map(|(id, value)| Channel {
                        id,
                        data: vec![value; 16].into(),
                    })
                    .collect();
                pictura_codec::layer_from_parts(LayerParts {
                    rect,
                    name: format!("Link {}", index + 1),
                    visible: true,
                    channels: if missing_preview && index == 1 {
                        Vec::new()
                    } else {
                        channels
                    },
                    extra_blocks: vec![LayerBlock {
                        key: *b"SoLd",
                        data: config.into(),
                    }],
                    ..LayerParts::default()
                })
            })
            .collect(),
    );
    if filter {
        let layer = &mut doc.layers[0];
        let mut object = SmartObject::default();
        object.kind = SmartObjectKind::External;
        object.uuid = SHARED.to_owned();
        object.filter_mask = Some(FilterMask {
            rect: layer.rect,
            data: [0, 0, 255, 255].repeat(4).into(),
        });
        pictura_codec::edit_layer(layer, |parts| parts.smart_object = Some(object));
        let mut settings = PicturaRawSettings::default();
        settings.mode.grayscale = Some(true);
        if pictura_codec::attach_pictura_raw_filter(layer, &settings, None).is_err() {
            return false;
        }
    }
    let saved = if psb {
        pictura_codec::write_psb(&doc)
    } else {
        pictura_codec::write_psd(&doc)
    };
    saved.is_ok_and(|bytes| safe_io::write_atomically(&path, &bytes, false).is_ok())
}
