use std::collections::BTreeMap;

use crate::action_descriptor::{
    write_action_descriptor, ActionClass, ActionDescriptor, ActionKey, ActionValue,
};
use crate::read::decode_packbits;

use super::adobe::{descriptor, item, key_bytes, list, named, object, push, section};
use super::{
    error, finish, BristleSettings, Brush, Diagnostic, Import, Kind, Payload, Reader,
    MAX_LIBRARY_BYTES,
};

const MAX_SAMPLE_PIXELS: usize = 25_000_000;

pub(super) fn decode_abr(reader: &mut Reader<'_>) -> Result<Import, Diagnostic> {
    let version = (reader.u16()?, reader.u16()?);
    if matches!(version.0, 1 | 2) {
        return legacy(reader, version.0, version.1);
    }
    // The bytes between a sample's identifier and its bounds.
    let preamble = match version {
        (6 | 7 | 9 | 10, 1) => 10,
        (6 | 7 | 9 | 10, 2) => 264,
        (major, minor) => {
            return Err(error(0, format!("unsupported ABR version {major}.{minor}")));
        }
    };
    let mut report = Import::new(Kind::Brushes);
    let mut samples = Samples::default();
    let mut patterns = BTreeMap::new();
    let mut pattern_bytes = 0;
    let mut pattern_count = 0;
    let mut sections = 0;
    let mut description = None;
    while reader.remaining() > 0 {
        let offset = reader.pos;
        sections += 1;
        if sections > super::MAX_ENTRIES {
            return Err(error(offset, "too many ABR sections"));
        }
        let (key, bytes) = section(reader)?;
        match key {
            b"samp" => read_samples(bytes, offset + 12, preamble, &mut samples, &mut report)?,
            b"desc" if description.is_none() => description = Some((offset + 12, bytes)),
            b"patt" => {
                let mut records = Reader::new(bytes);
                while records.remaining() > 0 {
                    pattern_count += 1;
                    if pattern_count > super::MAX_ENTRIES {
                        return Err(error(offset, "too many ABR patterns"));
                    }
                    let length = records.u32()? as usize;
                    let data = records.take(length)?;
                    records.skip((4 - length % 4) % 4)?;
                    if let Some((_, pattern)) = crate::patterns::parse_named_pattern(data) {
                        pattern_bytes += pattern.rgba.len();
                        if pattern_bytes > MAX_LIBRARY_BYTES {
                            return Err(error(offset, "ABR textures exceed the byte limit"));
                        }
                        patterns.entry(pattern.pattern_id).or_insert(data);
                    } else {
                        report
                            .diagnostics
                            .push(error(offset, "unsupported ABR pattern"));
                    }
                }
            }
            _ if bytes.is_empty() => {}
            _ => report
                .diagnostics
                .push(error(offset, "ABR section is not applied")),
        }
    }
    let (offset, bytes) = description.ok_or_else(|| error(4, "missing ABR settings descriptor"))?;
    let mut reader = Reader::new(bytes);
    let root = descriptor(&mut reader)?;
    finish(&reader)?;
    let brushes = list(&root, b"Brsh").ok_or_else(|| error(offset, "missing ABR brush list"))?;
    if brushes.len() > super::MAX_ENTRIES {
        return Err(error(offset, "too many ABR brushes"));
    }
    let mut decoded = 0;
    for entry in brushes {
        let Some(brush) = object(entry) else {
            report
                .diagnostics
                .push(error(offset, "unsupported ABR brush descriptor"));
            continue;
        };
        let name = named(brush);
        if is_bristle(brush) {
            if bristle_settings(brush).is_none() {
                report.diagnostics.push(error(
                    offset,
                    format!("unsupported bristle tip settings in {name}"),
                ));
                continue;
            }
            report_retained(brush, &name, offset, &mut report);
            push(&mut report, name, Payload::Bristle(brush.clone()));
            continue;
        }
        if let Some(tip) = item(brush, b"Brsh").and_then(object) {
            let class = key_bytes(&tip.class.id);
            if matches!(
                class,
                b"computedBrush"
                    | b"computedBrushTool"
                    | b"dTips"
                    | b"erodibleBrush"
                    | b"airbrushTip"
            ) && [
                b"Dmtr".as_slice(),
                b"softness",
                b"Sftn",
                b"Shp ",
                b"shape",
                b"Hrdn",
            ]
            .iter()
            .any(|key| super::number(tip, key).is_some())
            {
                report_retained(brush, &name, offset, &mut report);
                push(&mut report, name, Payload::Procedural(brush.clone()));
                continue;
            }
        }
        let id = item(brush, b"Brsh")
            .and_then(object)
            .and_then(|tip| item(tip, b"sampledData"));
        let Some(ActionValue::Text(id)) = id else {
            report
                .diagnostics
                .push(error(offset, format!("no supported sampled tip in {name}")));
            continue;
        };
        let Some((width, height, mask)) = samples.tips.get(id.trim_end_matches('\0')) else {
            report.diagnostics.push(error(
                offset,
                format!("cannot resolve sampled tip for {name}"),
            ));
            continue;
        };
        decoded += mask.len();
        if decoded > MAX_LIBRARY_BYTES {
            return Err(error(offset, "decoded ABR presets exceed the byte limit"));
        }
        report_retained(brush, &name, offset, &mut report);
        push(
            &mut report,
            name,
            Payload::Brush(Brush {
                width: *width,
                height: *height,
                coverage: mask.clone(),
                settings: brush.clone(),
            }),
        );
    }
    for row in &mut report.library.entries {
        let settings = match &mut row.payload {
            Payload::Brush(tip) => &mut tip.settings,
            Payload::Bristle(settings) | Payload::Procedural(settings) => settings,
            _ => continue,
        };
        let Some(id) = texture_id(settings) else {
            continue;
        };
        let Some(record) = patterns.get(id) else {
            report.diagnostics.push(error(
                offset,
                format!("missing embedded texture for {}", row.name),
            ));
            continue;
        };
        decoded += record.len();
        if decoded > MAX_LIBRARY_BYTES {
            return Err(error(offset, "linked ABR resources exceed the byte limit"));
        }
        set(
            settings,
            ActionKey::String(TEXTURE_RECORD.to_vec()),
            // The ActionDescriptor reader bounds individual blobs at 1 MiB.
            ActionValue::List(
                record
                    .chunks(1 << 20)
                    .map(|chunk| ActionValue::RawData(chunk.to_vec()))
                    .collect(),
            ),
        );
        report.diagnostics.push(error(
            offset,
            format!(
                "embedded texture for {} is preserved but cannot be painted",
                row.name
            ),
        ));
    }
    Ok(report)
}

// Keep the original pattern body with each native row so selection, reordering
// and exporting a subset retain its UUID and pixel encoding.
const TEXTURE_RECORD: &[u8] = b"picturaTextureRecord";

fn texture_id(brush: &ActionDescriptor) -> Option<&str> {
    [b"Txtr".as_slice(), b"texture", b"Ptrn", b"pattern"]
        .into_iter()
        .filter_map(|key| item(brush, key))
        .find_map(|value| {
            let id = match value {
                ActionValue::Text(id) => id,
                _ => {
                    let texture = object(value)?;
                    let pattern = item(texture, b"Ptrn")
                        .or_else(|| item(texture, b"pattern"))
                        .and_then(object)
                        .unwrap_or(texture);
                    match item(pattern, b"Idnt").or_else(|| item(pattern, b"identifier"))? {
                        ActionValue::Text(id) => id,
                        _ => return None,
                    }
                }
            };
            Some(id.trim_end_matches('\0'))
        })
}

/// Report the options an import keeps in the descriptor but does not apply.
fn report_retained(brush: &ActionDescriptor, name: &str, offset: usize, report: &mut Import) {
    let advanced = brush.items.iter().any(|(key, value)| {
        matches!(value, ActionValue::Boolean(true))
            && key_bytes(key).starts_with(b"use")
            && !matches!(
                key_bytes(key),
                b"useTipDynamics"
                    | b"useScatter"
                    | b"useColorDynamics"
                    | b"usePaintDynamics"
                    | b"useBrushPose"
            )
    });
    let clumping = item(brush, b"Brsh")
        .and_then(object)
        .filter(|_| is_bristle(brush))
        .and_then(|tip| percent(tip, &[b"clumping"]))
        .is_some_and(|value| value != 0.0);
    if advanced || clumping {
        report.diagnostics.push(error(
            offset,
            format!("some advanced brush options in {name} are retained only"),
        ));
    }
}

fn is_bristle(brush: &ActionDescriptor) -> bool {
    item(brush, b"Brsh")
        .and_then(object)
        .is_some_and(|tip| key_bytes(&tip.class.id) == b"dBrush")
}

/// The bristle tip of a brush preset descriptor, or `None` when its tip is
/// another kind or lacks a usable shape or setting. Values are clamped to
/// Photoshop's ranges.
///
/// The class and key names are not documented by Adobe; the README lists the
/// public evidence. Each key is accepted in both its four-character and its
/// string form.
pub fn bristle_settings(brush: &ActionDescriptor) -> Option<BristleSettings> {
    if !is_bristle(brush) {
        return None;
    }
    let tip = item(brush, b"Brsh").and_then(object)?;
    let shape = [&b"Shp "[..], b"shape"]
        .iter()
        .find_map(|key| match item(tip, key) {
            Some(ActionValue::Integer(code)) => u8::try_from(*code).ok(),
            _ => None,
        })
        .filter(|code| *code <= 9)?;
    Some(BristleSettings {
        shape,
        density: percent(tip, &[b"Dnst", b"density"])?.clamp(0.0, 100.0),
        length: percent(tip, &[b"Lngt", b"length"])?.clamp(0.0, 500.0),
        thickness: percent(tip, &[b"thickness"])?.clamp(0.0, 200.0),
        stiffness: percent(tip, &[b"stiffness"])?.clamp(0.0, 100.0),
    })
}

/// The first of `keys` as a percentage: a percent unit or an integer as it is,
/// a bare or unitless float as a fraction of one.
fn percent(tip: &ActionDescriptor, keys: &[&[u8]]) -> Option<f64> {
    keys.iter()
        .find_map(|key| match item(tip, key)? {
            ActionValue::UnitFloat {
                unit: [b'#', b'P', b'r', b'c'],
                value,
            } => Some(*value),
            ActionValue::UnitFloat { value, .. } | ActionValue::Double(value) => {
                Some(*value * 100.0)
            }
            ActionValue::Integer(value) => Some(f64::from(*value)),
            _ => None,
        })
        .filter(|value| value.is_finite())
}

#[derive(Default)]
struct Samples {
    tips: BTreeMap<String, (u32, u32, Vec<u8>)>,
    records: usize,
    decoded: usize,
}

fn read_samples(
    bytes: &[u8],
    base: usize,
    preamble: usize,
    samples: &mut Samples,
    report: &mut Import,
) -> Result<(), Diagnostic> {
    let mut reader = Reader::new(bytes);
    while reader.remaining() != 0 {
        let offset = base + reader.pos;
        samples.records += 1;
        if samples.records > super::MAX_ENTRIES {
            return Err(error(offset, "too many ABR sample records"));
        }
        let length = reader.u32()? as usize;
        let mut entry = Reader::new(reader.take(length)?);
        reader.skip((4 - length % 4) % 4)?;
        let result = read_sample(&mut entry, preamble, &mut samples.decoded);
        match result {
            Ok((id, width, height, coverage)) => {
                samples.tips.entry(id).or_insert((width, height, coverage));
            }
            Err(e) if samples.decoded > MAX_LIBRARY_BYTES => return Err(e),
            Err(e) => report
                .diagnostics
                .push(error(offset + 4 + e.offset, e.message)),
        }
    }
    Ok(())
}

fn read_sample(
    reader: &mut Reader<'_>,
    preamble: usize,
    decoded: &mut usize,
) -> Result<(String, u32, u32, Vec<u8>), Diagnostic> {
    let id_len = reader.u8()? as usize;
    let id = std::str::from_utf8(reader.take(id_len)?)
        .map_err(|_| error(reader.pos, "invalid ABR sample identifier"))?
        .to_owned();
    reader.skip(preamble)?;
    let (width, height, coverage) = pixels(reader, false, decoded)?;
    Ok((id, width, height, coverage))
}

fn pixels(
    reader: &mut Reader<'_>,
    legacy: bool,
    decoded: &mut usize,
) -> Result<(u32, u32, Vec<u8>), Diagnostic> {
    let (top, left, bottom, right) = (reader.i32()?, reader.i32()?, reader.i32()?, reader.i32()?);
    let extent = |end: i32, start: i32| {
        end.checked_sub(start)
            .and_then(|v| u32::try_from(v).ok())
            .filter(|v| *v > 0)
    };
    let width = extent(right, left).ok_or_else(|| error(reader.pos, "invalid ABR width"))?;
    let height = extent(bottom, top).ok_or_else(|| error(reader.pos, "invalid ABR height"))?;
    let pixels = (width as usize)
        .checked_mul(height as usize)
        .filter(|n| *n <= MAX_SAMPLE_PIXELS)
        .ok_or_else(|| error(reader.pos, "ABR sample exceeds the pixel limit"))?;
    if reader.u16()? != 8 {
        return Err(error(reader.pos - 2, "unsupported ABR sample depth"));
    }
    // Charge even duplicate or malformed records before allocating a mask.
    *decoded += pixels;
    if *decoded > MAX_LIBRARY_BYTES {
        return Err(error(
            reader.pos,
            "ABR sample collection exceeds its limits",
        ));
    }
    let mut coverage = Vec::with_capacity(pixels);
    let mut remaining = height as usize;
    while remaining > 0 {
        let rows = if legacy {
            remaining.min(16384)
        } else {
            remaining
        };
        let size = rows * width as usize;
        match reader.u8()? {
            0 => coverage.extend_from_slice(reader.take(size)?),
            1 => {
                let lengths = reader.take(rows * 2)?;
                let start = coverage.len();
                coverage.resize(start + size, 0);
                for (&len, row) in lengths
                    .as_chunks::<2>()
                    .0
                    .iter()
                    .zip(coverage[start..].chunks_exact_mut(width as usize))
                {
                    decode_packbits(reader.take(u16::from_be_bytes(len) as usize)?, row)?;
                }
            }
            _ => return Err(error(reader.pos - 1, "unsupported ABR sample compression")),
        }
        remaining -= rows;
    }
    Ok((width, height, coverage))
}

fn descriptor_of(id: &[u8]) -> ActionDescriptor {
    ActionDescriptor {
        name: String::new(),
        class: ActionClass {
            name: String::new(),
            id: match id.try_into() {
                Ok(code) => ActionKey::Code(code),
                Err(_) => ActionKey::String(id.to_vec()),
            },
        },
        items: Vec::new(),
    }
}

fn set(desc: &mut ActionDescriptor, key: ActionKey, value: ActionValue) {
    desc.items.retain(|(k, _)| key_bytes(k) != key_bytes(&key));
    desc.items.push((key, value));
}

fn legacy(reader: &mut Reader<'_>, version: u16, count: u16) -> Result<Import, Diagnostic> {
    let mut report = Import::new(Kind::Brushes);
    let mut decoded = 0;
    for index in 0..super::count(reader, count.into(), 6)? {
        let offset = reader.pos;
        let kind = reader.u16()?;
        let size = reader.u32()? as usize;
        let mut record = Reader::new(reader.take(size)?);
        if !matches!(kind, 1 | 2) {
            report
                .diagnostics
                .push(error(offset, "unsupported legacy brush type"));
            continue;
        }
        record.skip(4)?;
        let spacing = record.u16()?;
        let name = if version == 2 && (kind == 2 || size > 14) {
            super::adobe::wide(&mut record)?
        } else {
            String::new()
        };
        let name = if name.is_empty() {
            format!("Brush {}", index + 1)
        } else {
            name
        };
        let mut settings = descriptor_of(b"brushPreset");
        let mut tip = if kind == 1 {
            descriptor_of(b"computedBrush")
        } else {
            descriptor_of(b"sampledBrush")
        };
        set(
            &mut tip,
            ActionKey::Code(*b"Spcn"),
            ActionValue::Integer(spacing.into()),
        );
        if kind == 1 {
            for code in [*b"Dmtr", *b"Rndn", *b"Angl", *b"Hrdn"] {
                let value = record.i16()?;
                set(
                    &mut tip,
                    ActionKey::Code(code),
                    ActionValue::Integer(value.into()),
                );
            }
        }
        set(
            &mut settings,
            ActionKey::Code(*b"Brsh"),
            ActionValue::Descriptor(Box::new(tip)),
        );
        let payload = if kind == 1 {
            Payload::Procedural(settings)
        } else {
            record.skip(9)?;
            let (width, height, coverage) = pixels(&mut record, true, &mut decoded)?;
            Payload::Brush(Brush {
                width,
                height,
                coverage,
                settings,
            })
        };
        push(&mut report, name, payload);
    }
    finish(reader)?;
    Ok(report)
}

fn tagged(out: &mut Vec<u8>, key: &[u8; 4], bytes: &[u8]) -> Result<(), Diagnostic> {
    if out.len() + bytes.len() + 15 > MAX_LIBRARY_BYTES {
        return Err(error(out.len(), "ABR exceeds the byte limit"));
    }
    out.extend_from_slice(b"8BIM");
    out.extend_from_slice(key);
    super::push_len(out, bytes.len())?;
    out.extend_from_slice(bytes);
    out.resize(out.len().next_multiple_of(4), 0);
    Ok(())
}

/// Best-effort ABR 10.1. The caller must resolve application-local built-ins.
pub fn encode_abr(library: &super::Library) -> Result<Vec<u8>, Diagnostic> {
    if library.kind != Kind::Brushes || library.entries.len() > super::MAX_ENTRIES {
        return Err(error(0, "invalid brush library"));
    }
    let mut samples = Vec::new();
    let mut patterns = BTreeMap::new();
    let mut pattern_bytes = 0;
    let mut entries = Vec::new();
    for (index, row) in library.entries.iter().enumerate() {
        let mut settings = match &row.payload {
            Payload::Bristle(desc) | Payload::Procedural(desc) => desc.clone(),
            Payload::Brush(brush) => {
                let n = brush.coverage.len();
                if n == 0
                    || n > MAX_SAMPLE_PIXELS
                    || brush.width.checked_mul(brush.height) != Some(n as u32)
                    || samples.len() + n + 73 > MAX_LIBRARY_BYTES
                {
                    return Err(error(index, "invalid ABR sample size"));
                }
                let id = format!("00000000-0000-4000-8000-{index:012x}");
                super::push_len(&mut samples, 66 + n)?;
                samples.push(36);
                samples.extend_from_slice(id.as_bytes());
                samples.extend_from_slice(&[0; 10]);
                for value in [0, 0, brush.height, brush.width] {
                    samples.extend_from_slice(&value.to_be_bytes());
                }
                samples.extend_from_slice(&[0, 8, 0]);
                samples.extend_from_slice(&brush.coverage);
                samples.resize(samples.len().next_multiple_of(4), 0);
                let mut desc = brush.settings.clone();
                let mut tip = item(&desc, b"Brsh")
                    .and_then(object)
                    .cloned()
                    .unwrap_or_else(|| descriptor_of(b"sampledBrush"));
                tip.class.id = ActionKey::String(b"sampledBrush".to_vec());
                set(
                    &mut tip,
                    ActionKey::String(b"sampledData".to_vec()),
                    ActionValue::Text(format!("{id}\0")),
                );
                set(
                    &mut desc,
                    ActionKey::Code(*b"Brsh"),
                    ActionValue::Descriptor(Box::new(tip)),
                );
                desc
            }
            _ => return Err(error(index, "unresolved brush preset")),
        };
        if let Some(pos) = settings.items.iter().position(|(key, value)| {
            key_bytes(key) == TEXTURE_RECORD && matches!(value, ActionValue::List(_))
        }) {
            let (_, ActionValue::List(chunks)) = settings.items.remove(pos) else {
                unreachable!()
            };
            let mut record = Vec::new();
            for chunk in chunks {
                let ActionValue::RawData(bytes) = chunk else {
                    return Err(error(index, "invalid texture record"));
                };
                if record.len() + bytes.len() > MAX_LIBRARY_BYTES {
                    return Err(error(index, "texture record exceeds the byte limit"));
                }
                record.extend(bytes);
            }
            let id = texture_id(&settings).ok_or_else(|| error(index, "missing texture ID"))?;
            if let Some(previous) = patterns.get(id) {
                if previous != &record {
                    return Err(error(index, "conflicting ABR texture IDs"));
                }
            } else {
                let (_, pattern) = crate::patterns::parse_named_pattern(&record)
                    .ok_or_else(|| error(index, "invalid ABR texture"))?;
                pattern_bytes += pattern.rgba.len();
                if pattern.pattern_id != id || pattern_bytes > MAX_LIBRARY_BYTES {
                    return Err(error(index, "invalid or oversized ABR texture set"));
                }
                patterns.insert(pattern.pattern_id, record);
            }
        }
        settings.class.id = ActionKey::String(b"brushPreset".to_vec());
        set(
            &mut settings,
            ActionKey::Code(*b"Nm  "),
            ActionValue::Text(format!("{}\0", row.name)),
        );
        entries.push(ActionValue::Descriptor(Box::new(settings)));
    }
    let mut root = descriptor_of(b"null");
    set(
        &mut root,
        ActionKey::Code(*b"Brsh"),
        ActionValue::List(entries),
    );
    let mut desc = 16u32.to_be_bytes().to_vec();
    desc.extend(write_action_descriptor(&root, false));
    let mut out = vec![0, 10, 0, 1];
    tagged(&mut out, b"samp", &samples)?;
    let mut textures = Vec::new();
    for record in patterns.values() {
        if textures.len() + record.len() + 7 > MAX_LIBRARY_BYTES {
            return Err(error(out.len(), "ABR textures exceed the byte limit"));
        }
        super::push_len(&mut textures, record.len())?;
        textures.extend_from_slice(record);
        textures.resize(textures.len().next_multiple_of(4), 0);
    }
    tagged(&mut out, b"patt", &textures)?;
    tagged(&mut out, b"desc", &desc)?;
    Ok(out)
}
