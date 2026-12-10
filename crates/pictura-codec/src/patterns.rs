//! The document Patterns resource: the `Patt`/`Pat2`/`Pat3` additional-layer
//! information tagged blocks that hold pattern pixels.
//!
//! A pattern fill (`PtFl`) references a pattern by id; the pixels live in these
//! global tagged blocks in the Layer and Mask Information section, **not** in
//! image resource 1039 (that is the ICC profile). This derives a typed view
//! from the preserved [`Document::layer_section_extra`] bytes, mirroring
//! [`crate::smart_object`], and keeps whatever parsed when a block is malformed
//! rather than failing the file.

use std::sync::OnceLock;

use pictura_core::Document;

use crate::common::{is_psb_big_key, Reader};
use crate::descriptor::read_unicode_string;
use crate::error::PsdError;

/// One decoded pattern: its id, size, and row-major RGBA pixels (4 bytes each).
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct PatternPixels {
    pub pattern_id: String,
    pub width: u32,
    pub height: u32,
    pub rgba: Vec<u8>,
}

const MODE_BITMAP: u32 = 0;
const MODE_GRAYSCALE: u32 = 1;
const MODE_INDEXED: u32 = 2;
const MODE_RGB: u32 = 3;
const MODE_CMYK: u32 = 4;
const MODE_MULTICHANNEL: u32 = 7;
const MODE_DUOTONE: u32 = 8;
const MODE_LAB: u32 = 9;

/// Photoshop writes every pattern with 24 colour slots plus two alpha slots,
/// regardless of the image mode, and writes pixels only into the slots the
/// pattern uses. The decoder accepts that layout and skips a larger count.
pub(crate) const PHOTOSHOP_COLOR_SLOTS: usize = 24;
const INDEXED_PALETTE_BYTES: usize = 768;

/// Pattern planes are small, tileable images. This caps a pattern's (and each
/// channel's) rectangle so a crafted one cannot drive an unbounded allocation;
/// an over-cap pattern is skipped, never rendered as garbage. `1 << 24` is
/// 4096x4096, far above any realistic pattern (a few megapixels), and bounds a
/// single pattern's RGBA buffer to 64 MiB. Larger patterns are skipped and
/// render the placeholder.
pub(crate) const MAX_PATTERN_PIXELS: usize = 1 << 24;

static BUILTIN_PATTERNS: OnceLock<Vec<PatternPixels>> = OnceLock::new();

/// The project-authored patterns always available to the app.
///
/// They are deliberately small, opaque RGB tiles: enough to create a Pattern
/// Fill on a document that carries no `Patt` resource, without bundling an
/// Adobe preset. The app embeds the chosen one into the document when a fill
/// references it.
pub fn builtin_patterns() -> &'static [PatternPixels] {
    BUILTIN_PATTERNS.get_or_init(|| {
        vec![
            builtin("Pictura Checkerboard", |x, y| {
                if (x + y) % 2 == 0 {
                    32
                } else {
                    224
                }
            }),
            builtin(
                "Pictura Diagonal",
                |x, y| if (x + y) % 8 < 2 { 32 } else { 224 },
            ),
        ]
    })
}

fn builtin(id: &str, value: impl Fn(usize, usize) -> u8) -> PatternPixels {
    const SIZE: usize = 8;
    let mut rgba = Vec::with_capacity(SIZE * SIZE * 4);
    for y in 0..SIZE {
        for x in 0..SIZE {
            let v = value(x, y);
            rgba.extend_from_slice(&[v, v, v, 255]);
        }
    }
    PatternPixels {
        pattern_id: id.to_string(),
        width: SIZE as u32,
        height: SIZE as u32,
        rgba,
    }
}

/// Decode every pattern in the document's `Patt`/`Pat2`/`Pat3` tagged blocks.
///
/// Grayscale and RGB patterns are decoded; other colour modes, non-8-bit
/// planes, and malformed or over-sized rectangles are skipped. A malformed
/// block leaves the patterns already parsed in place. Never panics.
pub fn decode_patterns(doc: &Document) -> Vec<PatternPixels> {
    let mut out = Vec::new();
    let mut r = Reader::new(&doc.layer_section_extra);
    while r.remaining() >= 12 {
        let Ok(sig) = r.take(4) else { break };
        if sig != b"8BIM" {
            break;
        }
        let Ok(key) = r.take(4) else { break };
        let len = if doc.is_psb && is_psb_big_key(&arr4(key)) {
            match r.u64() {
                Ok(len) => usize::try_from(len).unwrap_or(usize::MAX),
                Err(_) => break,
            }
        } else {
            match r.u32() {
                Ok(len) => len as usize,
                Err(_) => break,
            }
        };
        let Ok(data) = r.take(len) else { break };
        // A global tagged block is padded externally to a 4-byte boundary.
        if r.skip((4 - len % 4) % 4).is_err() {
            break;
        }
        if matches!(key, b"Patt" | b"Pat2" | b"Pat3") {
            parse_patterns_block(data, &mut out);
        }
    }
    out
}

/// A `Patterns` list: repeated `u32`-length-prefixed, 4-byte-padded patterns.
fn parse_patterns_block(data: &[u8], out: &mut Vec<PatternPixels>) {
    let mut r = Reader::new(data);
    while r.remaining() >= 4 {
        let Ok(len) = r.u32() else { break };
        let len = len as usize;
        let Ok(body) = r.take(len) else { break };
        if r.skip((4 - len % 4) % 4).is_err() {
            break;
        }
        if let Some(pattern) = parse_pattern(body) {
            out.push(pattern);
        }
        // A malformed pattern is skipped; the next one starts at the length
        // boundary this iteration already consumed, so the walk stays bounded.
    }
}

fn parse_pattern(body: &[u8]) -> Option<PatternPixels> {
    parse_named_pattern(body).map(|(_, pixels)| pixels)
}

pub(crate) fn parse_named_pattern(body: &[u8]) -> Option<(String, PatternPixels)> {
    let mut r = Reader::new(body);
    if r.u32().ok()? != 1 {
        return None;
    }
    let mode = r.u32().ok()?;
    // Resolve the colour-plane count before reading any channel so a crafted
    // slot count cannot drive a large decode.
    let expected_color = color_planes(mode)?;
    let _vertical = r.i16().ok()?;
    let _horizontal = r.i16().ok()?;
    let name = read_unicode_string(&mut r).ok()?;
    let pattern_id = read_pascal_id(&mut r).ok()?;
    let palette = if mode == MODE_INDEXED {
        read_indexed_palette(&mut r).ok()?
    } else {
        None
    };
    let list = parse_channel_list(&mut r, expected_color).ok()?;
    let pixels = build_pixels(mode, pattern_id, list, palette.as_ref())?;
    Some((name.trim_end_matches('\0').to_string(), pixels))
}

/// The colour-plane count each documented pattern mode stores.
fn color_planes(mode: u32) -> Option<usize> {
    match mode {
        MODE_BITMAP | MODE_GRAYSCALE | MODE_INDEXED | MODE_MULTICHANNEL | MODE_DUOTONE => Some(1),
        MODE_RGB | MODE_LAB => Some(3),
        MODE_CMYK => Some(4),
        _ => None,
    }
}

/// Skip the palette an Indexed record may carry, so a caller that only needs
/// the record boundary stays aligned. The palette is 256 interleaved RGB
/// entries; standalone files normally append a colour count and transparent
/// index. A Virtual Memory Array version 3 immediately after the identifier
/// means the embedded form has no palette.
pub(crate) fn skip_indexed_palette(r: &mut Reader<'_>) -> Result<(), PsdError> {
    read_indexed_palette(r).map(|_| ())
}

struct IndexedPalette {
    colors: [u8; INDEXED_PALETTE_BYTES],
    transparent: Option<u8>,
}

fn read_indexed_palette(r: &mut Reader<'_>) -> Result<Option<IndexedPalette>, PsdError> {
    if looks_like_vma(r) {
        return Ok(None);
    }
    let colors: [u8; INDEXED_PALETTE_BYTES] = r
        .take(INDEXED_PALETTE_BYTES)?
        .try_into()
        .map_err(|_| PsdError::Truncated)?;
    let mut transparent = None;
    // The optional footer is two u16 values; a following version 3 is the
    // no-footer form.
    if next_u32(r).is_some_and(|value| value != 3) {
        let count = r.u16()?;
        let index = r.u16()?;
        if count > 0 && index < count {
            transparent = Some(index as u8);
        }
    }
    Ok(Some(IndexedPalette {
        colors,
        transparent,
    }))
}

/// Whether the bytes at the cursor are a plausible Virtual Memory Array header
/// rather than the start of an Indexed palette. A real palette can begin with
/// the version bytes `00 00 00 03`, so the version alone is not enough: the
/// length, the list's rectangle and its colour-slot count must also be
/// plausible.
fn looks_like_vma(r: &Reader<'_>) -> bool {
    if next_u32(r) != Some(3) {
        return false;
    }
    let Some(length) = u32_at(r, 4) else {
        return false;
    };
    let length = length as usize;
    if length < 20 || length > r.remaining().saturating_sub(8) {
        return false;
    }
    let Some(list) = r.data.get(r.pos + 8..r.pos + 8 + length) else {
        return false;
    };
    let top = u32::from_be_bytes(list[0..4].try_into().unwrap());
    let left = u32::from_be_bytes(list[4..8].try_into().unwrap());
    let bottom = u32::from_be_bytes(list[8..12].try_into().unwrap());
    let right = u32::from_be_bytes(list[12..16].try_into().unwrap());
    let color_slots = u32::from_be_bytes(list[16..20].try_into().unwrap());
    if !(1..=PHOTOSHOP_COLOR_SLOTS as u32).contains(&color_slots) {
        return false;
    }
    let width = u64::from(right.saturating_sub(left));
    let height = u64::from(bottom.saturating_sub(top));
    width > 0 && height > 0 && width.saturating_mul(height) <= MAX_PATTERN_PIXELS as u64
}

fn next_u32(r: &Reader<'_>) -> Option<u32> {
    r.data
        .get(r.pos..r.pos + 4)
        .map(|bytes| u32::from_be_bytes(bytes.try_into().unwrap()))
}

fn u32_at(r: &Reader<'_>, offset: usize) -> Option<u32> {
    r.data
        .get(r.pos + offset..r.pos + offset + 4)
        .map(|bytes| u32::from_be_bytes(bytes.try_into().unwrap()))
}

/// A `VirtualMemoryArrayList`: a rectangle plus `num_channels + 2` channel
/// arrays. The first `num_channels` slots are colour, the last two are the
/// alpha region (matching psd-tools' `get_pattern_color_channels`).
struct ChannelList {
    width: u32,
    height: u32,
    /// The mode's leading colour slots, in order. Every one must be written.
    color: Vec<Option<PatternChannel>>,
    /// The last written slot of the two-slot alpha region.
    alpha: Option<PatternChannel>,
}

/// One written channel plane with the rectangle it was decoded against.
struct PatternChannel {
    plane: Vec<u8>,
    width: usize,
    height: usize,
}

/// Parse the channel list. `expected_color` is the pattern's colour-plane count
/// (fixed by its image mode). The declared `num_channels` is Photoshop's colour
/// slot count: it may be 24 regardless of the mode, so only the leading
/// `expected_color` slots and the two alpha slots are decompressed. A count
/// below the mode's planes cannot carry its colour; a count above Photoshop's
/// 24 is not a pattern layout this decoder understands.
fn parse_channel_list(r: &mut Reader, expected_color: usize) -> Result<ChannelList, PsdError> {
    let version = r.u32()?;
    if version != 3 {
        return Err(PsdError::Unsupported(format!(
            "pattern channel list version {version}"
        )));
    }
    let len = r.u32()? as usize;
    let body = r.take(len)?;
    let mut br = Reader::new(body);
    let top = br.u32()?;
    let left = br.u32()?;
    let bottom = br.u32()?;
    let right = br.u32()?;
    let color_slots = br.u32()? as usize;
    if color_slots < expected_color || color_slots > PHOTOSHOP_COLOR_SLOTS {
        return Err(PsdError::Invalid(format!(
            "pattern colour slot count {color_slots} for a {expected_color}-plane mode"
        )));
    }
    let mut color = Vec::with_capacity(expected_color);
    let mut alpha = None;
    for slot in 0..color_slots + 2 {
        // The middle colour slots are read past without decompressing their
        // planes; only the mode's planes and the alpha region matter.
        let decode = slot < expected_color || slot >= color_slots;
        let channel = read_channel_array(&mut br, decode)?;
        if slot < expected_color {
            color.push(channel);
        } else if slot >= color_slots && channel.is_some() {
            alpha = channel;
        }
    }
    Ok(ChannelList {
        width: right.saturating_sub(left),
        height: bottom.saturating_sub(top),
        color,
        alpha,
    })
}

/// One `VirtualMemoryArray` channel. `None` when the slot is unwritten; an
/// error for a written channel this decoder cannot read (an unsupported depth
/// or an oversized rectangle), which skips the containing pattern. A slot whose
/// plane the caller does not need is skipped without decompression.
fn read_channel_array(r: &mut Reader, decode: bool) -> Result<Option<PatternChannel>, PsdError> {
    let is_written = r.u32()?;
    if is_written == 0 {
        return Ok(None);
    }
    let length = r.u32()? as usize;
    if length == 0 {
        return Ok(None);
    }
    let primary_depth = r.u32()?;
    let top = r.u32()?;
    let left = r.u32()?;
    let bottom = r.u32()?;
    let right = r.u32()?;
    let pixel_depth = r.u16()?;
    let compression = r.u8()?;
    // depth (4) + rectangle (16) + pixel_depth (2) + compression (1) = 23 bytes
    // precede the compressed data inside the declared length.
    let data_len = length
        .checked_sub(23)
        .ok_or_else(|| PsdError::Invalid("pattern channel length".into()))?;
    let data = r.take(data_len)?;
    if !decode {
        return Ok(None);
    }
    // `pixel_depth` is the field psd-tools uses to lay out the samples; the
    // primary depth is only a fallback when the pixel depth is absent.
    let depth = if matches!(pixel_depth, 1 | 8 | 16 | 32) {
        u32::from(pixel_depth)
    } else if matches!(primary_depth, 1 | 8 | 16 | 32) {
        primary_depth
    } else {
        return Err(PsdError::Unsupported(format!(
            "pattern channel depth {primary_depth}/{pixel_depth}"
        )));
    };
    let w = right.saturating_sub(left) as usize;
    let h = bottom.saturating_sub(top) as usize;
    if w == 0 || h == 0 {
        return Ok(None);
    }
    if w.checked_mul(h).is_none_or(|n| n > MAX_PATTERN_PIXELS) {
        return Err(PsdError::Invalid("pattern channel rectangle".into()));
    }
    let plane = decode_pattern_plane(compression, data, w, h, depth)?;
    Ok(Some(PatternChannel {
        plane,
        width: w,
        height: h,
    }))
}

/// Decode one channel plane at 1, 8, 16 or 32 bits and normalize it to one byte
/// per sample. 8-bit channels keep the codec's ZIP support; higher and lower
/// depths use the raw and PackBits encodings Photoshop writes for patterns.
fn decode_pattern_plane(
    compression: u8,
    data: &[u8],
    width: usize,
    height: usize,
    depth: u32,
) -> Result<Vec<u8>, PsdError> {
    match depth {
        8 => crate::read::decode_channel_data(compression as u16, data, width, height, false),
        1 => {
            let packed = decode_pattern_rows(compression, data, width.div_ceil(8), height)?;
            Ok(expand_one_bit(&packed, width, height))
        }
        16 => {
            let packed = decode_pattern_rows(compression, data, width * 2, height)?;
            Ok(packed
                .as_chunks::<2>()
                .0
                .iter()
                .map(|sample| normalize_16(u16::from_be_bytes(*sample)))
                .collect())
        }
        32 => {
            let packed = decode_pattern_rows(compression, data, width * 4, height)?;
            Ok(packed
                .as_chunks::<4>()
                .0
                .iter()
                .map(|sample| normalize_32(f32::from_be_bytes(*sample)))
                .collect())
        }
        _ => Err(PsdError::Unsupported(format!(
            "pattern channel depth {depth}"
        ))),
    }
}

fn decode_pattern_rows(
    compression: u8,
    data: &[u8],
    row_bytes: usize,
    height: usize,
) -> Result<Vec<u8>, PsdError> {
    match compression {
        0 => {
            let needed = row_bytes
                .checked_mul(height)
                .ok_or_else(|| PsdError::Invalid("pattern channel size".into()))?;
            if data.len() < needed {
                return Err(PsdError::Invalid("raw pattern channel too short".into()));
            }
            Ok(data[..needed].to_vec())
        }
        1 => crate::read::decode_rle_channel(data, row_bytes, height, false),
        compression => Err(PsdError::Unsupported(format!(
            "pattern channel compression {compression}"
        ))),
    }
}

fn expand_one_bit(bits: &[u8], width: usize, height: usize) -> Vec<u8> {
    let row_bytes = width.div_ceil(8);
    let mut out = vec![0u8; width * height];
    for y in 0..height {
        for x in 0..width {
            let byte = bits.get(y * row_bytes + x / 8).copied().unwrap_or(0);
            out[y * width + x] = if byte & (0x80 >> (x % 8)) != 0 {
                255
            } else {
                0
            };
        }
    }
    out
}

fn normalize_16(sample: u16) -> u8 {
    // Photoshop stores 16-bit samples across the full unsigned range; the rest
    // of the codec narrows the same way (`Samples::narrow_to_u8`).
    ((u32::from(sample) * 255 + 32_767) / 65_535) as u8
}

fn normalize_32(sample: f32) -> u8 {
    if sample.is_finite() {
        (sample.clamp(0.0, 1.0) * 255.0).round() as u8
    } else {
        0
    }
}

fn build_pixels(
    mode: u32,
    pattern_id: String,
    list: ChannelList,
    palette: Option<&IndexedPalette>,
) -> Option<PatternPixels> {
    let expected_color = color_planes(mode)?;
    let width = list.width;
    let height = list.height;
    let n = (width as usize).checked_mul(height as usize)?;
    if n == 0 || n > MAX_PATTERN_PIXELS {
        return None;
    }
    if list.color.len() != expected_color {
        return None;
    }
    // Require every leading colour plane: a pattern with a hole is skipped
    // rather than silently filled with black.
    let mut color = Vec::with_capacity(expected_color);
    for slot in &list.color {
        let channel = slot.as_ref()?;
        // Every decoded plane must have been read against the pattern's own
        // rectangle. A crafted pattern-level rectangle that disagrees (1x1
        // channels under a huge declared rect) is skipped here, before any
        // allocation.
        if channel.width != width as usize || channel.height != height as usize {
            return None;
        }
        color.push(channel.plane.as_slice());
    }
    // psd-tools' `draw_pattern_fill` takes the trailing written plane as alpha.
    let alpha = match &list.alpha {
        Some(channel) => {
            if channel.width != width as usize || channel.height != height as usize {
                return None;
            }
            Some(channel.plane.as_slice())
        }
        None => None,
    };

    let converted = match mode {
        MODE_CMYK => {
            let mut inks = Vec::with_capacity(n * 4);
            for plane in &color {
                inks.extend_from_slice(plane);
            }
            Some(crate::color_mode::cmyk_to_rgb(&inks))
        }
        MODE_LAB => {
            let mut lab = Vec::with_capacity(n * 3);
            for plane in &color {
                lab.extend_from_slice(plane);
            }
            Some(crate::color_mode::lab_to_rgb(&lab))
        }
        _ => None,
    };

    let mut rgba = vec![0u8; n.checked_mul(4)?];
    for i in 0..n {
        let (r, g, b) = match mode {
            MODE_BITMAP => {
                let value = 255 - *color[0].get(i)?;
                (value, value, value)
            }
            MODE_GRAYSCALE | MODE_MULTICHANNEL | MODE_DUOTONE => {
                let value = *color[0].get(i)?;
                (value, value, value)
            }
            MODE_INDEXED => {
                let index = *color[0].get(i)? as usize;
                match palette {
                    Some(palette) => (
                        palette.colors[index * 3],
                        palette.colors[index * 3 + 1],
                        palette.colors[index * 3 + 2],
                    ),
                    None => (index as u8, index as u8, index as u8),
                }
            }
            MODE_RGB => (*color[0].get(i)?, *color[1].get(i)?, *color[2].get(i)?),
            MODE_CMYK | MODE_LAB => {
                let rgb = converted.as_ref()?;
                (rgb[i], rgb[n + i], rgb[2 * n + i])
            }
            _ => return None,
        };
        let a = match alpha.and_then(|p| p.get(i)).copied() {
            Some(value) => value,
            None if mode == MODE_INDEXED
                && palette
                    .is_some_and(|palette| palette.transparent == color[0].get(i).copied()) =>
            {
                0
            }
            None => 255,
        };
        let o = i * 4;
        rgba[o] = r;
        rgba[o + 1] = g;
        rgba[o + 2] = b;
        rgba[o + 3] = a;
    }
    Some(PatternPixels {
        pattern_id,
        width,
        height,
        rgba,
    })
}

/// A Pascal pattern id: a `u8` length followed by that many ASCII bytes.
fn read_pascal_id(r: &mut Reader) -> Result<String, PsdError> {
    let len = r.u8()? as usize;
    let data = r.take(len)?;
    Ok(String::from_utf8_lossy(data).into_owned())
}

fn arr4(s: &[u8]) -> [u8; 4] {
    let mut a = [0u8; 4];
    a.copy_from_slice(&s[..4]);
    a
}

#[cfg(test)]
mod tests;
