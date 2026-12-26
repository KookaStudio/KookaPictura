//! TIFF metadata: merge the document's EXIF IFD0 and camera directories, IPTC-IIM,
//! XMP and Photoshop resource block into a fresh IFD0 at the end of the file,
//! and read the resource block back. The original bytes stay in place, so
//! Qt's strip offsets and any other data remain valid.

use std::borrow::Cow;

use crate::error::PsdError;

use super::RasterMetadata;

const TAG_EXIF_IFD: u16 = 0x8769;
const TAG_XMP: u16 = 700;
const TAG_IPTC: u16 = 33723;
const TAG_GPS: u16 = 0x8825;
const TAG_INTEROP: u16 = 0xa005;
const TAG_PHOTOSHOP: u16 = 34377;
const TAG_ICC: u16 = 34675;

/// Tags whose value is an offset into the TIFF/EXIF block they came from. The
/// destination keeps its own copies, so an offset carried over from the
/// document's EXIF blob would point into whatever happens to be at the same
/// spot in the output.
/// ponytail: thumbnail and arbitrary SubIFD trees remain unsupported.
fn is_offset_tag(tag: u16) -> bool {
    matches!(
        tag,
        0x0111
            | 0x0117
            | 0x014A
            | 0x0201
            | 0x0202
            | TAG_EXIF_IFD
            | TAG_GPS
            | TAG_INTEROP
            | 0x0144
            | 0x0145
    )
}

#[derive(Clone, Copy, PartialEq, Eq)]
enum Order {
    Little,
    Big,
}

impl Order {
    fn u16(self, bytes: &[u8], at: usize) -> u16 {
        let pair = [bytes[at], bytes[at + 1]];
        match self {
            Order::Little => u16::from_le_bytes(pair),
            Order::Big => u16::from_be_bytes(pair),
        }
    }

    fn u32(self, bytes: &[u8], at: usize) -> u32 {
        let quad = [bytes[at], bytes[at + 1], bytes[at + 2], bytes[at + 3]];
        match self {
            Order::Little => u32::from_le_bytes(quad),
            Order::Big => u32::from_be_bytes(quad),
        }
    }

    fn u16_bytes(self, value: u16) -> [u8; 2] {
        match self {
            Order::Little => value.to_le_bytes(),
            Order::Big => value.to_be_bytes(),
        }
    }

    fn u32_bytes(self, value: u32) -> [u8; 4] {
        match self {
            Order::Little => value.to_le_bytes(),
            Order::Big => value.to_be_bytes(),
        }
    }

    fn put_u32(self, dst: &mut [u8], value: u32) {
        dst.copy_from_slice(&self.u32_bytes(value));
    }
}

struct RawEntry {
    tag: u16,
    typ: u16,
    count: u32,
    value: [u8; 4],
}

struct OutEntry {
    tag: u16,
    typ: u16,
    count: u32,
    inline: Option<[u8; 4]>,
    data: Option<Vec<u8>>,
}

fn align2(value: usize) -> usize {
    (value + 1) & !1
}

fn parse_header(bytes: &[u8]) -> Result<(Order, u32), PsdError> {
    if bytes.len() < 8 {
        return Err(PsdError::Truncated);
    }
    let order = match &bytes[..2] {
        b"II" => Order::Little,
        b"MM" => Order::Big,
        _ => return Err(PsdError::Invalid("TIFF byte order".into())),
    };
    if order.u16(bytes, 2) != 42 {
        return Err(PsdError::Invalid("TIFF magic".into()));
    }
    Ok((order, order.u32(bytes, 4)))
}

fn type_size(typ: u16) -> Option<usize> {
    Some(match typ {
        1 | 2 | 6 | 7 => 1,
        3 | 8 => 2,
        4 | 9 | 11 => 4,
        5 | 10 | 12 => 8,
        _ => return None,
    })
}

fn read_ifd(bytes: &[u8], order: Order, offset: u32) -> Result<Vec<RawEntry>, PsdError> {
    let at = offset as usize;
    if bytes.len().saturating_sub(at) < 2 {
        return Err(PsdError::Truncated);
    }
    let count = order.u16(bytes, at) as usize;
    if count > (bytes.len() - at - 2) / 12 {
        return Err(PsdError::Truncated);
    }
    let mut entries = Vec::with_capacity(count);
    let mut p = at + 2;
    for _ in 0..count {
        entries.push(RawEntry {
            tag: order.u16(bytes, p),
            typ: order.u16(bytes, p + 2),
            count: order.u32(bytes, p + 4),
            value: [bytes[p + 8], bytes[p + 9], bytes[p + 10], bytes[p + 11]],
        });
        p += 12;
    }
    Ok(entries)
}

fn entry_data<'a>(
    source: &'a [u8],
    order: Order,
    entry: &RawEntry,
) -> Result<Cow<'a, [u8]>, PsdError> {
    let size = type_size(entry.typ)
        .and_then(|size| size.checked_mul(entry.count as usize))
        .ok_or_else(|| PsdError::Invalid("TIFF entry size".into()))?;
    if size <= 4 {
        return Ok(Cow::Owned(entry.value[..size].to_vec()));
    }
    let at = order.u32(&entry.value, 0) as usize;
    let end = at
        .checked_add(size)
        .ok_or_else(|| PsdError::Invalid("TIFF value size".into()))?;
    source
        .get(at..end)
        .map(Cow::Borrowed)
        .ok_or(PsdError::Truncated)
}

/// Convert the components of a value between byte orders. ASCII/BYTE/UNDEFINED
/// bytes are unchanged; numeric components are reversed.
fn convert(data: &[u8], typ: u16, source: Order, destination: Order) -> Vec<u8> {
    if source == destination {
        return data.to_vec();
    }
    let element = match typ {
        3 | 8 => 2,
        4 | 9 | 11 => 4,
        5 | 10 | 12 => 8,
        _ => 1,
    };
    if element == 1 {
        return data.to_vec();
    }
    let mut out = data.to_vec();
    for chunk in out.chunks_exact_mut(element) {
        if element == 8 && matches!(typ, 5 | 10) {
            let read = |bytes: [u8; 4]| match source {
                Order::Little => u32::from_le_bytes(bytes),
                Order::Big => u32::from_be_bytes(bytes),
            };
            let first = read([chunk[0], chunk[1], chunk[2], chunk[3]]);
            let second = read([chunk[4], chunk[5], chunk[6], chunk[7]]);
            let first = match destination {
                Order::Little => first.to_le_bytes(),
                Order::Big => first.to_be_bytes(),
            };
            let second = match destination {
                Order::Little => second.to_le_bytes(),
                Order::Big => second.to_be_bytes(),
            };
            chunk[..4].copy_from_slice(&first);
            chunk[4..].copy_from_slice(&second);
        } else {
            chunk.reverse();
        }
    }
    out
}

fn copy_entry(
    source: &[u8],
    source_order: Order,
    destination_order: Order,
    entry: &RawEntry,
    budget: &mut usize,
) -> Result<OutEntry, PsdError> {
    let data = entry_data(source, source_order, entry)?;
    *budget = budget.checked_sub(data.len()).ok_or(PsdError::Truncated)?;
    if data.len() <= 4 {
        let converted = convert(&data, entry.typ, source_order, destination_order);
        let mut inline = [0u8; 4];
        inline[..converted.len()].copy_from_slice(&converted);
        Ok(OutEntry {
            tag: entry.tag,
            typ: entry.typ,
            count: entry.count,
            inline: Some(inline),
            data: None,
        })
    } else {
        Ok(OutEntry {
            tag: entry.tag,
            typ: entry.typ,
            count: entry.count,
            inline: None,
            data: Some(convert(&data, entry.typ, source_order, destination_order)),
        })
    }
}

/// Append an IFD to `out`, which follows `origin` bytes of file; returns the
/// IFD's absolute offset.
fn write_ifd(
    out: &mut Vec<u8>,
    origin: usize,
    entries: Vec<OutEntry>,
    order: Order,
) -> Result<u32, PsdError> {
    if entries.len() > u16::MAX as usize {
        return Err(PsdError::Unsupported("too many TIFF entries".into()));
    }
    if origin.saturating_add(out.len()) >= u32::MAX as usize {
        return Err(PsdError::Unsupported("TIFF offset".into()));
    }
    let base = align2(origin + out.len());
    out.resize(base - origin, 0);
    let data_base = base + 2 + 12 * entries.len() + 4;
    let mut table = Vec::with_capacity(2 + 12 * entries.len() + 4);
    table.extend_from_slice(&order.u16_bytes(entries.len() as u16));
    let mut data = Vec::new();
    for entry in entries {
        table.extend_from_slice(&order.u16_bytes(entry.tag));
        table.extend_from_slice(&order.u16_bytes(entry.typ));
        table.extend_from_slice(&order.u32_bytes(entry.count));
        if let Some(inline) = entry.inline {
            table.extend_from_slice(&inline);
        } else if let Some(bytes) = entry.data {
            let offset = data_base + data.len();
            let offset =
                u32::try_from(offset).map_err(|_| PsdError::Unsupported("TIFF offset".into()))?;
            table.extend_from_slice(&order.u32_bytes(offset));
            data.extend_from_slice(&bytes);
            if !data.len().is_multiple_of(2) {
                data.push(0);
            }
        } else {
            table.extend_from_slice(&[0, 0, 0, 0]);
        }
    }
    table.extend_from_slice(&order.u32_bytes(0)); // next IFD
    out.extend_from_slice(&table);
    out.extend_from_slice(&data);
    Ok(base as u32)
}

pub(super) fn embed(bytes: &[u8], metadata: &RasterMetadata) -> Result<Vec<u8>, PsdError> {
    let (destination_order, destination_ifd) = parse_header(bytes)?;
    let destination_entries = read_ifd(bytes, destination_order, destination_ifd)?;
    let (tail, ifd0_offset) = tail(
        bytes.len(),
        destination_order,
        &destination_entries,
        metadata,
    )?;
    let mut out = bytes.to_vec();
    out.extend_from_slice(&tail);
    destination_order.put_u32(&mut out[4..8], ifd0_offset);
    Ok(out)
}

/// The bytes [`embed`] appends to a TIFF of `len` bytes whose IFD0 table is
/// `ifd` (starting at its entry count), and the new IFD0's offset, for a writer
/// that streamed the file (#1320).
pub(super) fn embed_tail(
    len: u64,
    big: bool,
    ifd: &[u8],
    metadata: &RasterMetadata,
) -> Result<(Vec<u8>, u32), PsdError> {
    let order = if big { Order::Big } else { Order::Little };
    let len = usize::try_from(len).map_err(|_| PsdError::Unsupported("TIFF size".into()))?;
    let entries = read_ifd(ifd, order, 0)?;
    tail(len, order, &entries, metadata)
}

const ORIENTATION: u16 = 0x0112;
const MAKER_NOTE: u16 = 0x927c;

fn image_property(tag: u16) -> bool {
    matches!(
        tag,
        0x0100 | 0x0101 | 0x011a | 0x011b | 0x0128 | 0xa001..=0xa003
    )
}

pub(super) fn orientation(raw: &[u8]) -> Option<u8> {
    let raw = raw.strip_prefix(b"Exif\0\0").unwrap_or(raw);
    let (order, root) = parse_header(raw).ok()?;
    let entries = read_ifd(raw, order, root).ok()?;
    let entry = entries
        .iter()
        .take(crate::exif::MAX_ENTRIES)
        .find(|e| e.tag == ORIENTATION && e.typ == 3 && e.count == 1)?;
    let value = order.u16(&entry.value, 0);
    (1..=8).contains(&value).then_some(value as u8)
}

/// Normalize orientation for already oriented pixels from a JPEG APP1 TIFF payload.
/// Keep the exact layout of clean APP1 packets. A linked thumbnail needs
/// a fresh packet so its pixels cannot be recovered after cropping.
pub fn imported_jpeg_exif(raw: &[u8]) -> Option<Vec<u8>> {
    let raw = raw.strip_prefix(b"Exif\0\0").unwrap_or(raw);
    let (order, root) = parse_header(raw).ok()?;
    let entries = read_ifd(raw, order, root).ok()?;
    let end = root as usize + 2 + entries.len() * 12;
    let thumbnail = raw.len() - end >= 4 && order.u32(raw, end) != 0;
    if thumbnail
        || entries
            .iter()
            .any(|e| image_property(e.tag) || matches!(e.tag, 0x0201 | 0x0202))
        || crate::parse_exif(raw)
            .entries()
            .iter()
            .any(|(tag, _)| image_property(*tag))
    {
        return exif_packet(raw, Transfer::JpegImport);
    }
    let mut packet = raw.to_vec();
    for (index, entry) in entries.iter().enumerate() {
        if entry.tag == ORIENTATION && entry.typ == 3 && entry.count == 1 {
            let at = root as usize + 2 + index * 12 + 8;
            packet[at..at + 2].copy_from_slice(&order.u16_bytes(1));
        }
    }
    Some(packet)
}

#[derive(Clone, Copy, PartialEq, Eq)]
pub(super) enum Transfer {
    TiffImport,
    JpegImport,
    TiffExport,
    CompactJpeg,
}

pub(super) fn exif_packet(bytes: &[u8], transfer: Transfer) -> Option<Vec<u8>> {
    let (order, _) = parse_header(bytes).ok()?;
    let mut packet = bytes[..8].to_vec();
    let mut entries = Vec::new();
    relocate_exif(bytes, order, &mut packet, 0, &mut entries, transfer).ok()?;
    if entries.is_empty() {
        return None;
    }
    entries.sort_by_key(|entry| entry.tag);
    let offset = write_ifd(&mut packet, 0, entries, order).ok()?;
    order.put_u32(&mut packet[4..8], offset);
    Some(packet)
}

/// A second tag can alias the JPEG preview even after its directory is omitted.
fn thumbnail_range(
    raw: &[u8],
    order: Order,
    root: u32,
    count: usize,
) -> Option<std::ops::Range<usize>> {
    let end = root as usize + 2 + count * 12;
    if raw.len() - end < 4 {
        return None;
    }
    let next = order.u32(raw, end);
    if next < 8 || next == root {
        return None;
    }
    let directory = read_ifd(raw, order, next).ok()?;
    let field = |tag| {
        let entry = directory
            .iter()
            .find(|e| e.tag == tag && e.typ == 4 && e.count == 1)?;
        Some(order.u32(&entry.value, 0) as usize)
    };
    let start = field(0x0201)?;
    let len = field(0x0202).filter(|&n| n != 0).unwrap_or(raw.len());
    Some(start..start.saturating_add(len))
}

fn relocate_exif(
    raw: &[u8],
    destination: Order,
    out: &mut Vec<u8>,
    origin: usize,
    entries: &mut Vec<OutEntry>,
    transfer: Transfer,
) -> Result<(), PsdError> {
    let Ok((order, root)) = parse_header(raw) else {
        return Ok(());
    };
    let Ok(ifd0) = read_ifd(raw, order, root) else {
        return Ok(());
    };
    let preview = thumbnail_range(raw, order, root, ifd0.len());
    let importing = transfer != Transfer::TiffExport;
    let mut seen = vec![root];
    let mut child = |parent: &[RawEntry], tag| {
        let ptr = parent
            .iter()
            .take(crate::exif::MAX_ENTRIES)
            .find(|e| e.tag == tag && e.typ == 4 && e.count == 1)?;
        let offset = order.u32(&ptr.value, 0);
        if offset < 8 || seen.contains(&offset) {
            return None;
        }
        seen.push(offset);
        read_ifd(raw, order, offset).ok()
    };
    let exif = child(&ifd0, TAG_EXIF_IFD).unwrap_or_default();
    let gps = child(&ifd0, TAG_GPS).unwrap_or_default();
    let interop = child(&exif, TAG_INTEROP).unwrap_or_default();
    let mut budget = raw.len();
    let mut copy = |entry: &RawEntry| {
        // Vendor offsets inside MakerNote can be relative to the old TIFF header.
        if entry.tag == MAKER_NOTE
            || (importing && image_property(entry.tag))
            || (transfer == Transfer::CompactJpeg && entry.tag == 0x9286)
        {
            return None;
        }
        if let Some(range) = &preview {
            let size = type_size(entry.typ)?.checked_mul(entry.count as usize)?;
            if size > 4 {
                let start = order.u32(&entry.value, 0) as usize;
                if start < range.end && range.start < start.saturating_add(size) {
                    return None;
                }
            }
        }
        let mut value = copy_entry(raw, order, destination, entry, &mut budget).ok()?;
        if importing && entry.tag == ORIENTATION && entry.typ == 3 && entry.count == 1 {
            value.inline.as_mut()?[..2].copy_from_slice(&destination.u16_bytes(1));
        }
        Some(value)
    };
    let mut values = |directory: &[RawEntry]| {
        directory
            .iter()
            .take(crate::exif::MAX_ENTRIES)
            .filter(|entry| !is_offset_tag(entry.tag))
            .filter_map(&mut copy)
            .collect::<Vec<_>>()
    };
    let mut attach =
        |parent: &mut Vec<OutEntry>, tag, mut contents: Vec<OutEntry>| -> Result<(), PsdError> {
            // TIFF export marks even an empty Exif resource with an Exif IFD.
            if !contents.is_empty() || (!importing && tag == TAG_EXIF_IFD) {
                contents.sort_by_key(|entry| entry.tag);
                let offset = write_ifd(out, origin, contents, destination)?;
                parent.push(OutEntry {
                    tag,
                    typ: 4,
                    count: 1,
                    inline: Some(destination.u32_bytes(offset)),
                    data: None,
                });
            }
            Ok(())
        };
    let mut camera = values(&exif);
    attach(entries, TAG_GPS, values(&gps))?;
    attach(&mut camera, TAG_INTEROP, values(&interop))?;
    attach(entries, TAG_EXIF_IFD, camera)?;
    if transfer == Transfer::TiffImport && entries.is_empty() {
        return Ok(());
    }
    let mut tags: std::collections::BTreeSet<_> = entries.iter().map(|e| e.tag).collect();
    for entry in ifd0.iter().take(crate::exif::MAX_ENTRIES) {
        if is_offset_tag(entry.tag)
            || tags.contains(&entry.tag)
            || (transfer == Transfer::TiffImport && crate::exif_tag_name(entry.tag).is_none())
        {
            continue;
        }
        if let Some(converted) = copy(entry) {
            tags.insert(entry.tag);
            entries.push(converted);
        }
    }
    Ok(())
}

fn tail(
    origin: usize,
    destination_order: Order,
    destination_entries: &[RawEntry],
    metadata: &RasterMetadata,
) -> Result<(Vec<u8>, u32), PsdError> {
    let mut out = Vec::new();

    let mut entries: Vec<OutEntry> = destination_entries
        .iter()
        .filter(|entry| {
            !matches!(
                entry.tag,
                TAG_XMP | TAG_IPTC | TAG_EXIF_IFD | TAG_GPS | TAG_INTEROP | TAG_PHOTOSHOP | TAG_ICC
            )
        })
        .map(|entry| OutEntry {
            tag: entry.tag,
            typ: entry.typ,
            count: entry.count,
            inline: Some(entry.value),
            data: None,
        })
        .collect();

    if let Some(raw) = &metadata.exif {
        let raw = raw.strip_prefix(b"Exif\0\0").unwrap_or(raw);
        relocate_exif(
            raw,
            destination_order,
            &mut out,
            origin,
            &mut entries,
            Transfer::TiffExport,
        )?;
    }
    if let Some(iptc) = &metadata.iptc {
        entries.push(OutEntry {
            tag: TAG_IPTC,
            typ: 7,
            count: iptc.len() as u32,
            inline: None,
            data: Some(iptc.clone()),
        });
    }
    if let Some(xmp) = &metadata.xmp {
        entries.push(OutEntry {
            tag: TAG_XMP,
            typ: 1,
            count: xmp.len() as u32,
            inline: None,
            data: Some(xmp.clone()),
        });
    }
    if let Some(block) = metadata.photoshop_block(true) {
        entries.push(OutEntry {
            tag: TAG_PHOTOSHOP,
            typ: 7,
            count: block.len() as u32,
            inline: None,
            data: Some(block),
        });
    }
    if let Some(icc) = &metadata.icc {
        entries.push(OutEntry {
            tag: TAG_ICC,
            typ: 7,
            count: icc.len() as u32,
            inline: None,
            data: Some(icc.clone()),
        });
    }
    entries.sort_by_key(|entry| entry.tag);
    let ifd0_offset = write_ifd(&mut out, origin, entries, destination_order)?;
    Ok((out, ifd0_offset))
}

/// Read text notes from the Photoshop ImageSourceData tag independently of
/// whether the pixel decoder supports TIFF layers.
pub fn tiff_notes(bytes: &[u8]) -> Vec<pictura_core::Marker> {
    let source = || {
        let (order, offset) = parse_header(bytes).ok()?;
        let entry = read_ifd(bytes, order, offset)
            .ok()?
            .into_iter()
            .find(|entry| entry.tag == 37724 && matches!(entry.typ, 1 | 7))?;
        let data = entry_data(bytes, order, &entry).ok()?;
        let extra = data.strip_prefix(b"Adobe Photoshop Document Data Block\0")?;
        Some(crate::notes::read(extra, false))
    };
    source().unwrap_or_default()
}

/// IFD0's Photoshop resource block; `None` for a file that is not a TIFF or
/// has none.
pub(super) fn photoshop_block(bytes: &[u8]) -> Option<Vec<u8>> {
    let (order, offset) = parse_header(bytes).ok()?;
    let entry = read_ifd(bytes, order, offset)
        .ok()?
        .into_iter()
        .find(|entry| entry.tag == TAG_PHOTOSHOP && matches!(entry.typ, 1 | 7))?;
    entry_data(bytes, order, &entry)
        .ok()
        .map(|data| data.into_owned())
}

/// IFD0's standard XMP packet, limited before copying indirect data.
pub(super) fn xmp_packet(bytes: &[u8]) -> Option<Vec<u8>> {
    let (order, offset) = parse_header(bytes).ok()?;
    let entry = read_ifd(bytes, order, offset)
        .ok()?
        .into_iter()
        .find(|entry| {
            entry.tag == TAG_XMP
                && matches!(entry.typ, 1 | 7)
                && entry.count as usize <= crate::xmp::MAX_PACKET_BYTES
        })?;
    let data = entry_data(bytes, order, &entry).ok()?;
    super::valid_xmp(&data).then(|| data.into_owned())
}

#[cfg(test)]
mod tests {
    use super::*;

    fn minimal_tiff() -> Vec<u8> {
        let mut out = vec![b'I', b'I', 42, 0, 8, 0, 0, 0];
        out.extend_from_slice(&1u16.to_le_bytes());
        out.extend_from_slice(&256u16.to_le_bytes()); // ImageWidth
        out.extend_from_slice(&3u16.to_le_bytes()); // SHORT
        out.extend_from_slice(&1u32.to_le_bytes());
        out.extend_from_slice(&1u16.to_le_bytes());
        out.extend_from_slice(&[0, 0]);
        out.extend_from_slice(&0u32.to_le_bytes());
        out
    }

    fn exif_blob() -> Vec<u8> {
        let mut out = vec![b'I', b'I', 42, 0, 8, 0, 0, 0];
        out.extend_from_slice(&1u16.to_le_bytes());
        out.extend_from_slice(&271u16.to_le_bytes()); // Make
        out.extend_from_slice(&2u16.to_le_bytes()); // ASCII
        out.extend_from_slice(&6u32.to_le_bytes());
        out.extend_from_slice(&26u32.to_le_bytes());
        out.extend_from_slice(&0u32.to_le_bytes());
        out.extend_from_slice(b"Canon\0");
        out
    }

    fn find(haystack: &[u8], needle: &[u8]) -> bool {
        haystack
            .windows(needle.len())
            .any(|window| window == needle)
    }

    #[test]
    fn tiff_metadata_injection() {
        let metadata = RasterMetadata {
            exif: Some(exif_blob()),
            iptc: Some(b"iptc".to_vec()),
            xmp: Some(b"<x:xmpmeta/>".to_vec()),
            vanishing_point: None,
            icc: Some(b"fake-icc".to_vec()),
            ..RasterMetadata::default()
        };
        let out = embed(&minimal_tiff(), &metadata).expect("embed");
        let (order, offset) = parse_header(&out).expect("header");
        let entries = read_ifd(&out, order, offset).expect("IFD0");
        for tag in [256u16, 271, 700, 33723, 34377, 34675] {
            assert!(entries.iter().any(|entry| entry.tag == tag), "tag {tag}");
        }
        assert!(find(&out, b"Canon\0"), "Make survives");
        assert!(find(&out, b"<x:xmpmeta/>"), "XMP survives");
        assert!(find(&out, b"iptc"), "IPTC survives");
    }

    #[test]
    fn the_photoshop_block_round_trips() {
        assert_eq!(photoshop_block(&minimal_tiff()), None);
        let metadata = RasterMetadata {
            vanishing_point: Some(b"planes".to_vec()),
            ..RasterMetadata::default()
        };
        let once = embed(&minimal_tiff(), &metadata).expect("embed");
        assert_eq!(photoshop_block(&once), metadata.photoshop_block(true));
        let twice = embed(&once, &metadata).expect("re-embed");
        let (order, offset) = parse_header(&twice).expect("header");
        let entries = read_ifd(&twice, order, offset).expect("IFD0");
        assert_eq!(
            entries.iter().filter(|e| e.tag == TAG_PHOTOSHOP).count(),
            1,
            "a re-save replaces the block"
        );
        assert_eq!(photoshop_block(&twice), metadata.photoshop_block(true));
    }
}
