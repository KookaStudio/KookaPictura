//! The document's color samplers: image resources 1073 (version 3) and 1038
//! (the legacy version 1 copy Photoshop still writes beside it).
//!
//! 1073 is a version, a count, then per sampler 14 bytes: a 16-bit field, the
//! vertical and horizontal position as big-endian `f32` document pixels, a
//! signed colour-space code, and the readout depth. 1038 is a version, a count,
//! then per sampler the vertical and horizontal position in signed 1/32 pixel
//! and the colour-space code. Both store a sampler at its pixel centre.
//!
//! The layout is from black-box observation of Photoshop CC 2015 files (the
//! `psd-color-samplers` OpenSpec change's design); CS6 is assumed to match. ponytail: the 1073 record's leading field is always 14 in every
//! observed file and its meaning is unknown; it is written as 14.

use pictura_core::{
    Document, Marker, MarkerKind, SamplerReadout, SamplerSpace, MAX_COLOR_SAMPLERS,
};

use crate::image_resources::{decode_section, encode_image_resources, frame_image_resource};

const SAMPLERS: u16 = 1073;
const LEGACY_SAMPLERS: u16 = 1038;
const VERSION: u32 = 3;
const LEGACY_VERSION: u32 = 1;
const HEADER_LEN: usize = 8;
const RECORD_LEN: usize = 14;
const LEGACY_RECORD_LEN: usize = 10;

#[cfg(test)]
mod tests;

/// One stored sampler, positions in document pixels.
#[derive(Clone, Copy, Debug, PartialEq)]
struct Record {
    y: f64,
    x: f64,
    space: i16,
    depth: u16,
}

/// Photoshop's colour-space code for each sampler readout. Actual Color is the
/// "no space" code -1; Total Ink (12) is outside the published colour-space list.
const SPACE_CODES: [(SamplerSpace, i16); 7] = [
    (SamplerSpace::Actual, -1),
    (SamplerSpace::Rgb, 0),
    (SamplerSpace::Hsb, 1),
    (SamplerSpace::Cmyk, 2),
    (SamplerSpace::Lab, 7),
    (SamplerSpace::Grayscale, 8),
    (SamplerSpace::TotalInk, 12),
];

fn space_from_code(code: i16) -> SamplerSpace {
    SPACE_CODES
        .iter()
        .find(|(_, c)| *c == code)
        .map_or(SamplerSpace::Actual, |(space, _)| *space)
}

fn space_code(space: SamplerSpace) -> i16 {
    SPACE_CODES
        .iter()
        .find(|(s, _)| *s == space)
        .map_or(-1, |(_, code)| *code)
}

fn be_u16(bytes: &[u8]) -> u16 {
    u16::from_be_bytes([bytes[0], bytes[1]])
}

fn be_u32(bytes: &[u8]) -> u32 {
    u32::from_be_bytes([bytes[0], bytes[1], bytes[2], bytes[3]])
}

/// The records of a payload whose header carries `version`, each `record_len`
/// bytes and decoded by `decode`; `None` when the version differs or the
/// payload is shorter than its count.
fn decode_records(
    data: &[u8],
    version: u32,
    record_len: usize,
    decode: impl Fn(&[u8]) -> Record,
) -> Option<Vec<Record>> {
    if data.len() < HEADER_LEN || be_u32(data) != version {
        return None;
    }
    let count = be_u32(&data[4..8]) as usize;
    let body = &data[HEADER_LEN..];
    if body.len() / record_len < count {
        return None;
    }
    Some(
        body.chunks_exact(record_len)
            .take(count)
            .map(decode)
            .collect(),
    )
}

fn decode_samplers(data: &[u8]) -> Option<Vec<Record>> {
    decode_records(data, VERSION, RECORD_LEN, |r| Record {
        y: f64::from(f32::from_bits(be_u32(&r[2..6]))),
        x: f64::from(f32::from_bits(be_u32(&r[6..10]))),
        space: be_u16(&r[10..12]) as i16,
        depth: be_u16(&r[12..14]),
    })
}

fn decode_legacy_samplers(data: &[u8]) -> Option<Vec<Record>> {
    decode_records(data, LEGACY_VERSION, LEGACY_RECORD_LEN, |r| Record {
        y: f64::from(be_u32(&r[0..4]) as i32) / 32.0,
        x: f64::from(be_u32(&r[4..8]) as i32) / 32.0,
        space: be_u16(&r[8..10]) as i16,
        depth: 8,
    })
}

fn header(version: u32, count: usize) -> Vec<u8> {
    let mut out = Vec::with_capacity(HEADER_LEN + count * RECORD_LEN);
    out.extend_from_slice(&version.to_be_bytes());
    out.extend_from_slice(&(count as u32).to_be_bytes());
    out
}

fn encode_samplers(records: &[Record]) -> Vec<u8> {
    let mut out = header(VERSION, records.len());
    for r in records {
        out.extend_from_slice(&(RECORD_LEN as u16).to_be_bytes());
        out.extend_from_slice(&(r.y as f32).to_bits().to_be_bytes());
        out.extend_from_slice(&(r.x as f32).to_bits().to_be_bytes());
        out.extend_from_slice(&r.space.to_be_bytes());
        out.extend_from_slice(&r.depth.to_be_bytes());
    }
    out
}

fn encode_legacy_samplers(records: &[Record]) -> Vec<u8> {
    let mut out = header(LEGACY_VERSION, records.len());
    for r in records {
        for position in [r.y, r.x] {
            out.extend_from_slice(&((position * 32.0).round() as i32).to_be_bytes());
        }
        out.extend_from_slice(&r.space.to_be_bytes());
    }
    out
}

fn to_marker(r: &Record) -> Marker {
    Marker {
        x: r.x.floor() as i32,
        y: r.y.floor() as i32,
        readout: SamplerReadout {
            space: space_from_code(r.space),
            depth: match r.depth {
                16 => 16,
                32 => 32,
                _ => 8,
            },
        },
        ..Marker::default()
    }
}

fn to_record(m: &Marker) -> Record {
    Record {
        y: f64::from(m.y) + 0.5,
        x: f64::from(m.x) + 0.5,
        space: space_code(m.readout.space),
        depth: u16::from(m.readout.depth),
    }
}

/// The samplers `section` stores: `None` when it holds neither resource,
/// `Some(None)` when neither one it holds decodes. 1073 wins over 1038, and a
/// 1073 that does not decode falls back to 1038.
fn stored_records(section: &[u8]) -> Option<Option<Vec<Record>>> {
    let resources = decode_section(section).0;
    let find = |id| resources.iter().find(|r| r.id == id);
    let (current, legacy) = (find(SAMPLERS), find(LEGACY_SAMPLERS));
    if current.is_none() && legacy.is_none() {
        return None;
    }
    Some(
        current
            .and_then(|r| decode_samplers(&r.data))
            .or_else(|| legacy.and_then(|r| decode_legacy_samplers(&r.data))),
    )
}

/// Derive the document's samplers from its preserved image-resource section.
/// A malformed resource reads as no samplers.
pub(crate) fn resolve(doc: &mut Document) {
    let records = stored_records(&doc.image_resources)
        .flatten()
        .unwrap_or_default();
    doc.annotations.set_samplers(records.iter().map(to_marker));
}

/// `section` with 1073 and 1038 standing for the document's samplers. Returned
/// unchanged when the stored samplers already match them, so an unedited file
/// keeps its bytes, sub-pixel positions and records past the fourth included.
/// A stored resource that does not decode is kept while the document has no
/// samplers, so a newer layout survives an untouched save; placing a sampler
/// replaces it. Otherwise records past the fourth follow the document's
/// samplers; a document with no samplers writes neither resource.
pub(crate) fn resources_for_output(doc: &Document, section: Vec<u8>) -> Vec<u8> {
    let samplers = doc.annotations.markers(MarkerKind::ColorSampler);
    let stored = stored_records(&section);
    let unchanged = match &stored {
        None => samplers.is_empty(),
        Some(Some(records)) => {
            records.len().min(MAX_COLOR_SAMPLERS) == samplers.len()
                && records
                    .iter()
                    .map(to_marker)
                    .zip(samplers)
                    .all(|(a, b)| a == *b)
        }
        Some(None) => samplers.is_empty(),
    };
    if unchanged {
        return section;
    }
    let (resources, consumed) = decode_section(&section);
    let mut kept: Vec<_> = resources
        .into_iter()
        .filter(|r| r.id != SAMPLERS && r.id != LEGACY_SAMPLERS)
        .collect();
    if !samplers.is_empty() {
        let extras = stored
            .flatten()
            .map(|records| records.into_iter().skip(MAX_COLOR_SAMPLERS))
            .into_iter()
            .flatten();
        let records: Vec<Record> = samplers.iter().map(to_record).chain(extras).collect();
        kept.push(frame_image_resource(
            LEGACY_SAMPLERS,
            "",
            &encode_legacy_samplers(&records),
        ));
        kept.push(frame_image_resource(
            SAMPLERS,
            "",
            &encode_samplers(&records),
        ));
    }
    let mut out = encode_image_resources(&kept);
    out.extend_from_slice(&section[consumed..]);
    out
}
