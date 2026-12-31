//! OpenEXR parts with subsampled channels (#2067). The `exr` crate refuses them
//! in the header and sizes every block as if no channel were subsampled, but
//! its codecs are usable once they are given the real sizes.
//!
//! ponytail: a block stored without compression, or in a byte codec with other
//! than half samples, is read right on little-endian hosts only.

use exr::block::chunk::{Chunk, CompressedBlock};
use exr::block::{BlockIndex, UncompressedBlock};
use exr::compression::Compression;
use exr::math::Vec2;
use exr::meta::attribute::{ChannelDescription, IntegerBounds, SampleType};
use exr::meta::header::Header;
use exr::meta::BlockDescription;

use super::read::{exr_error, invalid, unsupported};
use crate::error::PsdError;

/// The sampling factors of each part's channels, in file order.
pub(super) type Factors = Vec<Vec<Vec2<usize>>>;

/// Reads the header bytes, returning `None` past their end.
struct Walk<'a> {
    bytes: &'a [u8],
    at: usize,
}

impl<'a> Walk<'a> {
    fn text(&mut self) -> Option<&'a [u8]> {
        let rest = self.bytes.get(self.at..)?;
        let end = rest.iter().position(|b| *b == 0)?;
        self.at += end + 1;
        Some(&rest[..end])
    }

    fn size(&mut self) -> Option<usize> {
        let value = self.bytes.get(self.at..)?.first_chunk::<4>()?;
        self.at += 4;
        usize::try_from(i32::from_le_bytes(*value)).ok()
    }
}

/// A copy of the file with every sampling factor set to 1, and the factors.
/// `None` when nothing is subsampled, or when the header is damaged, which the
/// crate then reports.
pub(super) fn strip(bytes: &[u8]) -> Option<(Vec<u8>, Factors)> {
    const MULTIPART: u8 = 0x10;
    let multipart = bytes.get(5)? & MULTIPART != 0;
    let mut walk = Walk { bytes, at: 8 };
    let (mut parts, mut sites) = (Factors::new(), Vec::new());
    loop {
        let mut channels = Vec::new();
        let start = walk.at;
        loop {
            let name = walk.text()?;
            if name.is_empty() {
                break;
            }
            let kind = walk.text()?;
            let size = walk.size()?;
            let end = walk.at.checked_add(size)?;
            if (name, kind) == (b"channels", b"chlist") {
                channels.clear();
                while !walk.text()?.is_empty() {
                    // The pixel type, the linearity flag and three spare bytes.
                    walk.at += 8;
                    sites.push(walk.at);
                    let factors = Vec2(walk.size()?, walk.size()?);
                    if factors.0 == 0 || factors.1 == 0 {
                        return None;
                    }
                    channels.push(factors);
                }
            }
            walk.at = end;
        }
        // An empty header ends the list of a multi-part file.
        if multipart && walk.at == start + 1 {
            break;
        }
        parts.push(channels);
        if !multipart {
            break;
        }
    }
    if parts.iter().flatten().all(|f| *f == Vec2(1, 1)) {
        return None;
    }
    let mut stripped = bytes.to_vec();
    for site in sites {
        stripped[site..site + 4].copy_from_slice(&1i32.to_le_bytes());
        stripped[site + 4..site + 8].copy_from_slice(&1i32.to_le_bytes());
    }
    Some((stripped, parts))
}

/// Give `part` its sampling factors back, after checking that its data window
/// and compression allow them.
pub(super) fn restore(
    headers: &mut [Header],
    factors: &Factors,
    part: usize,
) -> Result<(), PsdError> {
    let parts = headers.len();
    let header = &mut headers[part];
    let factors = factors
        .get(part)
        .filter(|f| factors.len() == parts && f.len() == header.channels.list.len());
    let factors = factors.ok_or_else(|| invalid("damaged OpenEXR file: channels"))?;
    if factors.iter().all(|f| *f == Vec2(1, 1)) {
        return Ok(());
    }
    if header.deep || header.blocks != BlockDescription::ScanLines {
        return Err(invalid(
            "damaged OpenEXR file: subsampled channels in a tiled or deep image",
        ));
    }
    let (size, origin) = (header.layer_size, header.own_attributes.layer_position);
    // A factor was read from a positive `i32`.
    let divides = |f: &Vec2<usize>| {
        size.0.is_multiple_of(f.0)
            && size.1.is_multiple_of(f.1)
            && origin.0 % f.0 as i32 == 0
            && origin.1 % f.1 as i32 == 0
    };
    if !factors.iter().all(divides) {
        return Err(invalid(
            "OpenEXR image whose data window is not a multiple of its channel subsampling",
        ));
    }
    for (channel, factors) in header.channels.list.iter_mut().zip(factors) {
        channel.sampling = *factors;
    }
    if whole_blocks(header.compression) {
        // The crate sizes a block by its bytes a pixel, so that has to be the
        // same whole number for every block.
        let lines = header.compression.scan_lines_per_block();
        let area = size.0 * lines;
        let bytes = block_bytes(header, size.0, 0, lines);
        let even = factors.iter().all(|f| lines.is_multiple_of(f.1));
        if !even || !bytes.is_multiple_of(area) {
            return Err(unsupported(
                "OpenEXR images with this channel subsampling and compression",
            ));
        }
        header.channels.bytes_per_pixel = bytes / area;
    }
    Ok(())
}

/// Whether the crate's codec for `compression` takes a block with subsampled
/// channels as it is.
fn whole_blocks(compression: Compression) -> bool {
    matches!(
        compression,
        Compression::PIZ | Compression::PXR24 | Compression::DWAA(_) | Compression::DWAB(_)
    )
}

pub(super) fn applies_to(header: &Header) -> bool {
    let mut channels = header.channels.list.iter();
    channels.any(|c| c.sampling != Vec2(1, 1))
}

/// The rows of a block that hold samples of a channel.
fn stored_rows(top: usize, rows: usize, factor: usize) -> usize {
    (top + rows).div_ceil(factor) - top.div_ceil(factor)
}

/// The decompressed size of a block.
fn block_bytes(header: &Header, width: usize, top: usize, rows: usize) -> usize {
    let channels = header.channels.list.iter();
    channels
        .map(|c| {
            let samples = width / c.sampling.0 * stored_rows(top, rows, c.sampling.1);
            samples * c.sample_type.bytes_per_sample()
        })
        .sum()
}

/// Decompress a block of a restored part: rows of channel runs, without the
/// runs a subsampled channel does not store.
pub(super) fn decompress(chunk: Chunk, header: &Header) -> Result<UncompressedBlock, PsdError> {
    let bounds = header
        .get_block_data_indices(&chunk.compressed_block)
        .and_then(|block| header.get_absolute_block_pixel_coordinates(block))
        .map_err(exr_error)?;
    let CompressedBlock::ScanLine(block) = chunk.compressed_block else {
        return Err(invalid("damaged OpenEXR file: block type"));
    };
    let position = bounds.position.to_usize("block").map_err(exr_error)?;
    let (width, rows) = (bounds.size.0, bounds.size.1);
    let size = block_bytes(header, width, position.1, rows);
    let data = block.compressed_pixels_le;
    let data = if data.len() == size {
        // Stored raw because compression did not make it smaller.
        data
    } else {
        match header.compression {
            Compression::Uncompressed => {
                return Err(invalid("damaged OpenEXR file: block size"));
            }
            Compression::RLE | Compression::ZIP1 | Compression::ZIP16 => {
                let samples = ChannelDescription::new("Y", SampleType::F16, false);
                section(header.compression, samples, Vec2(size / 2, 1), data)?
            }
            Compression::B44 | Compression::B44A => b44(&data, header, position.1, bounds.size)?,
            _ => header
                .compression
                .decompress_image_section_from_le(header, data, bounds, false)
                .map_err(exr_error)?,
        }
    };
    Ok(UncompressedBlock {
        index: BlockIndex {
            layer: chunk.layer_index,
            pixel_position: position,
            pixel_size: bounds.size,
            level: Vec2(0, 0),
        },
        data,
    })
}

/// Decompress `data` as an image of one full-resolution channel.
fn section(
    compression: Compression,
    channel: ChannelDescription,
    size: Vec2<usize>,
    data: Vec<u8>,
) -> Result<Vec<u8>, PsdError> {
    let header = Header::new("".into(), size, std::iter::once(channel).collect()).with_encoding(
        compression,
        BlockDescription::ScanLines,
        exr::meta::attribute::LineOrder::Increasing,
    );
    compression
        .decompress_image_section_from_le(
            &header,
            data,
            IntegerBounds::new(Vec2(0, 0), size),
            false,
        )
        .map_err(exr_error)
}

/// B44 stores one channel after the other: half samples in 4x4 cells of 3 or 14
/// bytes, others raw. The crate gets the size of a subsampled one wrong, so
/// each is decompressed as an image of its own, padded to whole cells.
fn b44(data: &[u8], header: &Header, top: usize, size: Vec2<usize>) -> Result<Vec<u8>, PsdError> {
    const CELL: usize = 4;
    /// The third byte of a 3-byte cell is at least this.
    const FLAT: u8 = 13 << 2;
    let short = || invalid("damaged OpenEXR file: block size");
    let mut rest = data;
    // Each channel's rows and the bytes from one to the next.
    let mut planes = Vec::with_capacity(header.channels.list.len());
    for channel in &header.channels.list {
        let sampling = channel.sampling;
        let (width, rows) = (size.0 / sampling.0, stored_rows(top, size.1, sampling.1));
        let half = channel.sample_type == SampleType::F16;
        if !half || rows == 0 {
            let stride = width * channel.sample_type.bytes_per_sample();
            let (raw, after) = rest.split_at_checked(stride * rows).ok_or_else(short)?;
            rest = after;
            planes.push((raw.to_vec(), stride));
            continue;
        }
        let padded = Vec2(width.next_multiple_of(CELL), rows.next_multiple_of(CELL));
        let mut end = 0;
        for _ in 0..(padded.0 / CELL) * (padded.1 / CELL) {
            end += match rest.get(end + 2) {
                Some(shift) if *shift >= FLAT => 3,
                Some(_) => 14,
                None => return Err(short()),
            };
        }
        let (cells, after) = rest.split_at_checked(end).ok_or_else(short)?;
        rest = after;
        let mut whole = channel.clone();
        whole.sampling = Vec2(1, 1);
        // A cell never takes the 32 bytes it unpacks to, so the crate cannot
        // mistake this for a raw block.
        let plane = section(header.compression, whole, padded, cells.to_vec())?;
        planes.push((plane, padded.0 * 2));
    }
    let mut out = Vec::with_capacity(block_bytes(header, size.0, top, size.1));
    let mut lines: Vec<_> = planes.iter().map(|(p, stride)| p.chunks(*stride)).collect();
    for row in top..top + size.1 {
        for (channel, lines) in header.channels.list.iter().zip(&mut lines) {
            if row.is_multiple_of(channel.sampling.1) {
                let bytes = size.0 / channel.sampling.0 * channel.sample_type.bytes_per_sample();
                let line = lines.next().and_then(|line| line.get(..bytes));
                out.extend_from_slice(line.ok_or_else(short)?);
            }
        }
    }
    Ok(out)
}
