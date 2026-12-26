use std::collections::HashSet;

use pictura_core::Marker;

use super::images::{collect_pages, number, page_rect, PageEntry};
use super::objects::{Dict, Object, PdfObjects, Unlock};
use super::PdfRect;

/// Map page text annotations into the pixel coordinate system of a rendered
/// crop. The PSD editing path already has its own notes.
pub fn page_notes(
    bytes: &[u8],
    password: &str,
    page: u32,
    area: PdfRect,
    size: (u32, u32),
) -> Vec<Marker> {
    let read = || {
        let mut file = PdfObjects::parse(bytes)?;
        if file.encrypted() && !matches!(file.decrypt(password), Unlock::Open) {
            return None;
        }
        let catalog = file.resolve_dict(file.trailer.get("Root"))?;
        let mut pages = Vec::new();
        collect_pages(
            &file,
            catalog.get("Pages")?,
            Default::default(),
            &mut pages,
            &mut HashSet::new(),
            0,
        );
        let entry = pages.get(page.checked_sub(1)? as usize)?;
        let Object::Array(annotations) = file.resolve(entry.annots.as_ref()?) else {
            return None;
        };
        let mut notes = Vec::new();
        let mut seen = HashSet::new();
        // Many annotations can reference the same large indirect string.
        let mut remaining = crate::ImageBudget::default().max_alloc_bytes;
        for annotation in annotations {
            if let Object::Ref(id) = annotation {
                if !seen.insert(*id) {
                    continue;
                }
            }
            if let Some(dict) = file.resolve(annotation).dict() {
                if let Some(marker) = note(&file, dict, entry, area, size) {
                    remaining = remaining.checked_sub(
                        (marker.text.len() + marker.author.len() + std::mem::size_of::<Marker>())
                            as u64,
                    )?;
                    notes.push(marker);
                }
            }
        }
        Some(notes)
    };
    read().unwrap_or_default()
}

fn note(
    file: &PdfObjects,
    dict: &Dict,
    page: &PageEntry,
    area: PdfRect,
    size: (u32, u32),
) -> Option<Marker> {
    if !file.resolve(dict.get("Subtype")?).is_name("Text") {
        return None;
    }
    let string = |key| match file.resolve(dict.get(key)?) {
        Object::Str(bytes) => annotation_string(bytes),
        _ => None,
    };
    let rect = page_rect(file, dict.get("Rect")?)?;
    let (x, y) = page.media?.view_point(page.rotate, rect.x0, rect.y1);
    let mut color = [0xe8, 0xc0, 0x3a];
    if let Some(Object::Array(rgb)) = dict.get("C").map(|c| file.resolve(c)) {
        if rgb.len() == 3 {
            for (component, value) in color.iter_mut().zip(rgb) {
                *component = (number(file, value)? * 255.0).round() as u8;
            }
        }
    }
    Some(Marker {
        x: ((x - area.x0) * f64::from(size.0) / area.width()).round() as i32,
        y: ((area.y1 - y) * f64::from(size.1) / area.height()).round() as i32,
        color,
        author: string("T").unwrap_or_default(),
        text: string("Contents").unwrap_or_default(),
        ..Marker::default()
    })
}

// ISO 32000, Annex D. Text strings without a Unicode BOM use PDFDocEncoding.
fn annotation_string(bytes: &[u8]) -> Option<String> {
    if bytes.starts_with(&[0xfe, 0xff]) {
        return crate::notes::decode_text(bytes);
    }
    if let Some(utf8) = bytes.strip_prefix(&[0xef, 0xbb, 0xbf]) {
        return std::str::from_utf8(utf8).ok().map(str::to_owned);
    }
    Some(
        bytes
            .iter()
            .map(|&byte| match byte {
                0x18..=0x1f => "˘ˇˆ˙˝˛˚˜".chars().nth(usize::from(byte - 0x18)).unwrap(),
                0x80..=0x9e => "•†‡…—–ƒ⁄‹›−‰„“”‘’‚™ﬁﬂŁŒŠŸŽıłœšž"
                    .chars()
                    .nth(usize::from(byte - 0x80))
                    .unwrap(),
                0xa0 => '€',
                0x7f | 0x9f | 0xad => char::REPLACEMENT_CHARACTER,
                _ => char::from(byte),
            })
            .collect(),
    )
}

#[test]
fn pdf_annotation_strings() {
    assert_eq!(
        annotation_string(b"Zo\xeb \x97\x9e").as_deref(),
        Some("Zoë Šž")
    );
    assert_eq!(annotation_string(b"\xef\xbb\xbfX").as_deref(), Some("X"));
    assert_eq!(annotation_string(b"\xfe\xff\0"), None);
}

#[test]
fn transformed_page_notes() {
    let pdf = b"%PDF-1.6
1 0 obj << /Type /Catalog /Pages 2 0 R >> endobj
2 0 obj << /Type /Pages /MediaBox [100 100 712 892] /Rotate 90 /Kids [3 0 R 4 0 R] >> endobj
3 0 obj << /Type /Page /Parent 2 0 R /Annots [5 0 R] >> endobj
4 0 obj << /Type /Page /Parent 2 0 R /Rotate 0 /Annots [5 0 R] >> endobj
5 0 obj << /Subtype /Text /Rect [172 800 192 820] >> endobj
trailer << /Root 1 0 R >>
%%EOF";
    for (page, size, expected) in [(1, (792, 612), (720, 72)), (2, (612, 792), (72, 72))] {
        let area = PdfRect::new(0.0, 0.0, f64::from(size.0), f64::from(size.1));
        let notes = page_notes(pdf, "", page, area, size);
        assert_eq!((notes[0].x, notes[0].y), expected);
    }
}
