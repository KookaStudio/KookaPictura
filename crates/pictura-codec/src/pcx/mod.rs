//! PCX raster decoding.

use crate::ImageBudget;

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct PcxImage {
    pub width: u32,
    pub height: u32,
    pub rgba: Vec<u8>,
    pub native: Option<PcxNative>,
}

/// The lossless indexed or grayscale representation retained on open.
#[derive(Debug, Clone, PartialEq, Eq)]
pub enum PcxNative {
    Indexed {
        indices: Vec<u8>,
        palette: Box<[u8; 768]>,
        color_count: u16,
    },
    Grayscale {
        samples: Vec<u8>,
    },
}

#[derive(Debug, Clone, PartialEq, Eq, thiserror::Error)]
pub enum PcxError {
    #[error("malformed PCX: {0}")]
    Malformed(&'static str),
    #[error("unsupported PCX: {0}")]
    Unsupported(&'static str),
    #[error("PCX image exceeds the allocation budget")]
    Budget,
}

fn u16_at(bytes: &[u8], at: usize) -> u16 {
    u16::from_le_bytes([bytes[at], bytes[at + 1]])
}

/// Decode a PCX image to top-down, tightly packed RGBA pixels.
pub fn decode_pcx(bytes: &[u8], budget: ImageBudget) -> Result<PcxImage, PcxError> {
    if bytes.len() < 128 {
        return Err(PcxError::Malformed("header"));
    }
    let version = bytes[1];
    if bytes[0] != 10 || !matches!(version, 0 | 2 | 3 | 4 | 5) {
        return Err(PcxError::Malformed("signature or version"));
    }
    if !matches!(bytes[2], 0 | 1) {
        return Err(PcxError::Unsupported("encoding"));
    }
    let width = u32::from(
        u16_at(bytes, 8)
            .checked_sub(u16_at(bytes, 4))
            .ok_or(PcxError::Malformed("bounds"))?,
    ) + 1;
    let height = u32::from(
        u16_at(bytes, 10)
            .checked_sub(u16_at(bytes, 6))
            .ok_or(PcxError::Malformed("bounds"))?,
    ) + 1;
    let size = u64::from(width) * u64::from(height) * 4;
    if width > budget.max_dimension
        || height > budget.max_dimension
        || size > budget.max_alloc_bytes
    {
        return Err(PcxError::Budget);
    }
    let size = usize::try_from(size).map_err(|_| PcxError::Budget)?;
    let (bits, planes) = (bytes[3], bytes[65]);
    if bits == 8 && planes == 4 {
        return Err(PcxError::Unsupported("ambiguous fourth plane"));
    }
    let rgb = (bits, planes) == (8, 3);
    let indexed = matches!(bits, 1 | 2 | 4 | 8)
        && (1..=4).contains(&planes)
        && u16::from(bits) * u16::from(planes) <= 8;
    if !rgb && !indexed {
        return Err(PcxError::Unsupported("pixel layout"));
    }
    let stride = usize::from(u16_at(bytes, 66));
    let minimum = (width as usize * usize::from(bits)).div_ceil(8);
    if stride < minimum {
        return Err(PcxError::Malformed("row stride"));
    }
    let row_len = stride
        .checked_mul(usize::from(planes))
        .ok_or(PcxError::Budget)?;
    let combined = (size as u64)
        .checked_add(row_len as u64)
        .and_then(|total| total.checked_add(if indexed { size as u64 / 4 + 768 } else { 0 }))
        .ok_or(PcxError::Budget)?;
    if combined > budget.max_alloc_bytes {
        return Err(PcxError::Budget);
    }
    let depth = u16::from(bits) * u16::from(planes);
    let candidate = if indexed && depth > 4 {
        bytes
            .len()
            .checked_sub(769)
            .filter(|&at| at >= 128 && bytes[at] == 12)
    } else {
        None
    };
    let data_end = if indexed && depth > 4 && u16_at(bytes, 68) != 2 {
        candidate.ok_or(PcxError::Malformed("missing palette"))?
    } else {
        bytes.len()
    };
    let mut row = vec![0; row_len];
    let mut image = PcxImage {
        width,
        height,
        rgba: vec![0; size],
        native: None,
    };
    let mut pos = 128;
    for y in 0..height as usize {
        decode_row(&bytes[..data_end], &mut pos, bytes[2], &mut row)?;
        for x in 0..width as usize {
            let dst = (y * width as usize + x) * 4;
            if rgb {
                image.rgba[dst..dst + 4].copy_from_slice(&[
                    row[x],
                    row[stride + x],
                    row[2 * stride + x],
                    255,
                ]);
            } else {
                let mut index = 0u8;
                let mask = ((1u16 << bits) - 1) as u8;
                let per_byte = 8 / usize::from(bits);
                let shift = 8 - usize::from(bits) * (1 + x % per_byte);
                for plane in 0..usize::from(planes) {
                    let sample = (row[plane * stride + x / per_byte] >> shift) & mask;
                    index |= sample << (plane * usize::from(bits));
                }
                image.rgba[dst] = index;
                image.rgba[dst + 3] = 255;
            }
        }
    }
    if !indexed {
        return Ok(image);
    }
    let trailer = candidate.filter(|&at| at >= pos);
    if depth > 4 && trailer.is_none() && u16_at(bytes, 68) != 2 {
        return Err(PcxError::Malformed("missing palette"));
    }
    let indices: Vec<u8> = image.rgba.as_chunks::<4>().0.iter().map(|p| p[0]).collect();
    let mut palette = Box::new([0u8; 768]);
    for index in 0..(1usize << depth) {
        let color = if let Some(at) = trailer {
            let at = at + 1 + index * 3;
            [bytes[at], bytes[at + 1], bytes[at + 2]]
        } else if depth > 4 {
            [index as u8; 3]
        } else if matches!(version, 2 | 5) {
            let at = 16 + index * 3;
            [bytes[at], bytes[at + 1], bytes[at + 2]]
        } else if depth == 1 {
            [if index == 0 { 0 } else { 255 }; 3]
        } else if depth == 2 {
            cga_color(bytes[16], bytes[19], index)
        } else {
            EGA_COLORS[index]
        };
        palette[index] = color[0];
        palette[256 + index] = color[1];
        palette[512 + index] = color[2];
    }
    let gray = depth == 8
        && u16_at(bytes, 68) == 2
        && (0..256).all(|i| {
            palette[i] == i as u8 && palette[256 + i] == i as u8 && palette[512 + i] == i as u8
        });
    for pixel in image.rgba.as_chunks_mut::<4>().0 {
        let index = usize::from(pixel[0]);
        pixel[..3].copy_from_slice(&[palette[index], palette[256 + index], palette[512 + index]]);
    }
    image.native = Some(if gray {
        PcxNative::Grayscale { samples: indices }
    } else {
        PcxNative::Indexed {
            indices,
            palette,
            color_count: 1u16 << depth,
        }
    });
    Ok(image)
}

const EGA_COLORS: [[u8; 3]; 16] = [
    [0, 0, 0],
    [0, 0, 170],
    [0, 170, 0],
    [0, 170, 170],
    [170, 0, 0],
    [170, 0, 170],
    [170, 85, 0],
    [170, 170, 170],
    [85, 85, 85],
    [85, 85, 255],
    [85, 255, 85],
    [85, 255, 255],
    [255, 85, 85],
    [255, 85, 255],
    [255, 255, 85],
    [255, 255, 255],
];

pub(crate) fn cga_color(background: u8, selector: u8, index: usize) -> [u8; 3] {
    if index == 0 {
        return EGA_COLORS[usize::from(background >> 4)];
    }
    let base = if selector & 0x80 != 0 {
        [3, 4, 7]
    } else if selector & 0x40 != 0 {
        [3, 5, 7]
    } else {
        [2, 4, 6]
    };
    let bright = if selector & 0x20 != 0 { 8 } else { 0 };
    EGA_COLORS[base[index - 1] + bright]
}

fn decode_row(bytes: &[u8], pos: &mut usize, encoding: u8, row: &mut [u8]) -> Result<(), PcxError> {
    let mut out = 0;
    while out < row.len() {
        let token = *bytes.get(*pos).ok_or(PcxError::Malformed("row"))?;
        *pos += 1;
        let (count, value) = if encoding == 1 && token & 0xC0 == 0xC0 {
            let count = usize::from(token & 0x3F);
            let value = *bytes.get(*pos).ok_or(PcxError::Malformed("run"))?;
            *pos += 1;
            (count, value)
        } else {
            (1, token)
        };
        if count == 0 || count > row.len() - out {
            return Err(PcxError::Malformed("run length"));
        }
        row[out..out + count].fill(value);
        out += count;
    }
    Ok(())
}

#[cfg(test)]
mod tests;
