//! Document-level Anno 2.1 text records (Adobe Photoshop File Formats,
//! Additional Layer Information). Keep foreign records and unedited data.

use crate::common::Reader;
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
    let author = String::from_utf8_lossy(pascal(&mut r)?).into_owned();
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
        if let Some(note) = text_note(body) {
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

fn encode(notes: &[Marker], other: &[&[u8]]) -> Vec<u8> {
    let mut out = vec![0, 2, 0, 1];
    out.extend_from_slice(&((notes.len() + other.len()) as u32).to_be_bytes());
    for note in notes {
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
        let len = note.author.floor_char_boundary(255);
        out.push(len as u8);
        out.extend_from_slice(&note.author.as_bytes()[..len]);
        if !out.len().is_multiple_of(2) {
            out.push(0);
        }
        out.extend_from_slice(&[0; 4]);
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
    fn truncated_notes_are_ignored() {
        let data = encode(&[Marker::default()], &[]);
        for cut in 0..data.len() {
            assert!(records(&data[..cut]).is_none());
        }
    }
}
