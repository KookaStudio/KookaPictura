//! Document-level Anno 2.1 text records (Adobe Photoshop File Formats,
//! Additional Layer Information). Keep foreign records and unedited data.

use crate::common::Reader;
use crate::engine_data::{decode_macroman, encode_macroman};
use crate::filter_effects::next_block;
use crate::write::write_tag_document;
use pictura_core::{Document, Marker, MarkerKind};

fn pascal<'a>(r: &mut Reader<'a>) -> Option<&'a [u8]> {
    let len = usize::from(r.u8().ok()?);
    let bytes = r.take(len).ok()?;
    r.skip((len + 1) % 2).ok()?;
    Some(bytes)
}

pub(crate) fn decode_text(bytes: &[u8]) -> Option<String> {
    if let Some(data) = bytes.strip_prefix(&[0xfe, 0xff]) {
        if !data.len().is_multiple_of(2) {
            return None;
        }
        let units = data
            .as_chunks::<2>()
            .0
            .iter()
            .copied()
            .map(u16::from_be_bytes);
        return char::decode_utf16(units).collect::<Result<_, _>>().ok();
    }
    Some(String::from_utf8_lossy(bytes).into_owned())
}

fn text_note(record: &[u8]) -> Option<Marker> {
    let mut r = Reader::new(record);
    if r.take(4).ok()? != b"txtA" {
        return None;
    }
    r.skip(4).ok()?;
    let y = r.i32().ok()?;
    let x = r.i32().ok()?;
    r.skip(24).ok()?;
    if r.u16().ok()? != 0 {
        return None;
    }
    let mut color = [0; 3];
    for component in &mut color {
        *component = (r.u16().ok()? >> 8) as u8;
    }
    r.skip(2).ok()?;
    let bytes = pascal(&mut r)?;
    let author = std::str::from_utf8(bytes)
        .map(str::to_owned)
        .unwrap_or_else(|_| decode_macroman(bytes));
    pascal(&mut r)?;
    pascal(&mut r)?;
    let size = r.u32().ok()?.checked_sub(4)?;
    let mut content = Reader::new(r.take(size as usize).ok()?);
    if content.take(4).ok()? != b"txtC" {
        return None;
    }
    let len = content.u32().ok()? as usize;
    let text = decode_text(content.take(len).ok()?)?;
    let text = if text.contains('\r') {
        text.replace("\r\n", "\n").replace('\r', "\n")
    } else {
        text
    };
    Some(Marker {
        x,
        y,
        color,
        author,
        text,
        ..Marker::default()
    })
}

#[derive(Default)]
struct Records<'a> {
    notes: Vec<Marker>,
    other: Vec<&'a [u8]>,
}

fn records(data: &[u8]) -> Option<Records<'_>> {
    let mut r = Reader::new(data);
    if r.u16().ok()? != 2 || r.u16().ok()? != 1 {
        return None;
    }
    let mut result = Records::default();
    for _ in 0..r.u32().ok()? {
        let start = r.pos;
        let size = r.u32().ok()?.checked_sub(4)? as usize;
        if size < 4 {
            return None;
        }
        let body = r.take(size).ok()?;
        if let Some(mut note) = text_note(body) {
            note.source_note = Some(body.into());
            result.notes.push(note);
        } else {
            result.other.push(&data[start..r.pos]);
        }
    }
    Some(result)
}

pub(crate) fn read(extra: &[u8], psb: bool) -> Vec<Marker> {
    let mut r = Reader::new(extra);
    let mut notes = Vec::new();
    while let Some((key, _, _, data)) = next_block(&mut r, psb) {
        if &key == b"Anno" {
            if let Some(decoded) = records(data) {
                notes.extend(decoded.notes);
            }
        }
    }
    notes
}

pub(crate) fn resolve(doc: &mut Document) {
    doc.annotations
        .set_notes(read(&doc.layer_section_extra, doc.is_psb));
}

fn write_author(out: &mut Vec<u8>, author: &str) {
    // Ambiguous byte sequences must still decode to the entered name.
    let bytes = encode_macroman(author)
        .filter(|b| std::str::from_utf8(&b[..b.len().min(255)]).is_err() || author.is_ascii());
    let bytes = bytes.as_deref().map_or_else(
        || &author.as_bytes()[..author.floor_char_boundary(255)],
        |b| &b[..b.len().min(255)],
    );
    out.push(bytes.len() as u8);
    out.extend_from_slice(bytes);
    if bytes.len().is_multiple_of(2) {
        out.push(0);
    }
}

fn write_text(out: &mut Vec<u8>, note: &Marker) {
    let length = 2 + 2 * note.text.encode_utf16().count() as u32;
    out.extend_from_slice(&(length + 12).to_be_bytes());
    out.extend_from_slice(b"txtC");
    out.extend_from_slice(&length.to_be_bytes());
    out.extend_from_slice(&[0xfe, 0xff]);
    // Photoshop stores paragraph breaks as carriage returns.
    out.extend(
        note.text
            .encode_utf16()
            .map(|unit| if unit == 10 { 13 } else { unit })
            .flat_map(u16::to_be_bytes),
    );
}

fn edit_record(note: &Marker, body: &[u8]) -> Option<Vec<u8>> {
    let old = text_note(body)?;
    let mut out = body.to_vec();
    if old == *note {
        return Some(out);
    }

    // Only the icon moves. Preserve its dimensions and the independent popup.
    for (offset, before, after) in [(8, old.y, note.y), (12, old.x, note.x)] {
        let end = i32::from_be_bytes(body[offset + 8..offset + 12].try_into().ok()?);
        let moved = i64::from(end) + i64::from(after) - i64::from(before);
        let moved = moved.clamp(i64::from(i32::MIN), i64::from(i32::MAX)) as i32;
        out[offset..offset + 4].copy_from_slice(&after.to_be_bytes());
        out[offset + 8..offset + 12].copy_from_slice(&moved.to_be_bytes());
    }
    for (i, component) in note.color.iter().enumerate() {
        if old.color[i] != *component {
            out[42 + i * 2..44 + i * 2].fill(*component);
        }
    }

    let mut r = Reader::new(body);
    r.skip(50).ok()?;
    pascal(&mut r)?;
    let author_end = r.pos;
    pascal(&mut r)?;
    pascal(&mut r)?;
    if old.text != note.text {
        let start = r.pos;
        let size = r.u32().ok()? as usize;
        let mut content = Vec::new();
        write_text(&mut content, note);
        out.splice(start..start + size, content);
    }
    if old.author != note.author {
        let mut author = Vec::new();
        write_author(&mut author, &note.author);
        out.splice(50..author_end, author);
    }
    Some(out)
}

fn encode(notes: &[Marker], other: &[&[u8]]) -> Vec<u8> {
    let mut out = vec![0, 2, 0, 1];
    out.extend_from_slice(&((notes.len() + other.len()) as u32).to_be_bytes());
    for note in notes {
        if let Some(record) = note
            .source_note
            .as_deref()
            .and_then(|b| edit_record(note, b))
        {
            out.extend_from_slice(&((record.len() + 4) as u32).to_be_bytes());
            out.extend_from_slice(&record);
            continue;
        }
        let start = out.len();
        out.extend_from_slice(b"\0\0\0\0txtA\0\x1c\0\x01");
        for side in [20, 200] {
            for n in [
                note.y,
                note.x,
                note.y.saturating_add(side),
                note.x.saturating_add(side),
            ] {
                out.extend_from_slice(&n.to_be_bytes());
            }
        }
        out.extend_from_slice(&[0, 0]);
        for component in note.color {
            out.extend_from_slice(&[component; 2]);
        }
        out.extend_from_slice(&[0, 0]);
        write_author(&mut out, &note.author);
        out.extend_from_slice(&[0; 4]);
        write_text(&mut out, note);
        let size = (out.len() - start) as u32;
        out[start..start + 4].copy_from_slice(&size.to_be_bytes());
    }
    for raw in other {
        out.extend_from_slice(raw);
    }
    out
}

pub(crate) fn update(extra: &mut Vec<u8>, doc: &Document, psb: bool) {
    let notes = doc.annotations.markers(MarkerKind::Note);
    let mut r = Reader::new(extra);
    let mut decoded = Records::default();
    let mut ranges = Vec::new();
    while let Some((key, start, end, data)) = next_block(&mut r, psb) {
        if &key == b"Anno" {
            if let Some(block) = records(data) {
                ranges.push(start..end);
                decoded.notes.extend(block.notes);
                decoded.other.extend(block.other);
            }
        }
    }
    if notes == decoded.notes {
        return;
    }
    let mut replacement = Vec::new();
    if !notes.is_empty() || !decoded.other.is_empty() {
        write_tag_document(
            &mut replacement,
            b"Anno",
            &encode(notes, &decoded.other),
            psb,
        );
    }
    for range in ranges.into_iter().rev() {
        extra.drain(range);
    }
    extra.splice(..0, replacement);
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::{read_psd, write_psd};
    use pictura_core::{BitDepth, ColorMode};

    #[test]
    fn psd_notes_round_trip() {
        let mut doc = Document::new(30, 20, ColorMode::Rgb, BitDepth::Eight);
        for x in [9, 5] {
            let i = doc.annotations.add(MarkerKind::Note, x, 3).unwrap();
            doc.annotations.set_note_text(i, "文\n📝");
            doc.annotations
                .set_note_options(i, "Åri".into(), [2, 78, 99]);
        }
        let bytes = write_psd(&doc).unwrap();
        assert!(bytes.windows(8).any(|s| s == b"8BIMAnno"));
        assert!(bytes.windows(8).any(|s| s == b"txtA\0\x1c\0\x01"));
        assert!(bytes.windows(6).any(|s| s == b"\xfe\xff\x65\x87\0\r"));
        let mut back = read_psd(&bytes).unwrap();
        assert_eq!(doc.annotations, back.annotations);
        back.annotations.clear(MarkerKind::Note);
        let cleared = read_psd(&write_psd(&back).unwrap()).unwrap();
        assert!(cleared.annotations.markers(MarkerKind::Note).is_empty());
    }

    #[test]
    fn preserve_note_records() {
        let note = Marker {
            author: "Zoë".into(),
            ..Marker::default()
        };
        let mut data = encode(&[note.clone(), note], &[]);
        let start = 8;
        let len = u32::from_be_bytes(data[8..12].try_into().unwrap()) as usize;
        for offset in [start, start + len] {
            let record = &mut data[offset..offset + len];
            record[8] = 1;
            record[28..32].copy_from_slice(&1234_i32.to_be_bytes());
            assert_eq!(&record[54..58], b"\x03Zo\x91");
            record[58..62].copy_from_slice(b"\x01N\x01D");
        }
        let mut notes = records(&data).unwrap().notes;
        assert_eq!(notes[0].author, "Zoë");
        notes[0].x = 25;
        notes[0].text = "changed".into();
        notes[0].color = [10, 20, 30];
        let saved = encode(&notes, &[]);
        let decoded = records(&saved).unwrap().notes;
        assert_eq!(decoded, notes);
        assert_eq!(&saved[start + 28..start + 32], &1234_i32.to_be_bytes());
        assert_eq!(&saved[start + 54..start + 62], b"\x03Zo\x91\x01N\x01D");
        assert!(saved.ends_with(&data[start + len..]));
        notes.remove(0);
        notes[0].author = "書".into();
        let changed = encode(&notes, &[]);
        assert_eq!(records(&changed).unwrap().notes, notes);
        assert_eq!(changed[start + 8], 1);
        assert!(changed.windows(4).any(|s| s == b"\x01N\x01D"));
    }

    #[test]
    fn truncated_notes_are_ignored() {
        let data = encode(&[Marker::default()], &[]);
        for cut in 0..data.len() {
            assert!(records(&data[..cut]).is_none());
        }
    }
}
