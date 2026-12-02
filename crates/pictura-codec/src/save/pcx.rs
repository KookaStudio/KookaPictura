//! PCX raster writer.

use super::{over_white, Raster};
use crate::error::PsdError;
use pictura_core::ColorMode;

pub(super) fn write(raster: &Raster, palette_count: Option<usize>) -> Result<Vec<u8>, PsdError> {
    let (width, height) = (raster.width, raster.height);
    if width == 0 || height == 0 || width > 65_536 || height > 65_536 {
        return Err(PsdError::Unsupported("PCX dimensions".into()));
    }
    let n = (width as usize)
        .checked_mul(height as usize)
        .ok_or_else(|| PsdError::Invalid("PCX dimensions".into()))?;
    let rgba_len = n
        .checked_mul(4)
        .ok_or_else(|| PsdError::Invalid("PCX dimensions".into()))?;
    if raster.rgba.len() < rgba_len {
        return Err(PsdError::Invalid("short PCX source".into()));
    }
    if raster.mode == ColorMode::Grayscale
        && raster.rgba[..rgba_len]
            .chunks_exact(4)
            .all(|p| p[0] == p[1] && p[1] == p[2])
    {
        let gray: Vec<u8> = raster.rgba[..rgba_len]
            .chunks_exact(4)
            .map(|p| over_white(p[0], p[3]))
            .collect();
        let mut palette = [0u8; 768];
        for i in 0..256 {
            palette[i] = i as u8;
            palette[256 + i] = i as u8;
            palette[512 + i] = i as u8;
        }
        return write_indexed(width, height, &gray, &palette, 8, None, true);
    }
    if let (Some(palette), Some(indices)) = (&raster.palette, &raster.indices) {
        if indices.len() == n
            && indices.iter().enumerate().all(|(i, &index)| {
                let index = usize::from(index);
                let pixel = &raster.rgba[i * 4..i * 4 + 4];
                pixel
                    == [
                        palette[index],
                        palette[256 + index],
                        palette[512 + index],
                        255,
                    ]
            })
        {
            let used_max = usize::from(indices.iter().copied().max().unwrap_or(0));
            let palette_max = (0..256)
                .rfind(|&i| palette_color(palette, i) != [0, 0, 0])
                .unwrap_or(0);
            let maximum = used_max
                .max(palette_max)
                .max(palette_count.unwrap_or(1).saturating_sub(1));
            let black_white = palette_color(palette, 0) == [0, 0, 0]
                && palette_color(palette, 1) == [255, 255, 255];
            let cga = if maximum < 4 {
                find_cga_palette(palette)
            } else {
                None
            };
            let depth = if maximum < 2 && black_white {
                1
            } else if cga.is_some() {
                2
            } else if maximum < 16 {
                4
            } else {
                8
            };
            return write_indexed(width, height, indices, palette, depth, cga, false);
        }
    }
    let stride = row_stride(width, 8)?;
    let mut out = header(width, height, stride, 8, 3, 5);
    let mut row = vec![0u8; stride];
    for y in 0..height as usize {
        for channel in 0..3 {
            for x in 0..width as usize {
                let offset = (y * width as usize + x) * 4;
                row[x] = over_white(raster.rgba[offset + channel], raster.rgba[offset + 3]);
            }
            encode_row(&row, &mut out);
        }
    }
    Ok(out)
}

fn row_stride(width: u32, bits: u8) -> Result<usize, PsdError> {
    let bytes = (width as usize * usize::from(bits)).div_ceil(8);
    let stride = (bytes + 1) & !1;
    if stride > u16::MAX as usize {
        return Err(PsdError::Unsupported("PCX row stride".into()));
    }
    Ok(stride)
}

fn header(width: u32, height: u32, stride: usize, bits: u8, planes: u8, version: u8) -> Vec<u8> {
    let mut out = vec![0u8; 128];
    out[0] = 10;
    out[1] = version;
    out[2] = 1;
    out[3] = bits;
    out[8..10].copy_from_slice(&((width - 1) as u16).to_le_bytes());
    out[10..12].copy_from_slice(&((height - 1) as u16).to_le_bytes());
    out[65] = planes;
    out[66..68].copy_from_slice(&(stride as u16).to_le_bytes());
    out[68..70].copy_from_slice(&1u16.to_le_bytes());
    out
}

fn palette_color(palette: &[u8; 768], index: usize) -> [u8; 3] {
    [palette[index], palette[256 + index], palette[512 + index]]
}

fn find_cga_palette(palette: &[u8; 768]) -> Option<(u8, u8)> {
    for background in 0..16u8 {
        for selector in (0..=224u8).step_by(32) {
            if (0..4).all(|i| {
                palette_color(palette, i) == crate::pcx::cga_color(background << 4, selector, i)
            }) {
                return Some((background << 4, selector));
            }
        }
    }
    None
}

fn write_indexed(
    width: u32,
    height: u32,
    indices: &[u8],
    palette: &[u8; 768],
    bits: u8,
    cga: Option<(u8, u8)>,
    gray: bool,
) -> Result<Vec<u8>, PsdError> {
    let stride = row_stride(width, bits)?;
    let mut out = header(
        width,
        height,
        stride,
        bits,
        1,
        if bits == 2 { 3 } else { 5 },
    );
    if gray {
        out[68..70].copy_from_slice(&2u16.to_le_bytes());
    }
    if bits == 2 {
        let (background, selector) = cga.expect("CGA geometry requires its palette");
        out[16] = background;
        out[19] = selector;
    } else if bits < 8 {
        for i in 0..16 {
            out[16 + i * 3..19 + i * 3].copy_from_slice(&palette_color(palette, i));
        }
    }
    let mut row = vec![0u8; stride];
    let per_byte = 8 / usize::from(bits);
    for y in 0..height as usize {
        row.fill(0);
        let start = y * width as usize;
        for x in 0..width as usize {
            let shift = 8 - usize::from(bits) * (1 + x % per_byte);
            row[x / per_byte] |= indices[start + x] << shift;
        }
        encode_row(&row, &mut out);
    }
    if bits == 8 {
        out.push(12);
        for i in 0..256 {
            out.extend_from_slice(&palette_color(palette, i));
        }
    }
    Ok(out)
}

fn encode_row(row: &[u8], out: &mut Vec<u8>) {
    let mut i = 0;
    while i < row.len() {
        let value = row[i];
        let mut count = 1;
        while i + count < row.len() && row[i + count] == value && count < 63 {
            count += 1;
        }
        if count > 1 || value >= 0xC0 {
            out.push(0xC0 | count as u8);
        }
        out.push(value);
        i += count;
    }
}
