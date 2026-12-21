//! Photoshop styles library (`.asl`) export.

use super::{error, push_len, Diagnostic, Kind, Library, Payload, MAX_LIBRARY_BYTES};
use crate::action_descriptor::{
    write_action_descriptor, ActionClass, ActionDescriptor, ActionKey, ActionValue,
};
use crate::common::Reader;
use std::collections::HashSet;

/// Write a Photoshop styles library (version 2, `8BSL`, patterns sub-version
/// 3). Each style's retained pattern records are pooled into the patterns
/// block once per pattern identifier; each style record is padded to four
/// bytes with the padding counted in its length.
pub fn encode_asl(library: &Library) -> Result<Vec<u8>, Diagnostic> {
    if library.kind != Kind::Styles {
        return Err(error(0, "expected a styles export"));
    }
    let count = u32::try_from(library.entries.len()).map_err(|_| error(0, "too many styles"))?;
    let mut patterns = Vec::new();
    let mut seen = HashSet::new();
    let mut records = Vec::new();
    for (index, entry) in library.entries.iter().enumerate() {
        let Payload::Style(style) = &entry.payload else {
            return Err(error(0, format!("{} is not a layer style", entry.name)));
        };
        if style.effects.is_none() && style.blend_options.is_none() {
            return Err(error(0, format!("{} is not a layer style", entry.name)));
        }
        for record in pattern_records(&entry.opaque)
            .ok_or_else(|| error(0, format!("{} carries malformed patterns", entry.name)))?
        {
            let id = pattern_record_id(record)
                .ok_or_else(|| error(0, format!("{} carries malformed patterns", entry.name)))?;
            if seen.insert(id) {
                push_len(&mut patterns, record.len())?;
                patterns.extend_from_slice(record);
                patterns.resize(patterns.len().next_multiple_of(4), 0);
            }
        }
        let mut record = Vec::new();
        push_descriptor(&mut record, &identity(&entry.name, index));
        push_descriptor(&mut record, &style_descriptor(style));
        record.resize(record.len().next_multiple_of(4), 0);
        push_len(&mut records, record.len())?;
        records.extend_from_slice(&record);
        if patterns.len().saturating_add(records.len()) > MAX_LIBRARY_BYTES {
            return Err(error(0, "styles library exceeds the byte limit"));
        }
    }
    let mut out = b"\0\x028BSL\0\x03".to_vec();
    push_len(&mut out, patterns.len())?;
    out.extend_from_slice(&patterns);
    out.extend_from_slice(&count.to_be_bytes());
    out.extend_from_slice(&records);
    Ok(out)
}

/// The length-prefixed, four-byte-aligned pattern records a style retains.
fn pattern_records(bytes: &[u8]) -> Option<Vec<&[u8]>> {
    let mut reader = Reader::new(bytes);
    let mut records = Vec::new();
    while reader.remaining() != 0 {
        let length = reader.u32().ok()? as usize;
        records.push(reader.take(length).ok()?);
        reader
            .skip(((4 - length % 4) % 4).min(reader.remaining()))
            .ok()?;
    }
    Some(records)
}

/// A pattern record's identifier: version, mode, height and width, the
/// Unicode name, then the Pascal-string identifier.
fn pattern_record_id(record: &[u8]) -> Option<String> {
    let mut reader = Reader::new(record);
    reader.skip(12).ok()?;
    let units = reader.u32().ok()? as usize;
    reader.skip(units.checked_mul(2)?).ok()?;
    let length = reader.u8().ok()? as usize;
    let id = reader.take(length).ok()?;
    Some(String::from_utf8_lossy(id).into_owned())
}

fn push_descriptor(out: &mut Vec<u8>, desc: &ActionDescriptor) {
    out.extend_from_slice(&16u32.to_be_bytes());
    out.extend(write_action_descriptor(desc, false));
}

fn code(key: &[u8; 4]) -> ActionKey {
    ActionKey::Code(*key)
}

fn descriptor(class: ActionKey, items: Vec<(ActionKey, ActionValue)>) -> ActionDescriptor {
    ActionDescriptor {
        name: String::new(),
        class: ActionClass {
            name: String::new(),
            id: class,
        },
        items,
    }
}

fn identity(name: &str, index: usize) -> ActionDescriptor {
    descriptor(
        code(b"null"),
        vec![
            (code(b"Nm  "), ActionValue::Text(name.into())),
            (code(b"Idnt"), ActionValue::Text(style_id(name, index))),
        ],
    )
}

fn style_descriptor(style: &super::Style) -> ActionDescriptor {
    let mode = descriptor(
        code(b"null"),
        vec![
            (
                code(b"ClrS"),
                ActionValue::Enumerated {
                    kind: code(b"ClrS"),
                    value: code(b"RGBC"),
                },
            ),
            (code(b"Dpth"), ActionValue::Integer(8)),
        ],
    );
    let mut items = vec![(
        ActionKey::String(b"documentMode".to_vec()),
        ActionValue::Descriptor(Box::new(mode)),
    )];
    if let Some(effects) = &style.effects {
        items.push((
            code(b"Lefx"),
            ActionValue::Descriptor(Box::new(effects.clone())),
        ));
    }
    if let Some(blend_options) = &style.blend_options {
        items.push((
            ActionKey::String(b"blendOptions".to_vec()),
            ActionValue::Descriptor(Box::new(blend_options.clone())),
        ));
    }
    descriptor(code(b"Styl"), items)
}

/// A deterministic UUID-shaped identifier, so saving the same list twice
/// writes the same bytes.
fn style_id(name: &str, index: usize) -> String {
    use sha2::{Digest, Sha256};
    let mut hash = Sha256::new();
    hash.update((index as u64).to_be_bytes());
    hash.update(name.as_bytes());
    let hex: String = hash.finalize()[..16]
        .iter()
        .map(|b| format!("{b:02x}"))
        .collect();
    format!(
        "{}-{}-{}-{}-{}",
        &hex[..8],
        &hex[8..12],
        &hex[12..16],
        &hex[16..20],
        &hex[20..32]
    )
}
