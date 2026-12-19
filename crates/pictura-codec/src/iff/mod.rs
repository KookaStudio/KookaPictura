//! Amiga IFF ILBM raster decoding.

use crate::ImageBudget;

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct IffImage {
    pub width: u32,
    pub height: u32,
    pub rgba: Vec<u8>,
    pub native: Option<IffNative>,
}

/// The lossless indexed representation retained on open.
#[derive(Debug, Clone, PartialEq, Eq)]
pub enum IffNative {
    Indexed {
        indices: Vec<u8>,
        palette: Box<[u8; 768]>,
        color_count: u16,
    },
}

#[derive(Debug, Clone, PartialEq, Eq, thiserror::Error)]
pub enum IffError {
    #[error("malformed IFF: {0}")]
    Malformed(&'static str),
    #[error("unsupported IFF: {0}")]
    Unsupported(&'static str),
    #[error("IFF image exceeds the allocation budget")]
    Budget,
}

const CAMG_EHB: u32 = 0x80;
const CAMG_HAM: u32 = 0x800;

fn be_u16(bytes: &[u8], at: usize) -> u16 {
    u16::from_be_bytes([bytes[at], bytes[at + 1]])
}

fn be_u32(bytes: &[u8], at: usize) -> u32 {
    u32::from_be_bytes([bytes[at], bytes[at + 1], bytes[at + 2], bytes[at + 3]])
}

fn set_color(palette: &mut [u8; 768], index: usize, color: [u8; 3]) {
    palette[index] = color[0];
    palette[256 + index] = color[1];
    palette[512 + index] = color[2];
}

fn palette_color(palette: &[u8; 768], index: usize) -> [u8; 3] {
    [palette[index], palette[256 + index], palette[512 + index]]
}

/// Decode an IFF ILBM image to top-down, tightly packed RGBA pixels.
pub fn decode_iff(bytes: &[u8], budget: ImageBudget) -> Result<IffImage, IffError> {
    if bytes.len() < 12 {
        return Err(IffError::Malformed("header"));
    }
    if &bytes[0..4] != b"FORM" {
        return Err(IffError::Malformed("signature"));
    }
    let form_size = be_u32(bytes, 4) as usize;
    if form_size < 4 {
        return Err(IffError::Malformed("form size"));
    }
    let form_end = 8usize
        .checked_add(form_size)
        .ok_or(IffError::Malformed("form size"))?;
    if form_end > bytes.len() {
        return Err(IffError::Malformed("truncated form"));
    }
    if &bytes[8..12] != b"ILBM" {
        return Err(IffError::Unsupported("form type"));
    }
    let (bmhd, cmap, camg, body) = scan_chunks(bytes, form_end)?;
    let bmhd = bmhd.ok_or(IffError::Malformed("missing BMHD"))?;
    if bmhd.len() < 20 {
        return Err(IffError::Malformed("BMHD"));
    }
    let width = u32::from(be_u16(bmhd, 0));
    let height = u32::from(be_u16(bmhd, 2));
    let planes = bmhd[8];
    let masking = bmhd[9];
    let compression = bmhd[10];
    let transparent = be_u16(bmhd, 12);
    if width == 0 || height == 0 {
        return Err(IffError::Malformed("dimensions"));
    }
    if planes == 0 || planes > 8 {
        return Err(IffError::Unsupported("bitplanes"));
    }
    if masking > 3 {
        return Err(IffError::Malformed("masking"));
    }
    if masking == 3 {
        return Err(IffError::Unsupported("lasso mask"));
    }
    if compression > 1 {
        return Err(IffError::Unsupported("compression"));
    }
    if width > budget.max_dimension || height > budget.max_dimension {
        return Err(IffError::Budget);
    }
    let n = (width as usize)
        .checked_mul(height as usize)
        .ok_or(IffError::Budget)?;
    let rgba_size = n.checked_mul(4).ok_or(IffError::Budget)?;
    if rgba_size as u64 > budget.max_alloc_bytes {
        return Err(IffError::Budget);
    }
    let rowbytes = (width as usize).div_ceil(16) * 2;
    let total_planes = usize::from(planes) + usize::from(masking == 1);
    let row_alloc = rowbytes.checked_mul(total_planes).ok_or(IffError::Budget)?;
    let combined = rgba_size
        .checked_add(n)
        .and_then(|total| total.checked_add(row_alloc))
        .ok_or(IffError::Budget)?;
    if combined as u64 > budget.max_alloc_bytes {
        return Err(IffError::Budget);
    }
    let body = body.ok_or(IffError::Malformed("missing BODY"))?;
    let camg = camg.unwrap_or(0);
    let ham = camg & CAMG_HAM != 0;
    let ehb = !ham && camg & CAMG_EHB != 0;
    if ham && planes != 6 && planes != 8 {
        return Err(IffError::Unsupported("HAM plane count"));
    }
    if ehb && planes != 6 {
        return Err(IffError::Unsupported("EHB plane count"));
    }
    let palette_entries = if ham && planes == 6 {
        16
    } else if ham {
        64
    } else if ehb {
        32
    } else {
        1usize << planes
    };
    let mut palette = Box::new([0u8; 768]);
    if let Some(cmap) = cmap {
        if cmap.is_empty() || !cmap.len().is_multiple_of(3) || cmap.len() / 3 > 256 {
            return Err(IffError::Malformed("CMAP"));
        }
        for index in 0..(cmap.len() / 3).min(palette_entries) {
            set_color(
                &mut palette,
                index,
                [cmap[index * 3], cmap[index * 3 + 1], cmap[index * 3 + 2]],
            );
        }
    } else {
        for index in 0..palette_entries {
            let value = (index * 255 / (palette_entries - 1)) as u8;
            set_color(&mut palette, index, [value, value, value]);
        }
    }
    let mut expanded = palette.clone();
    if ehb {
        for index in 0..32 {
            let [r, g, b] = palette_color(&palette, index);
            set_color(&mut expanded, 32 + index, [r >> 1, g >> 1, b >> 1]);
        }
    }
    let active_palette: &[u8; 768] = if ehb { &expanded } else { &palette };
    let color_count = if ehb {
        64u16
    } else if ham && planes == 6 {
        16
    } else if ham {
        64
    } else {
        1u16 << planes
    };

    let mut reader = BodyReader {
        bytes: body,
        pos: 0,
    };
    let mut row = vec![0u8; row_alloc];
    let mut rgba = vec![0u8; rgba_size];
    let mut indices = (!ham).then(|| vec![0u8; n]);
    let mut all_opaque = true;
    for y in 0..height as usize {
        for plane in 0..total_planes {
            let at = plane * rowbytes;
            reader.row(compression == 1, &mut row[at..at + rowbytes])?;
        }
        let mask_row = (masking == 1).then(|| &row[usize::from(planes) * rowbytes..]);
        if ham {
            let mut current = [0u8; 3];
            for x in 0..width as usize {
                let index = pixel_index(&row, rowbytes, usize::from(planes), x);
                let (control, data) = if planes == 6 {
                    (index >> 4, index & 0x0F)
                } else {
                    (index >> 6, index & 0x3F)
                };
                let component = if planes == 6 {
                    (data * 0x11) as u8
                } else {
                    ((data << 2) | (data >> 4)) as u8
                };
                match control {
                    0 => current = palette_color(&palette, usize::from(data)),
                    1 => current[2] = component,
                    2 => current[0] = component,
                    _ => current[1] = component,
                }
                let alpha = mask_alpha(masking, transparent, index, mask_row, x);
                all_opaque &= alpha == 255;
                let dst = (y * width as usize + x) * 4;
                rgba[dst..dst + 3].copy_from_slice(&current);
                rgba[dst + 3] = alpha;
            }
        } else {
            for x in 0..width as usize {
                let index = pixel_index(&row, rowbytes, usize::from(planes), x);
                let color = palette_color(active_palette, usize::from(index));
                let alpha = mask_alpha(masking, transparent, index, mask_row, x);
                all_opaque &= alpha == 255;
                let dst = (y * width as usize + x) * 4;
                rgba[dst..dst + 3].copy_from_slice(&color);
                rgba[dst + 3] = alpha;
                if let Some(indices) = indices.as_mut() {
                    indices[y * width as usize + x] = index as u8;
                }
            }
        }
    }
    let native = if ham || !all_opaque {
        None
    } else {
        Some(IffNative::Indexed {
            indices: indices.expect("non-HAM images collect indices"),
            palette: if ehb { expanded } else { palette },
            color_count,
        })
    };
    Ok(IffImage {
        width,
        height,
        rgba,
        native,
    })
}

type ChunkSet<'a> = (
    Option<&'a [u8]>,
    Option<&'a [u8]>,
    Option<u32>,
    Option<&'a [u8]>,
);

fn scan_chunks(bytes: &[u8], form_end: usize) -> Result<ChunkSet<'_>, IffError> {
    let mut bmhd = None;
    let mut cmap = None;
    let mut camg = None;
    let mut body = None;
    let mut pos = 12usize;
    while pos < form_end {
        if pos + 8 > form_end {
            return Err(IffError::Malformed("chunk header"));
        }
        let id = &bytes[pos..pos + 4];
        let len = be_u32(bytes, pos + 4) as usize;
        let start = pos + 8;
        let end = start
            .checked_add(len)
            .ok_or(IffError::Malformed("chunk length"))?;
        if end > form_end {
            return Err(IffError::Malformed("truncated chunk"));
        }
        let data = &bytes[start..end];
        match id {
            b"BMHD" if bmhd.is_none() => bmhd = Some(data),
            b"CMAP" if cmap.is_none() => cmap = Some(data),
            b"CAMG" => {
                if data.len() < 4 {
                    return Err(IffError::Malformed("CAMG"));
                }
                camg = camg.or(Some(be_u32(data, 0)));
            }
            b"BODY" if body.is_none() => body = Some(data),
            _ => {}
        }
        let next = end + (len & 1);
        if next > form_end && end != form_end {
            return Err(IffError::Malformed("chunk padding"));
        }
        pos = next.min(form_end);
    }
    Ok((bmhd, cmap, camg, body))
}

fn pixel_index(row: &[u8], rowbytes: usize, planes: usize, x: usize) -> u16 {
    let byte = x >> 3;
    let bit = 7 - (x & 7);
    let mut index = 0u16;
    for plane in 0..planes {
        let value = (row[plane * rowbytes + byte] >> bit) & 1;
        index |= u16::from(value) << plane;
    }
    index
}

fn mask_alpha(masking: u8, transparent: u16, index: u16, mask_row: Option<&[u8]>, x: usize) -> u8 {
    match masking {
        1 => {
            let bit = 7 - (x & 7);
            let opaque = mask_row.is_some_and(|row| (row[x >> 3] >> bit) & 1 != 0);
            if opaque {
                255
            } else {
                0
            }
        }
        2 if index == transparent => 0,
        _ => 255,
    }
}

struct BodyReader<'a> {
    bytes: &'a [u8],
    pos: usize,
}

impl BodyReader<'_> {
    fn row(&mut self, compressed: bool, out: &mut [u8]) -> Result<(), IffError> {
        if compressed {
            self.compressed_row(out)
        } else {
            let end = self
                .pos
                .checked_add(out.len())
                .ok_or(IffError::Malformed("BODY"))?;
            let source = self
                .bytes
                .get(self.pos..end)
                .ok_or(IffError::Malformed("BODY"))?;
            out.copy_from_slice(source);
            self.pos = end;
            Ok(())
        }
    }

    fn compressed_row(&mut self, out: &mut [u8]) -> Result<(), IffError> {
        let mut written = 0usize;
        while written < out.len() {
            let token = *self
                .bytes
                .get(self.pos)
                .ok_or(IffError::Malformed("BODY"))?;
            self.pos += 1;
            if token == 128 {
                continue;
            }
            if token < 128 {
                let count = usize::from(token) + 1;
                if count > out.len() - written {
                    return Err(IffError::Malformed("ByteRun1 literal"));
                }
                let end = self
                    .pos
                    .checked_add(count)
                    .ok_or(IffError::Malformed("BODY"))?;
                let source = self
                    .bytes
                    .get(self.pos..end)
                    .ok_or(IffError::Malformed("BODY"))?;
                out[written..written + count].copy_from_slice(source);
                self.pos = end;
                written += count;
            } else {
                let count = 257 - usize::from(token);
                let value = *self
                    .bytes
                    .get(self.pos)
                    .ok_or(IffError::Malformed("BODY"))?;
                self.pos += 1;
                if count > out.len() - written {
                    return Err(IffError::Malformed("ByteRun1 run"));
                }
                out[written..written + count].fill(value);
                written += count;
            }
        }
        Ok(())
    }
}

#[cfg(test)]
mod tests;
