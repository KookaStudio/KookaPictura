//! Append-only updates to an existing DNG's image directory graph.

use std::collections::{BTreeMap, BTreeSet};

use super::super::{
    develop::stored_at, Ifd, Order, Tags, Tiff, BITS_PER_SAMPLE, COMPRESSION, DNG_VERSION,
    IMAGE_LENGTH, IMAGE_WIDTH, MAX_IFDS, NEW_SUBFILE_TYPE, ORIENTATION, PHOTOMETRIC,
    ROWS_PER_STRIP, SAMPLES_PER_PIXEL, SAMPLE_FORMAT, STRIP_BYTE_COUNTS, STRIP_OFFSETS, SUB_IFDS,
    TILE_BYTE_COUNTS, TILE_LENGTH, TILE_OFFSETS, TILE_WIDTH,
};
use super::{jpeg, thumbnail, DngRgb8, PREVIEW_COLOR_SPACE, THUMBNAIL_EDGE};
use crate::error::PsdError;

const XMP: u16 = 700;
const MEDIUM_EDGE: usize = 1024;

fn invalid(what: &str) -> PsdError {
    PsdError::Invalid(format!("DNG update: {what}"))
}

struct Directory {
    ifd: Ifd,
    subs: Vec<u64>,
    image: Option<(usize, u16)>,
    jpeg: bool,
}

fn read_graph(tiff: &Tiff<'_>, first: u64) -> Result<BTreeMap<u64, Directory>, PsdError> {
    fn visit(
        tiff: &Tiff<'_>,
        at: u64,
        seen: &mut BTreeMap<u64, Directory>,
        ancestors: &mut BTreeSet<u64>,
        root_orientation: u16,
    ) -> Result<(), PsdError> {
        if at == 0 {
            return Ok(());
        }
        if ancestors.contains(&at) {
            return Err(invalid("cyclic image directories"));
        }
        if seen.contains_key(&at) {
            return Ok(());
        }
        if seen.len() + ancestors.len() >= MAX_IFDS {
            return Err(invalid("too many image directories"));
        }
        let ifd = tiff.ifd(at)?;
        let tags = Tags { tiff, ifd: &ifd };
        let orientation = tags
            .uint(ORIENTATION)?
            .unwrap_or(u64::from(root_orientation));
        let orientation = if (1..=8).contains(&orientation) {
            orientation as u16
        } else {
            1
        };
        let image = if tags.uint(NEW_SUBFILE_TYPE)? == Some(1)
            && matches!(tags.uint(PHOTOMETRIC)?, Some(1..=3 | 6))
        {
            let width = tags.uint(IMAGE_WIDTH)?.unwrap_or(0);
            let height = tags.uint(IMAGE_LENGTH)?.unwrap_or(0);
            let edge = usize::try_from(width.max(height)).map_err(|_| invalid("preview size"))?;
            if width == 0 || height == 0 {
                return Err(invalid("empty preview directory"));
            }
            Some((edge, orientation))
        } else {
            None
        };
        if ifd
            .get(SUB_IFDS)
            .is_some_and(|entry| entry.count > MAX_IFDS)
        {
            return Err(invalid("too many image subdirectories"));
        }
        let subs = tags.uints(SUB_IFDS)?.unwrap_or_default();
        let jpeg = matches!(tags.uint(COMPRESSION)?, Some(6 | 7));
        let inherited = if ancestors.is_empty() {
            orientation
        } else {
            root_orientation
        };
        ancestors.insert(at);
        for child in subs.iter().copied().chain([ifd.next]) {
            visit(tiff, child, seen, ancestors, inherited)?;
        }
        ancestors.remove(&at);
        seen.insert(
            at,
            Directory {
                ifd,
                subs,
                image,
                jpeg,
            },
        );
        Ok(())
    }

    if first == 0 || !tiff.lists_tag(first, DNG_VERSION) {
        return Err(invalid("missing DNG IFD0"));
    }
    let mut directories = BTreeMap::new();
    visit(tiff, first, &mut directories, &mut BTreeSet::new(), 1)?;
    Ok(directories)
}

fn thumbnail_directory(graph: &BTreeMap<u64, Directory>, first: u64) -> Option<u64> {
    if graph[&first].image.is_some() {
        return Some(first);
    }
    graph
        .iter()
        .filter_map(|(&at, directory)| {
            let (edge, _) = directory.image?;
            (!directory.jpeg && edge <= THUMBNAIL_EDGE).then_some((edge, at))
        })
        .min()
        .map(|(_, at)| at)
}

fn preview_directory(graph: &BTreeMap<u64, Directory>, thumb: Option<u64>) -> Option<u64> {
    graph
        .iter()
        .filter_map(|(&at, directory)| {
            let (edge, _) = directory.image?;
            (directory.jpeg && Some(at) != thumb).then_some((edge, at))
        })
        .max()
        .map(|(_, at)| at)
}

/// The largest image being refreshed, or the medium size when there is no
/// JPEG-sized image to update. The caller can use a reduced develop when it fits.
pub fn dng_preview_update_edge(bytes: &[u8]) -> Result<usize, PsdError> {
    let (tiff, first) = Tiff::parse(bytes)?;
    let graph = read_graph(&tiff, first)?;
    let thumb = thumbnail_directory(&graph, first);
    let jpeg = preview_directory(&graph, thumb);
    let preview_edge = jpeg
        .and_then(|at| graph[&at].image)
        .map_or(MEDIUM_EDGE, |(edge, _)| edge);
    Ok(thumb
        .and_then(|at| graph[&at].image)
        .map_or(preview_edge, |(edge, _)| edge.max(preview_edge)))
}

struct Tail {
    base: usize,
    big: bool,
    order: Order,
    data: Vec<u8>,
}

impl Tail {
    fn number(&self, value: u64, size: usize) -> Result<Vec<u8>, PsdError> {
        if size < 8 && value >= 1u64 << (8 * size) {
            return Err(invalid("an offset or count exceeds the TIFF layout"));
        }
        Ok(match self.order {
            Order::Little => value.to_le_bytes()[..size].to_vec(),
            Order::Big => value.to_be_bytes()[8 - size..].to_vec(),
        })
    }

    fn offset_size(&self) -> usize {
        if self.big {
            8
        } else {
            4
        }
    }

    fn offset(&self) -> Result<u64, PsdError> {
        let size = self
            .base
            .checked_add(self.data.len())
            .ok_or_else(|| invalid("file size"))?;
        if !self.big && size > u32::MAX as usize {
            return Err(invalid("classic TIFF size exceeds 4 GiB"));
        }
        Ok(size as u64)
    }

    fn append(&mut self, data: &[u8]) -> Result<u64, PsdError> {
        let alignment = if self.big { 8 } else { 2 };
        let rem = self.offset()? as usize % alignment;
        self.data
            .resize(self.data.len() + (alignment - rem) % alignment, 0);
        let offset = self.offset()?;
        self.data.extend_from_slice(data);
        self.offset()?;
        Ok(offset)
    }

    fn entry(
        &mut self,
        tag: u16,
        kind: u16,
        count: usize,
        data: &[u8],
    ) -> Result<Vec<u8>, PsdError> {
        let size = self.offset_size();
        let mut entry = self.number(u64::from(tag), 2)?;
        entry.extend(self.number(u64::from(kind), 2)?);
        entry.extend(self.number(count as u64, size)?);
        if data.len() > size {
            let offset = self.append(data)?;
            entry.extend(self.number(offset, size)?);
        } else {
            entry.extend_from_slice(data);
            entry.resize(entry.len() + size - data.len(), 0);
        }
        Ok(entry)
    }

    fn scalar(&mut self, tag: u16, value: u64, size: usize) -> Result<Vec<u8>, PsdError> {
        let kind = match size {
            2 => 3,
            4 => 4,
            _ => 16,
        };
        self.entry(tag, kind, 1, &self.number(value, size)?)
    }

    fn subs(&mut self, offsets: &[u64]) -> Result<Vec<u8>, PsdError> {
        let size = self.offset_size();
        let mut data = Vec::new();
        for &offset in offsets {
            data.extend(self.number(offset, size)?);
        }
        self.entry(
            SUB_IFDS,
            if self.big { 18 } else { 4 },
            offsets.len(),
            &data,
        )
    }

    fn ifd(&mut self, entries: BTreeMap<u16, Vec<u8>>, next: u64) -> Result<u64, PsdError> {
        let mut table = self.number(entries.len() as u64, if self.big { 8 } else { 2 })?;
        table.extend(entries.into_values().flatten());
        table.extend(self.number(next, self.offset_size())?);
        self.append(&table)
    }
}

// Storage and rendering hints specific to the pixels being replaced. The
// directory's orientation and unrelated tags still describe the same file.
const OLD_PREVIEW_FIELDS: &[u16] = &[
    266,
    280,
    281,
    317,
    320,
    TILE_WIDTH,
    TILE_LENGTH,
    TILE_OFFSETS,
    TILE_BYTE_COUNTS,
    338,
    SAMPLE_FORMAT,
    347,
    512,
    513,
    514,
    515,
    517,
    518,
    519,
    520,
    521,
    529,
    530,
    531,
    532,
    34675,
    50966,
    50967,
    50968,
    50969,
    PREVIEW_COLOR_SPACE,
    50971,
];

fn preview_entries(
    tail: &mut Tail,
    entries: &mut BTreeMap<u16, Vec<u8>>,
    look: &DngRgb8<'_>,
    edge: usize,
    orientation: u16,
    is_thumb: bool,
    has_color_space: bool,
) -> Result<(), PsdError> {
    let (w, h, upright) = thumbnail(look, edge);
    let (sw, sh) = if orientation >= 5 { (h, w) } else { (w, h) };
    let rgb = if orientation == 1 {
        upright
    } else {
        let mut stored = vec![0; upright.len()];
        for y in 0..h {
            for x in 0..w {
                let (sx, sy) = stored_at(orientation, x, y, sw, sh);
                let at = (sy * sw + sx) * 3;
                let from = (y * w + x) * 3;
                stored[at..at + 3].copy_from_slice(&upright[from..from + 3]);
            }
        }
        stored
    };
    let data = if is_thumb {
        rgb
    } else {
        jpeg(&DngRgb8 {
            width: sw,
            height: sh,
            rgb: &rgb,
        })?
    };
    let strip = tail.append(&data)?;
    for &tag in OLD_PREVIEW_FIELDS {
        entries.remove(&tag);
    }
    for (tag, value, size) in [
        (NEW_SUBFILE_TYPE, 1, 4),
        (IMAGE_WIDTH, sw as u64, 4),
        (IMAGE_LENGTH, sh as u64, 4),
        (COMPRESSION, if is_thumb { 1 } else { 7 }, 2),
        (PHOTOMETRIC, if is_thumb { 2 } else { 6 }, 2),
        (STRIP_OFFSETS, strip, tail.offset_size()),
        (SAMPLES_PER_PIXEL, 3, 2),
        (ROWS_PER_STRIP, sh as u64, 4),
        (STRIP_BYTE_COUNTS, data.len() as u64, 4),
        (284, 1, 2),
        (ORIENTATION, u64::from(orientation), 2),
    ] {
        entries.insert(tag, tail.scalar(tag, value, size)?);
    }
    let bits = tail.number(8, 2)?.repeat(3);
    entries.insert(BITS_PER_SAMPLE, tail.entry(BITS_PER_SAMPLE, 3, 3, &bits)?);
    if has_color_space {
        entries.insert(PREVIEW_COLOR_SPACE, tail.scalar(PREVIEW_COLOR_SPACE, 2, 4)?);
    }
    Ok(())
}

struct Rewrite<'a, 'b> {
    tiff: Tiff<'a>,
    graph: BTreeMap<u64, Directory>,
    first: u64,
    thumb: Option<u64>,
    preview: Option<u64>,
    has_color_space: bool,
    xmp: Option<&'b [u8]>,
    look: Option<&'b DngRgb8<'b>>,
}

impl Rewrite<'_, '_> {
    fn directory(
        &self,
        at: u64,
        tail: &mut Tail,
        written: &mut BTreeMap<u64, u64>,
    ) -> Result<u64, PsdError> {
        if at == 0 {
            return Ok(0);
        }
        if let Some(&offset) = written.get(&at) {
            return Ok(offset);
        }
        let directory = &self.graph[&at];
        let mut subs = Vec::new();
        for &child in &directory.subs {
            subs.push(self.directory(child, tail, written)?);
        }
        let next = self.directory(directory.ifd.next, tail, written)?;
        let root = at == self.first;
        let update_packet = root && self.xmp.is_some();
        let update_image = self
            .look
            .zip(directory.image)
            .filter(|_| self.thumb == Some(at) || self.preview == Some(at));
        let add_images =
            root && self.look.is_some() && (self.thumb.is_none() || self.preview.is_none());
        if !update_packet
            && update_image.is_none()
            && !add_images
            && subs == directory.subs
            && next == directory.ifd.next
        {
            written.insert(at, at);
            return Ok(at);
        }
        let entry_size = if tail.big { 20 } else { 12 };
        let mut entries = BTreeMap::new();
        for bytes in self.tiff.raw_ifd_entries(at)?.chunks_exact(entry_size) {
            let tag = self.tiff.order.u16([bytes[0], bytes[1]]);
            if entries.insert(tag, bytes.to_vec()).is_some() {
                return Err(invalid("duplicate directory tag"));
            }
        }
        if let Some((look, (edge, orientation))) = update_image {
            preview_entries(
                tail,
                &mut entries,
                look,
                edge,
                orientation,
                self.thumb == Some(at),
                self.has_color_space,
            )?;
        }
        if let Some(look) = self.look.filter(|_| add_images) {
            for (needed, edge, is_thumb) in [
                (self.thumb.is_none(), THUMBNAIL_EDGE, true),
                (self.preview.is_none(), MEDIUM_EDGE, false),
            ] {
                if needed {
                    let mut image = BTreeMap::new();
                    preview_entries(
                        tail,
                        &mut image,
                        look,
                        edge,
                        1,
                        is_thumb,
                        self.has_color_space,
                    )?;
                    subs.push(tail.ifd(image, 0)?);
                }
            }
        }
        if subs != directory.subs {
            entries.insert(SUB_IFDS, tail.subs(&subs)?);
        }
        if let Some(packet) = self.xmp.filter(|_| update_packet) {
            entries.insert(XMP, tail.entry(XMP, 1, packet.len(), packet)?);
        }
        let offset = tail.ifd(entries, next)?;
        written.insert(at, offset);
        Ok(offset)
    }
}

/// Rewrite a DNG's XMP, primary previews, or both. The old byte ranges and
/// all unmodified entry fields stay in place; only the TIFF header IFD pointer
/// and appended ranges change. `look` is an upright developed sRGB image.
pub fn rewrite_dng(
    mut bytes: Vec<u8>,
    xmp: Option<&[u8]>,
    look: Option<&DngRgb8<'_>>,
) -> Result<Vec<u8>, PsdError> {
    if let Some(look) = look {
        if look.width == 0
            || look.height == 0
            || look
                .width
                .checked_mul(look.height)
                .and_then(|n| n.checked_mul(3))
                != Some(look.rgb.len())
        {
            return Err(invalid("developed preview dimensions"));
        }
    }
    let (tiff, first) = Tiff::parse(&bytes)?;
    let graph = read_graph(&tiff, first)?;
    let ifd0 = &graph[&first].ifd;
    let xmp = xmp.filter(|packet| ifd0.get(XMP).is_none_or(|tag| tiff.raw(tag) != *packet));
    if xmp.is_none() && look.is_none() {
        return Ok(bytes);
    }
    let thumb = thumbnail_directory(&graph, first);
    let preview = preview_directory(&graph, thumb);
    let has_color_space = ifd0
        .get(DNG_VERSION)
        .is_some_and(|tag| tiff.raw(tag).get(..2) >= Some(&[1, 2][..]));
    let mut tail = Tail {
        base: bytes.len(),
        big: tiff.is_big(),
        order: tiff.order,
        data: Vec::new(),
    };
    let rewrite = Rewrite {
        tiff,
        graph,
        first,
        thumb,
        preview,
        has_color_space,
        xmp,
        look,
    };
    let offset = rewrite.directory(first, &mut tail, &mut BTreeMap::new())?;
    let pointer = tail.number(offset, tail.offset_size())?;
    let start = if tail.big { 8 } else { 4 };
    bytes[start..start + pointer.len()].copy_from_slice(&pointer);
    bytes.extend(tail.data);
    Ok(bytes)
}

#[cfg(test)]
mod tests;
