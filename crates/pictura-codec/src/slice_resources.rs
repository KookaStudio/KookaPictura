//! PSD image resource 1050, Adobe Photoshop File Formats, Slices resource format.

use pictura_core::{Document, DocumentSlice, PsdRect};

use crate::common::Reader;
use crate::descriptor::{read_descriptor, read_unicode_string, write_descriptor, DescValue};
use crate::image_resources::{decode_section, encode_image_resources, frame_image_resource};
use crate::PsdError;

const SLICES: u16 = 1050;
const MAX_RECORDS: usize = 10_000;

struct FlatRecord<'a> {
    model: Option<DocumentSlice>,
    raw: &'a [u8],
    prefix: &'a [u8],
    slice_type: &'a [u8],
    link_details: &'a [u8],
    suffix: &'a [u8],
}

enum Storage<'a> {
    Flat {
        header: &'a [u8],
        records: Vec<FlatRecord<'a>>,
        has_extension: bool,
    },
    Descriptor {
        version: u32,
        value: DescValue,
        has_extension: bool,
    },
}

struct Parsed<'a> {
    slices: Vec<DocumentSlice>,
    storage: Storage<'a>,
}

fn invalid() -> PsdError {
    PsdError::Unsupported("edited slices cannot preserve the existing PSD slice resource".into())
}

fn text(reader: &mut Reader<'_>) -> Result<String, PsdError> {
    let mut value = read_unicode_string(reader)?;
    value.truncate(value.trim_end_matches('\0').len());
    Ok(value)
}

fn flat_record<'a>(reader: &mut Reader<'a>, index: u32) -> Result<FlatRecord<'a>, PsdError> {
    let start = reader.pos;
    reader.take(8)?;
    let origin = reader.u32()?;
    if origin == 1 {
        reader.take(4)?;
    }
    let name_start = reader.pos;
    let name = text(reader)?;
    let name_end = reader.pos;
    let kind = reader.u32()?;
    let rect_start = reader.pos;
    let rect = PsdRect {
        left: reader.i32()?,
        top: reader.i32()?,
        right: reader.i32()?,
        bottom: reader.i32()?,
    };
    let url = text(reader)?;
    let url_end = reader.pos;
    let target = text(reader)?;
    let message = text(reader)?;
    let alt_start = reader.pos;
    let alt = text(reader)?;
    let alt_end = reader.pos;
    let _html = reader.u8()?;
    let cell_text = text(reader)?;
    reader.take(12)?;
    let end = reader.pos;
    let data = reader.data;
    let model = (origin != 0 && !rect.is_empty()).then_some(DocumentSlice {
        rect,
        name,
        url,
        alt,
        target,
        message,
        cell_text,
        no_image: kind != 1,
        resource_index: Some(index),
    });
    Ok(FlatRecord {
        model,
        raw: &data[start..end],
        prefix: &data[start..name_start],
        slice_type: &data[name_end..rect_start],
        link_details: &data[url_end..alt_start],
        suffix: &data[alt_end..end],
    })
}

fn parse(data: &[u8]) -> Result<Parsed<'_>, PsdError> {
    let mut reader = Reader::new(data);
    let version = reader.u32()?;
    match version {
        6 => {
            reader.take(16)?;
            text(&mut reader)?;
            let header = &data[..reader.pos];
            let count = reader.u32()?;
            if count as usize > MAX_RECORDS || count as usize > reader.remaining() / 69 {
                return Err(invalid());
            }
            let mut records = Vec::with_capacity(count as usize);
            let mut has_extension = false;
            for index in 0..count {
                records.push(flat_record(&mut reader, index)?);
                if reader.data[reader.pos..].starts_with(&16u32.to_be_bytes()) {
                    let mut probe = Reader::new(&reader.data[reader.pos..]);
                    if let Ok(value) = read_descriptor(&mut probe) {
                        if item(&value, b"slices").is_some() || item(&value, b"bounds").is_some() {
                            reader.pos += probe.pos;
                            has_extension = true;
                        }
                    }
                }
            }
            let slices = records
                .iter()
                .filter_map(|record| record.model.clone())
                .collect();
            Ok(Parsed {
                slices,
                storage: Storage::Flat {
                    header,
                    records,
                    has_extension: has_extension || reader.remaining() != 0,
                },
            })
        }
        7 | 8 => {
            let value = read_descriptor(&mut reader)?;
            let Some(DescValue::List(list)) = item(&value, b"slices") else {
                return Err(invalid());
            };
            if list.len() > MAX_RECORDS {
                return Err(invalid());
            }
            let slices = list
                .iter()
                .enumerate()
                .filter_map(|(index, row)| descriptor_slice(row, index as u32))
                .collect();
            Ok(Parsed {
                slices,
                storage: Storage::Descriptor {
                    version,
                    value,
                    has_extension: reader.remaining() != 0,
                },
            })
        }
        _ => Err(invalid()),
    }
}

fn object_items(value: &DescValue) -> &[(Vec<u8>, DescValue)] {
    match value {
        DescValue::Object { items, .. } => items,
        _ => &[],
    }
}

fn item<'a>(value: &'a DescValue, key: &[u8]) -> Option<&'a DescValue> {
    object_items(value)
        .iter()
        .find(|(id, _)| id == key)
        .map(|(_, v)| v)
}

fn item_mut<'a>(value: &'a mut DescValue, key: &[u8]) -> Option<&'a mut DescValue> {
    let DescValue::Object { items, .. } = value else {
        return None;
    };
    items.iter_mut().find(|(id, _)| id == key).map(|(_, v)| v)
}

fn set_item(value: &mut DescValue, key: &[u8], new_value: DescValue) {
    if let Some(old) = item_mut(value, key) {
        *old = new_value;
    } else if let DescValue::Object { items, .. } = value {
        items.push((key.to_vec(), new_value));
    }
}

fn object(class_id: &[u8]) -> DescValue {
    DescValue::Object {
        name: String::new(),
        class_id: class_id.to_vec(),
        items: Vec::new(),
    }
}

fn enum_value<'a>(value: &'a DescValue, key: &[u8]) -> Option<&'a [u8]> {
    match item(value, key)? {
        DescValue::Enum { value, .. } => Some(value),
        _ => None,
    }
}

fn descriptor_slice(row: &DescValue, index: u32) -> Option<DocumentSlice> {
    if enum_value(row, b"origin")? == b"autoGenerated" {
        return None;
    }
    let bounds = item(row, b"bounds")?;
    let edge = |key| match item(bounds, key)? {
        DescValue::Long(value) => Some(*value),
        _ => None,
    };
    let rect = PsdRect {
        left: edge(b"Left")?,
        top: edge(b"Top ")?,
        right: edge(b"Rght")?,
        bottom: edge(b"Btom")?,
    };
    if rect.is_empty() {
        return None;
    }
    let string = |keys: &[&[u8]]| {
        keys.iter()
            .find_map(|key| match item(row, key)? {
                DescValue::Text(value) => Some(value.trim_end_matches('\0').to_owned()),
                _ => None,
            })
            .unwrap_or_default()
    };
    Some(DocumentSlice {
        rect,
        name: string(&[b"Nm  ", b"name"]),
        url: string(&[b"url"]),
        alt: string(&[b"altTag"]),
        target: string(&[b"target", b"null"]),
        message: string(&[b"Msge", b"message"]),
        cell_text: string(&[b"cellText"]),
        no_image: enum_value(row, b"Type").is_some_and(|kind| kind != b"Img "),
        resource_index: Some(index),
    })
}

fn push_text(out: &mut Vec<u8>, text: &str) {
    out.extend_from_slice(&(text.encode_utf16().count() as u32).to_be_bytes());
    for unit in text.encode_utf16() {
        out.extend_from_slice(&unit.to_be_bytes());
    }
}

fn push_rect(out: &mut Vec<u8>, rect: PsdRect) {
    for coord in [rect.left, rect.top, rect.right, rect.bottom] {
        out.extend_from_slice(&coord.to_be_bytes());
    }
}

fn flat_slice(
    out: &mut Vec<u8>,
    slice: &DocumentSlice,
    id: u32,
    original: Option<&FlatRecord<'_>>,
) {
    if let Some(record) = original {
        out.extend_from_slice(record.prefix);
        push_text(out, &slice.name);
        out.extend_from_slice(record.slice_type);
        push_rect(out, slice.rect);
        push_text(out, &slice.url);
        out.extend_from_slice(record.link_details);
        push_text(out, &slice.alt);
        out.extend_from_slice(record.suffix);
    } else {
        for word in [id, 0, 2] {
            out.extend_from_slice(&word.to_be_bytes());
        }
        push_text(out, &slice.name);
        out.extend_from_slice(&((!slice.no_image) as u32).to_be_bytes());
        push_rect(out, slice.rect);
        for value in [&slice.url, &slice.target, &slice.message, &slice.alt] {
            push_text(out, value);
        }
        out.push(0);
        push_text(out, &slice.cell_text);
        out.extend_from_slice(&[0; 12]);
    }
}

fn ids_after_flat(records: &[FlatRecord<'_>]) -> Result<u32, PsdError> {
    records.iter().try_fold(1, |next, cell| {
        let id = Reader::new(cell.raw).u32()?;
        Ok(next.max(id.saturating_add(1)))
    })
}

fn write_flat(
    mut out: Vec<u8>,
    slices: &[DocumentSlice],
    records: &[FlatRecord<'_>],
) -> Result<Vec<u8>, PsdError> {
    let count = slices.len()
        + records
            .iter()
            .filter(|record| record.model.is_none())
            .count();
    out.extend_from_slice(&(count as u32).to_be_bytes());
    let mut next = ids_after_flat(records)?;
    for slice in slices {
        let original = slice
            .resource_index
            .and_then(|index| records.get(index as usize))
            .filter(|record| record.model.is_some());
        flat_slice(&mut out, slice, next, original);
        if original.is_none() {
            next = next.checked_add(1).ok_or_else(invalid)?;
        }
    }
    for record in records.iter().filter(|record| record.model.is_none()) {
        out.extend_from_slice(record.raw);
    }
    Ok(out)
}

fn encode_v6(slices: &[DocumentSlice], (width, height): (u32, u32)) -> Result<Vec<u8>, PsdError> {
    let mut out = Vec::new();
    for word in [6, 0, 0, height, width] {
        out.extend_from_slice(&word.to_be_bytes());
    }
    push_text(&mut out, "");
    write_flat(out, slices, &[])
}

fn enumerate_value(kind: &[u8], value: &[u8]) -> DescValue {
    DescValue::Enum {
        kind: kind.to_vec(),
        value: value.to_vec(),
    }
}

fn descriptor_row(slice: &DocumentSlice, id: i32, original: Option<DescValue>) -> DescValue {
    let mut row = original.unwrap_or_else(|| {
        let mut row = object(b"slice");
        set_item(&mut row, b"sliceID", DescValue::Long(id));
        set_item(&mut row, b"groupID", DescValue::Long(0));
        set_item(
            &mut row,
            b"origin",
            enumerate_value(b"ESliceOrigin", b"userGenerated"),
        );
        set_item(&mut row, b"Type", enumerate_value(b"ESliceType", b"Img "));
        row
    });
    if item(&row, b"bounds").is_none() {
        set_item(&mut row, b"bounds", object(b"Rct1"));
    }
    if let Some(bounds) = item_mut(&mut row, b"bounds") {
        for (key, coord) in [
            (b"Left", slice.rect.left),
            (b"Top ", slice.rect.top),
            (b"Rght", slice.rect.right),
            (b"Btom", slice.rect.bottom),
        ] {
            set_item(bounds, key, DescValue::Long(coord));
        }
    }
    for (keys, string) in [
        ([b"Nm  ".as_slice(), b"name".as_slice()], &slice.name),
        ([b"url".as_slice(), b"url".as_slice()], &slice.url),
        ([b"altTag".as_slice(), b"altTag".as_slice()], &slice.alt),
    ] {
        for key in keys {
            if item(&row, key).is_some() {
                set_item(&mut row, key, DescValue::Text(string.clone()));
            }
        }
        if !string.is_empty() && keys.iter().all(|key| item(&row, key).is_none()) {
            set_item(&mut row, keys[0], DescValue::Text(string.clone()));
        }
    }
    row
}

fn write_descriptor_slices(
    version: u32,
    mut value: DescValue,
    slices: &[DocumentSlice],
) -> Result<Vec<u8>, PsdError> {
    let Some(DescValue::List(records)) = item_mut(&mut value, b"slices") else {
        return Err(invalid());
    };
    let mut prior: Vec<Option<DescValue>> = std::mem::take(records).into_iter().map(Some).collect();
    let managed: Vec<bool> = prior
        .iter()
        .enumerate()
        .map(|(index, row)| {
            row.as_ref()
                .and_then(|row| descriptor_slice(row, index as u32))
                .is_some()
        })
        .collect();
    let mut next = prior
        .iter()
        .flatten()
        .fold(0i32, |next, row| match item(row, b"sliceID") {
            Some(DescValue::Long(id)) => next.max(*id),
            _ => next,
        });
    let mut updated = Vec::new();
    for slice in slices {
        let original = match slice.resource_index {
            Some(index) if managed.get(index as usize) == Some(&true) => {
                prior[index as usize].take()
            }
            Some(_) => return Err(invalid()),
            None => None,
        };
        if original.is_none() {
            next = next.checked_add(1).ok_or_else(invalid)?;
        }
        updated.push(descriptor_row(slice, next, original));
    }
    let mut updated = updated.into_iter();
    for (managed, row) in managed.into_iter().zip(prior) {
        if managed {
            records.extend(updated.next());
        } else {
            records.extend(row);
        }
    }
    records.extend(updated);
    let mut out = version.to_be_bytes().to_vec();
    out.extend_from_slice(&write_descriptor(&value));
    Ok(out)
}

pub(crate) fn resolve(doc: &mut Document) {
    doc.slices = decode_section(&doc.image_resources)
        .0
        .iter()
        .find(|resource| resource.id == SLICES)
        .and_then(|resource| parse(&resource.data).ok())
        .map_or_else(Vec::new, |parsed| parsed.slices);
}

pub(crate) fn resources_for_output(doc: &Document, section: Vec<u8>) -> Result<Vec<u8>, PsdError> {
    let (mut resources, consumed) = decode_section(&section);
    let at = resources.iter().position(|resource| resource.id == SLICES);
    let original = at.map(|index| parse(&resources[index].data));
    let payload = match original {
        None if doc.slices.is_empty() => return Ok(section),
        Some(Err(_)) if doc.slices.is_empty() => return Ok(section),
        Some(Ok(ref original)) if original.slices == doc.slices => return Ok(section),
        _ if doc.slices.len() > MAX_RECORDS => return Err(invalid()),
        None => encode_v6(&doc.slices, (doc.width, doc.height))?,
        Some(Ok(Parsed {
            storage:
                Storage::Flat {
                    header,
                    records,
                    has_extension: false,
                },
            ..
        })) => write_flat(header.to_vec(), &doc.slices, &records)?,
        Some(Ok(Parsed {
            storage:
                Storage::Descriptor {
                    version,
                    value,
                    has_extension: false,
                },
            ..
        })) => write_descriptor_slices(version, value, &doc.slices)?,
        _ => return Err(invalid()),
    };
    if let Some(index) = at {
        let name = resources[index].name.clone();
        resources[index] = frame_image_resource(SLICES, &name, &payload);
    } else {
        resources.push(frame_image_resource(SLICES, "", &payload));
    }
    let mut out = encode_image_resources(&resources);
    out.extend_from_slice(&section[consumed..]);
    Ok(out)
}

#[cfg(test)]
fn encode_v8(slices: &[DocumentSlice]) -> Vec<u8> {
    let mut value = object(b"null");
    set_item(&mut value, b"slices", DescValue::List(Vec::new()));
    write_descriptor_slices(8, value, slices).expect("fixture descriptor")
}

#[cfg(test)]
mod tests;
