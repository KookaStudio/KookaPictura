//! IFF ILBM raster writer.

use super::{over_white, Raster};
use crate::error::PsdError;
use pictura_core::ColorMode;

pub(super) fn write(raster: &Raster, palette_count: Option<usize>) -> Result<Vec<u8>, PsdError> {
    let (width, height) = (raster.width, raster.height);
    if width == 0 || height == 0 || width > u16::MAX as u32 || height > u16::MAX as u32 {
        return Err(PsdError::Unsupported("IFF dimensions".into()));
    }
    let n = (width as usize)
        .checked_mul(height as usize)
        .ok_or_else(|| PsdError::Invalid("IFF dimensions".into()))?;
    let rgba_len = n
        .checked_mul(4)
        .ok_or_else(|| PsdError::Invalid("IFF dimensions".into()))?;
    if raster.rgba.len() < rgba_len {
        return Err(PsdError::Invalid("short IFF source".into()));
    }
    let pixels = raster.rgba[..rgba_len].as_chunks::<4>().0;
    let (indices, palette, planes) =
        if let Some(indexed) = indexed_source(raster, pixels, n, palette_count) {
            indexed
        } else if raster.mode == ColorMode::Grayscale
            && pixels
                .iter()
                .all(|pixel| pixel[0] == pixel[1] && pixel[1] == pixel[2])
        {
            let gray: Vec<u8> = pixels
                .iter()
                .map(|pixel| over_white(pixel[0], pixel[3]))
                .collect();
            let mut palette = [0u8; 768];
            for i in 0..256 {
                palette[i] = i as u8;
                palette[256 + i] = i as u8;
                palette[512 + i] = i as u8;
            }
            (gray, palette, 8u8)
        } else {
            quantized_source(width, height, &raster.rgba)?
        };
    let rowbytes = (width as usize).div_ceil(16) * 2;
    let mut body = Vec::new();
    let mut row = vec![0u8; rowbytes];
    for y in 0..height as usize {
        for plane in 0..usize::from(planes) {
            row.fill(0);
            for x in 0..width as usize {
                let index = indices[y * width as usize + x];
                if index & (1 << plane) != 0 {
                    row[x / 8] |= 0x80 >> (x % 8);
                }
            }
            encode_row(&row, &mut body);
        }
    }
    let mut form = Vec::new();
    form.extend_from_slice(b"ILBM");
    let mut bmhd = Vec::with_capacity(20);
    bmhd.extend_from_slice(&(width as u16).to_be_bytes());
    bmhd.extend_from_slice(&(height as u16).to_be_bytes());
    bmhd.extend_from_slice(&0i16.to_be_bytes());
    bmhd.extend_from_slice(&0i16.to_be_bytes());
    bmhd.push(planes);
    bmhd.push(0);
    bmhd.push(1);
    bmhd.push(0);
    bmhd.extend_from_slice(&0u16.to_be_bytes());
    bmhd.push(1);
    bmhd.push(1);
    let page_width = u16::try_from(width)
        .ok()
        .and_then(|w| i16::try_from(w).ok())
        .unwrap_or(0);
    let page_height = u16::try_from(height)
        .ok()
        .and_then(|h| i16::try_from(h).ok())
        .unwrap_or(0);
    bmhd.extend_from_slice(&page_width.to_be_bytes());
    bmhd.extend_from_slice(&page_height.to_be_bytes());
    push_chunk(&mut form, b"BMHD", &bmhd);
    let entries = 1usize << planes;
    let mut cmap = Vec::with_capacity(entries * 3);
    for index in 0..entries {
        cmap.extend_from_slice(&[palette[index], palette[256 + index], palette[512 + index]]);
    }
    push_chunk(&mut form, b"CMAP", &cmap);
    push_chunk(&mut form, b"BODY", &body);
    let size =
        u32::try_from(form.len()).map_err(|_| PsdError::Unsupported("IFF file size".into()))?;
    let mut out = Vec::with_capacity(form.len() + 8);
    out.extend_from_slice(b"FORM");
    out.extend_from_slice(&size.to_be_bytes());
    out.extend_from_slice(&form);
    Ok(out)
}

fn indexed_source(
    raster: &Raster,
    pixels: &[[u8; 4]],
    n: usize,
    palette_count: Option<usize>,
) -> Option<(Vec<u8>, [u8; 768], u8)> {
    let palette = *raster.palette.as_ref()?;
    let indices = raster.indices.as_ref()?;
    if indices.len() != n {
        return None;
    }
    if !indices.iter().enumerate().all(|(i, &index)| {
        let index = usize::from(index);
        let expected = [
            palette[index],
            palette[256 + index],
            palette[512 + index],
            255,
        ];
        pixels[i] == expected
    }) {
        return None;
    }
    let used_max = indices.iter().copied().max().unwrap_or(0);
    let palette_max = (0..256)
        .rfind(|&i| palette_color(&palette, i) != [0, 0, 0])
        .unwrap_or(0) as u8;
    let count_max = palette_count.unwrap_or(1).min(256).saturating_sub(1) as u8;
    let maximum = used_max.max(palette_max).max(count_max);
    let planes = if maximum == 0 {
        1
    } else {
        (8 - maximum.leading_zeros()) as u8
    };
    Some((indices.clone(), palette, planes))
}

fn palette_color(palette: &[u8; 768], index: usize) -> [u8; 3] {
    [palette[index], palette[256 + index], palette[512 + index]]
}

fn quantized_source(
    width: u32,
    height: u32,
    rgba: &[u8],
) -> Result<(Vec<u8>, [u8; 768], u8), PsdError> {
    let options = crate::web::PaletteOptions {
        reduction: crate::web::ColorReduction::Adaptive,
        colors: 256,
        dither: crate::web::Dither::None,
        amount: 0,
        transparency: false,
        mapped_transparency: false,
        matte: [255, 255, 255],
    };
    let indexed = if crate::web::indexed_document_exact_fits(rgba, width, height, options, &[]) {
        crate::web::quantize_document_indexed(rgba, width, height, options, &[], true)
    } else {
        Some(crate::web::quantize(rgba, width, height, options))
    }
    .ok_or_else(|| PsdError::Invalid("IFF palette".into()))?;
    let colors = indexed.palette.len().clamp(1, 256);
    let mut palette = [0u8; 768];
    for (index, color) in indexed.palette.iter().take(256).enumerate() {
        palette[index] = color[0];
        palette[256 + index] = color[1];
        palette[512 + index] = color[2];
    }
    let max_index = indexed.indices.iter().copied().max().unwrap_or(0);
    let maximum = max_index.max(colors.saturating_sub(1) as u8);
    let planes = if maximum == 0 {
        1
    } else {
        (8 - maximum.leading_zeros()) as u8
    };
    Ok((indexed.indices, palette, planes))
}

fn push_chunk(out: &mut Vec<u8>, id: &[u8; 4], data: &[u8]) {
    out.extend_from_slice(id);
    out.extend_from_slice(&(data.len() as u32).to_be_bytes());
    out.extend_from_slice(data);
    if !data.len().is_multiple_of(2) {
        out.push(0);
    }
}

fn encode_row(row: &[u8], out: &mut Vec<u8>) {
    let mut i = 0;
    while i < row.len() {
        let mut run = 1;
        while i + run < row.len() && row[i + run] == row[i] && run < 128 {
            run += 1;
        }
        if run >= 3 {
            out.push((257 - run) as u8);
            out.push(row[i]);
            i += run;
        } else {
            let start = i;
            let mut literal = 0;
            while i < row.len() && literal < 128 {
                if i + 2 < row.len() && row[i] == row[i + 1] && row[i] == row[i + 2] {
                    break;
                }
                i += 1;
                literal += 1;
            }
            if literal == 0 {
                out.push(0x81);
                out.push(row[i]);
                i += 1;
                continue;
            }
            out.push((literal - 1) as u8);
            out.extend_from_slice(&row[start..start + literal]);
        }
    }
}
