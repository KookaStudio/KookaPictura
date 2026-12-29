use super::{
    count, error, expect, finish, utf16, Contour, ContourPoint, Diagnostic, Import, Kind, Library,
    PatternPixels, Payload, Preset, Reader, Shape, Style, MAX_LIBRARY_BYTES,
};
use crate::action_descriptor::{
    read_action_descriptor_from, ActionDescriptor, ActionKey, ActionValue,
};

pub(super) fn decode_shc(reader: &mut Reader<'_>) -> Result<Import, Diagnostic> {
    expect(reader, b"8BFS\0\x01", "unsupported SHC header")?;
    let length = reader.u32()?;
    let length = count(reader, length, 18)?;
    let mut out = Import::new(Kind::Contours);
    for _ in 0..length {
        let offset = reader.pos;
        let version = reader.u32()?;
        if !matches!(version, 1 | 2) {
            return Err(error(offset, "unsupported SHC contour version"));
        }
        let name = wide(reader)?;
        let size = reader.u16()?;
        let size = count(reader, size.into(), if version == 2 { 5 } else { 4 })?;
        let mut points = Vec::with_capacity(size);
        for _ in 0..size {
            let output = reader.u16()?;
            let input = reader.u16()?;
            points.push(ContourPoint {
                input,
                output,
                corner: false,
            });
        }
        if version == 2 {
            for point in &mut points {
                point.corner = reader.u8()? == 0;
            }
        }
        let input_min = reader.i32()?;
        let input_max = reader.i32()?;
        if points.len() < 2 || points.iter().any(|p| p.input > 255 || p.output > 255) {
            out.diagnostics.push(error(
                offset,
                format!("unsupported contour geometry in {name}"),
            ));
            continue;
        }
        push(
            &mut out,
            name,
            Payload::Contour(Contour {
                points,
                input_min,
                input_max,
            }),
        );
    }
    finish(reader)?;
    Ok(out)
}

pub(super) fn decode_csh(reader: &mut Reader<'_>) -> Result<Import, Diagnostic> {
    expect(reader, b"cush\0\0\0\x02", "unsupported CSH header")?;
    let length = reader.u32()?;
    let length = count(reader, length, 29)?;
    let mut out = Import::new(Kind::CustomShapes);
    for _ in 0..length {
        let offset = reader.pos;
        let size = reader.u32()? as usize;
        let name = utf16(reader, size)?;
        reader.skip(2 * (size % 2))?;
        let version = reader.u32()?;
        let size = reader.u32()? as usize;
        let mut body = Reader::new(reader.take(size)?);
        if version != 1 {
            out.diagnostics.push(error(
                offset,
                format!("unknown CSH record version in {name}"),
            ));
            continue;
        }
        let id_len = body.u8()? as usize;
        body.skip(id_len)?;
        let bounds = [body.i32()?, body.i32()?, body.i32()?, body.i32()?];
        let whole = body.remaining() / 26 * 26;
        let path_records = body.take(whole)?.to_vec();
        let shape = Shape {
            bounds,
            path_records,
        };
        if shape.paths().is_none_or(|p| p.is_empty()) || body.remaining() > 3 {
            out.diagnostics.push(error(
                offset,
                format!("invalid CSH path geometry in {name}"),
            ));
            continue;
        }
        push(&mut out, name, Payload::Shape(shape));
    }
    finish(reader)?;
    Ok(out)
}

pub(super) fn decode_pat(reader: &mut Reader<'_>) -> Result<Import, Diagnostic> {
    expect(reader, b"8BPT\0\x01", "unsupported PAT header")?;
    let length = reader.u32()?;
    let length = count(reader, length, 25)?;
    let mut out = Import::new(Kind::Patterns);
    let mut decoded = 0;
    for _ in 0..length {
        let offset = reader.pos;
        if reader.u32()? != 1 {
            return Err(error(offset, "unknown PAT record version"));
        }
        let mode = reader.u32()?;
        reader.skip(4)?;
        let name = wide(reader)?;
        let id_length = reader.u8()? as usize;
        reader.skip(id_length)?;
        if mode == 2 {
            crate::patterns::skip_indexed_palette(reader)?;
        }
        let version = reader.u32()?;
        let size = reader.u32()? as usize;
        reader.skip(size)?;
        let bytes = &reader.data[offset..reader.pos];
        let Some((_, pattern)) =
            crate::patterns::parse_named_pattern(bytes).filter(|_| version == 3)
        else {
            out.diagnostics
                .push(error(offset, format!("unsupported PAT record {name}")));
            continue;
        };
        decoded += pattern.rgba.len();
        if decoded > MAX_LIBRARY_BYTES {
            return Err(error(offset, "decoded patterns exceed the byte limit"));
        }
        out.library.entries.push(Preset {
            name,
            payload: Payload::Pattern(pattern),
            opaque: bytes.to_vec(),
        });
    }
    if reader.remaining() != 0 {
        out.diagnostics
            .push(error(reader.pos, "PAT trailer was not imported"));
    }
    Ok(out)
}

/// Write a standalone Adobe pattern library (`8BPT` version 1) from named
/// pattern entries. Colour-equal tiles become Grayscale records; every other
/// tile is written as RGB. The Virtual Memory Array declares Photoshop's 24
/// colour slots plus two alpha slots, and the trailing alpha slot is written
/// only when the tile is not fully opaque.
pub fn encode_pat(library: &Library) -> Result<Vec<u8>, Diagnostic> {
    if library.kind != Kind::Patterns {
        return Err(error(0, "expected a pattern export"));
    }
    let count = u32::try_from(library.entries.len()).map_err(|_| error(0, "too many patterns"))?;
    let mut out = b"8BPT\0\x01".to_vec();
    out.extend_from_slice(&count.to_be_bytes());
    let mut decoded = 0usize;
    for entry in &library.entries {
        let Payload::Pattern(pattern) = &entry.payload else {
            return Err(error(
                out.len(),
                format!("{} is not a pattern tile", entry.name),
            ));
        };
        let record = encode_pat_record(&entry.name, pattern)
            .ok_or_else(|| error(out.len(), format!("invalid pattern tile {}", entry.name)))?;
        decoded = decoded.saturating_add(pattern.rgba.len());
        if decoded > MAX_LIBRARY_BYTES {
            return Err(error(out.len(), "decoded patterns exceed the byte limit"));
        }
        out.extend_from_slice(&record);
        if out.len() > MAX_LIBRARY_BYTES {
            return Err(error(out.len(), "pattern library exceeds the byte limit"));
        }
    }
    Ok(out)
}

fn encode_pat_record(name: &str, pattern: &PatternPixels) -> Option<Vec<u8>> {
    let width = pattern.width;
    let height = pattern.height;
    let n = (width as usize).checked_mul(height as usize)?;
    if n == 0
        || n > crate::patterns::MAX_PATTERN_PIXELS
        || width > i16::MAX as u32
        || height > i16::MAX as u32
        || n.checked_mul(4)? != pattern.rgba.len()
    {
        return None;
    }
    let grayscale = pattern
        .rgba
        .as_chunks::<4>()
        .0
        .iter()
        .all(|pixel| pixel[0] == pixel[1] && pixel[1] == pixel[2]);
    let color_count = if grayscale { 1 } else { 3 };
    let id = if pattern.pattern_id.is_empty() {
        super::document_pattern_id(pattern)
    } else {
        pattern.pattern_id.clone()
    };
    let id = id.as_bytes();
    let id_len = u8::try_from(id.len()).ok()?;
    let mut out = Vec::new();
    be32(&mut out, 1);
    be32(&mut out, if grayscale { 1 } else { 3 });
    out.extend_from_slice(&(height as i16).to_be_bytes());
    out.extend_from_slice(&(width as i16).to_be_bytes());
    let units: Vec<u16> = name.encode_utf16().chain([0]).collect();
    be32(&mut out, units.len() as u32);
    for unit in units {
        out.extend_from_slice(&unit.to_be_bytes());
    }
    out.push(id_len);
    out.extend_from_slice(id);

    let mut list = Vec::new();
    for value in [0, 0, height, width] {
        be32(&mut list, value);
    }
    be32(&mut list, crate::patterns::PHOTOSHOP_COLOR_SLOTS as u32);
    for slot in 0..crate::patterns::PHOTOSHOP_COLOR_SLOTS {
        if slot < color_count {
            push_pattern_channel(&mut list, &pattern.rgba, slot, width, height);
        } else {
            be32(&mut list, 0);
        }
    }
    be32(&mut list, 0);
    if pattern
        .rgba
        .as_chunks::<4>()
        .0
        .iter()
        .all(|pixel| pixel[3] == 255)
    {
        be32(&mut list, 0);
    } else {
        push_pattern_channel(&mut list, &pattern.rgba, 3, width, height);
    }
    be32(&mut out, 3);
    be32(&mut out, list.len() as u32);
    out.extend_from_slice(&list);
    Some(out)
}

fn push_pattern_channel(
    list: &mut Vec<u8>,
    rgba: &[u8],
    component: usize,
    width: u32,
    height: u32,
) {
    let pixels = (width as usize) * (height as usize);
    be32(list, 1);
    be32(list, (23 + pixels) as u32);
    be32(list, 8);
    for value in [0, 0, height, width] {
        be32(list, value);
    }
    list.extend_from_slice(&8u16.to_be_bytes());
    list.push(0);
    list.extend(rgba.as_chunks::<4>().0.iter().map(|pixel| pixel[component]));
}

fn be32(out: &mut Vec<u8>, value: u32) {
    out.extend_from_slice(&value.to_be_bytes());
}

pub(super) fn decode_grd(reader: &mut Reader<'_>) -> Result<Import, Diagnostic> {
    expect(reader, b"8BGR\0\x05", "unsupported GRD header")?;
    let root = descriptor(reader)?;
    finish(reader)?;
    let mut out = Import::new(Kind::Gradients);
    for value in list(&root, b"GrdL").ok_or_else(|| error(6, "missing GRD gradient list"))? {
        let Some(gradient) = object(value)
            .and_then(|o| item(o, b"Grad"))
            .and_then(object)
        else {
            out.diagnostics
                .push(error(6, "unsupported GRD gradient record"));
            continue;
        };
        let name = named(gradient);
        if list(gradient, b"Clrs").is_none() || list(gradient, b"Trns").is_none() {
            out.diagnostics
                .push(error(6, format!("unsupported gradient type in {name}")));
            continue;
        }
        let mut usable = 0;
        if list(gradient, b"Clrs").unwrap().is_empty() {
            out.diagnostics
                .push(error(6, format!("no color stops in {name}")));
        }
        for stop in list(gradient, b"Clrs").unwrap() {
            let supported = object(stop).is_some_and(|stop| {
                number(stop, b"Lctn").is_some()
                    && match item(stop, b"Type") {
                        Some(ActionValue::Enumerated { value, .. })
                            if matches!(key_bytes(value), b"FrgC" | b"BckC") =>
                        {
                            true
                        }
                        Some(_) => item(stop, b"Clr ").and_then(object).is_some_and(|color| {
                            [b"Rd  ", b"Grn ", b"Bl  "]
                                .iter()
                                .all(|key| number(color, *key).is_some())
                        }),
                        None => false,
                    }
            });
            if supported {
                usable += 1;
            } else {
                out.diagnostics
                    .push(error(6, format!("unsupported color stop in {name}")));
            }
        }
        for stop in list(gradient, b"Trns").unwrap() {
            if !object(stop).is_some_and(|stop| {
                number(stop, b"Lctn").is_some() && number(stop, b"Opct").is_some()
            }) {
                out.diagnostics
                    .push(error(6, format!("unsupported opacity stop in {name}")));
            }
        }
        if usable > 0 {
            push(&mut out, name, Payload::Gradient(gradient.clone()));
        }
    }
    Ok(out)
}

pub(super) fn decode_asl(reader: &mut Reader<'_>) -> Result<Import, Diagnostic> {
    expect(reader, b"\0\x028BSL\0\x03", "unsupported ASL header")?;
    let pattern_len = reader.u32()? as usize;
    let pattern_bytes = reader.take(pattern_len)?;
    let length = reader.u32()?;
    let length = count(reader, length, 12)?;
    let mut out = Import::new(Kind::Styles);
    for _ in 0..length {
        let offset = reader.pos;
        let size = reader.u32()? as usize;
        let mut record = Reader::new(reader.take(size)?);
        let result = descriptor(&mut record).and_then(|identity| {
            let style = descriptor(&mut record)?;
            let effects = item(&style, b"Lefx").and_then(object).cloned();
            let blend_options = item(&style, b"blendOptions").and_then(object).cloned();
            if effects.is_none() && blend_options.is_none() {
                return Err(error(offset, "the style has no supported effects"));
            }
            Ok((
                named(&identity),
                Style {
                    effects,
                    blend_options,
                },
            ))
        });
        match result {
            Ok((name, style)) => {
                let mut opaque = Vec::new();
                let needs_patterns = style.effects.as_ref().is_some_and(|effect| {
                    item(effect, b"patternFill").is_some()
                        || item(effect, b"ebbl").is_some()
                        || item(effect, b"FrFX").is_some()
                });
                if needs_patterns {
                    let total = (out.library.entries.len() + 1).saturating_mul(pattern_bytes.len());
                    if total > MAX_LIBRARY_BYTES {
                        return Err(error(
                            offset,
                            "embedded style patterns exceed the byte limit",
                        ));
                    }
                    opaque.extend_from_slice(pattern_bytes);
                }
                out.library.entries.push(Preset {
                    name,
                    payload: Payload::Style(style),
                    opaque,
                });
            }
            Err(e) => out.diagnostics.push(error(offset, e.message)),
        }
    }
    finish(reader)?;
    Ok(out)
}

pub(super) fn style_patterns(bytes: &[u8]) -> Result<Vec<(String, PatternPixels)>, Diagnostic> {
    let mut reader = Reader::new(bytes);
    let mut patterns = Vec::new();
    let mut decoded = 0;
    while reader.remaining() != 0 {
        let length = reader.u32()? as usize;
        let record = reader.take(length)?;
        reader.skip((4 - length % 4) % 4)?;
        if let Some((name, pattern)) = crate::patterns::parse_named_pattern(record) {
            decoded += pattern.rgba.len();
            if decoded > MAX_LIBRARY_BYTES {
                return Err(error(
                    reader.pos,
                    "decoded style patterns exceed the byte limit",
                ));
            }
            patterns.push((name, pattern));
        }
    }
    Ok(patterns)
}

pub(super) fn decode_tpl(reader: &mut Reader<'_>) -> Result<Import, Diagnostic> {
    expect(reader, b"8BTP\0\0\0\x03", "unsupported TPL header")?;
    let sections = reader.u32()?;
    let sections = count(reader, sections, 12)?;
    let mut out = Import::new(Kind::Tools);
    for _ in 0..sections {
        let offset = reader.pos;
        let (key, bytes) = section(reader)?;
        if key != b"tptp" {
            if !bytes.is_empty() {
                out.diagnostics
                    .push(error(offset, "embedded TPL resources were not mapped"));
            }
            continue;
        }
        let mut tools = Reader::new(bytes);
        let length = tools.u32()?;
        let length = count(&tools, length, 16)?;
        for _ in 0..length {
            let name = wide(&mut tools)?;
            let name = name
                .strip_prefix("$$$/")
                .and_then(|n| n.split_once('='))
                .map_or(name.as_str(), |(_, n)| n)
                .to_string();
            let value = match descriptor(&mut tools) {
                Ok(value) => value,
                Err(error) => {
                    out.diagnostics
                        .push(super::error(offset + 12 + error.offset, error.message));
                    break;
                }
            };
            if !matches!(
                key_bytes(&value.class.id),
                b"paintbrushTool" | b"pencilTool"
            ) {
                out.diagnostics.push(error(
                    offset + 12 + tools.pos,
                    format!("unsupported tool in {name}"),
                ));
                continue;
            }
            let unmapped: Vec<_> = value
                .items
                .iter()
                .filter_map(|(key, _)| {
                    let key = key_bytes(key);
                    (!matches!(key, b"Opct" | b"Flw " | b"flow" | b"Brsh"))
                        .then(|| String::from_utf8_lossy(key))
                })
                .collect();
            if !unmapped.is_empty() {
                out.diagnostics.push(error(
                    offset + 12 + tools.pos,
                    format!("{name}: unsupported tool settings {}", unmapped.join(", ")),
                ));
            }
            push(&mut out, name, Payload::Tool(value));
        }
    }
    finish(reader)?;
    Ok(out)
}

pub(super) fn section<'a>(reader: &mut Reader<'a>) -> Result<(&'a [u8], &'a [u8]), Diagnostic> {
    expect(reader, b"8BIM", "invalid Photoshop preset section")?;
    let key = reader.take(4)?;
    let length = reader.u32()? as usize;
    let bytes = reader.take(length)?;
    if reader.remaining() > 0 && !reader.data[reader.pos..].starts_with(b"8BIM") {
        reader.skip((4 - length % 4) % 4)?;
    }
    Ok((key, bytes))
}

pub(super) fn descriptor(reader: &mut Reader<'_>) -> Result<ActionDescriptor, Diagnostic> {
    if reader.u32()? != 16 {
        return Err(error(
            reader.pos - 4,
            "unsupported preset descriptor version",
        ));
    }
    read_action_descriptor_from(reader, false).map_err(|e| error(e.offset, e.message))
}

pub fn key_bytes(key: &ActionKey) -> &[u8] {
    match key {
        ActionKey::Code(code) => code,
        ActionKey::String(text) => text,
    }
}

pub fn item<'a>(desc: &'a ActionDescriptor, key: &[u8]) -> Option<&'a ActionValue> {
    desc.items
        .iter()
        .find_map(|(id, value)| (key_bytes(id) == key).then_some(value))
}

pub fn object(value: &ActionValue) -> Option<&ActionDescriptor> {
    match value {
        ActionValue::Descriptor(desc) | ActionValue::GlobalObject(desc) => Some(desc),
        _ => None,
    }
}

pub fn list<'a>(desc: &'a ActionDescriptor, key: &[u8]) -> Option<&'a [ActionValue]> {
    match item(desc, key)? {
        ActionValue::List(values) => Some(values),
        _ => None,
    }
}

pub fn number(desc: &ActionDescriptor, key: &[u8]) -> Option<f64> {
    match item(desc, key)? {
        ActionValue::Integer(i) => Some(f64::from(*i)),
        ActionValue::Double(value) | ActionValue::UnitFloat { value, .. } if value.is_finite() => {
            Some(*value)
        }
        _ => None,
    }
}

pub(super) fn wide(reader: &mut Reader<'_>) -> Result<String, Diagnostic> {
    let size = reader.u32()? as usize;
    utf16(reader, size)
}

/// A preset's display name, without the NUL that ends Photoshop's strings.
pub(super) fn named(desc: &ActionDescriptor) -> String {
    let name = match item(desc, b"Nm  ") {
        Some(ActionValue::Text(name)) => name,
        _ => &desc.name,
    };
    name.trim_end_matches('\0').to_owned()
}

pub(super) fn push(report: &mut Import, name: String, payload: Payload) {
    report.library.entries.push(Preset {
        name,
        payload,
        opaque: Vec::new(),
    });
}
