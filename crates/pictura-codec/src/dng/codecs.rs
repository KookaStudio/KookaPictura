//! Strip and tile codecs beyond uncompressed and lossless JPEG (#1796): zlib
//! deflate (8), PackBits (32773), lossy JPEG (34892), the TIFF and DNG
//! predictors, and 16-, 24- and 32-bit floating-point words.
//!
//! Built from the DNG 1.4 specification, TIFF 6.0 and Adobe's TIFF Technical
//! Note 3 (the floating-point predictor).

use std::borrow::Cow;
use std::io::Read;

use image::ImageDecoder;

use super::tiff::Order;
use super::{invalid, unpack, unsupported};
use crate::error::PsdError;

pub(super) const DEFLATE: u64 = 8;
pub(super) const PACKBITS: u64 = 32773;
pub(super) const LOSSY_JPEG: u64 = 34892;

/// How one image's chunks are stored.
#[derive(Clone, Copy)]
pub(super) struct Format {
    pub compression: u64,
    pub bits: u32,
    pub float: bool,
    pub predictor: u64,
    /// Samples per pixel; predictor strides count in samples.
    pub spp: usize,
}

const SAMPLE_FORMAT_UINT: u64 = 1;
const SAMPLE_FORMAT_FLOAT: u64 = 3;

impl Format {
    /// Validates the tag combination; `lossy` admits compression 34892.
    pub(super) fn new(
        compression: u64,
        bits: u32,
        sample_format: u64,
        predictor: u64,
        spp: usize,
        lossy: bool,
    ) -> Result<Self, PsdError> {
        let float = match sample_format {
            SAMPLE_FORMAT_UINT => false,
            SAMPLE_FORMAT_FLOAT => true,
            _ => return Err(unsupported("signed samples")),
        };
        let format = Self {
            compression,
            bits,
            float,
            predictor,
            spp,
        };
        match compression {
            1 | 7 | DEFLATE | PACKBITS => {}
            LOSSY_JPEG if lossy => {}
            _ => return Err(unsupported(&format!("compression {compression}"))),
        }
        let bits_ok = match (float, compression) {
            (true, 7 | LOSSY_JPEG) => false,
            (true, _) => matches!(bits, 16 | 24 | 32),
            (false, 7) => (2..=16).contains(&bits),
            (false, LOSSY_JPEG) => bits == 8,
            (false, _) => (8..=16).contains(&bits),
        };
        if !bits_ok {
            let kind = if float { "floating-point" } else { "integer" };
            return Err(unsupported(&format!("{bits}-bit {kind} samples")));
        }
        let predictor_ok = match predictor {
            1 => true,
            _ if matches!(compression, 7 | LOSSY_JPEG) => false,
            2 | 34892 | 34893 => !float && matches!(bits, 8 | 16),
            3 | 34894 | 34895 => float,
            _ => false,
        };
        if !predictor_ok {
            return Err(unsupported(&format!("predictor {predictor}")));
        }
        Ok(format)
    }

    fn word_bytes(&self) -> usize {
        self.bits as usize / 8
    }

    /// Bytes of one decompressed row of `tw` samples.
    pub(super) fn row_bytes(&self, tw: usize) -> usize {
        if self.float {
            tw * self.word_bytes()
        } else {
            (tw * self.bits as usize).div_ceil(8)
        }
    }

    /// The predictor's stride in samples.
    fn stride(&self) -> usize {
        self.spp
            * match self.predictor {
                34892 | 34894 => 2,
                34893 | 34895 => 4,
                _ => 1,
            }
    }
}

/// The first `len` decompressed bytes of a chunk: shorter output fails, and
/// longer output is never produced.
fn decompress<'a>(data: &'a [u8], format: &Format, len: usize) -> Result<Cow<'a, [u8]>, PsdError> {
    match format.compression {
        DEFLATE => {
            let mut out = Vec::with_capacity(len);
            flate2::read::ZlibDecoder::new(data)
                .take(len as u64)
                .read_to_end(&mut out)
                .map_err(|e| invalid(&format!("deflate: {e}")))?;
            if out.len() < len {
                return Err(PsdError::Truncated);
            }
            Ok(Cow::Owned(out))
        }
        PACKBITS => {
            let mut out = vec![0u8; len];
            crate::read::decode_packbits(data, &mut out).map_err(|_| PsdError::Truncated)?;
            Ok(Cow::Owned(out))
        }
        _ => {
            let bytes = data.get(..len).ok_or(PsdError::Truncated)?;
            Ok(Cow::Borrowed(bytes))
        }
    }
}

/// Decodes `rows` rows of an integer chunk `tw` samples wide (compression 1,
/// 8 or 32773) into `put`, keeping the first `cols` samples of each row.
pub(super) fn decode_int(
    data: &[u8],
    format: &Format,
    order: Order,
    (tw, rows, cols): (usize, usize, usize),
    mut put: impl FnMut(usize, usize, u16),
) -> Result<(), PsdError> {
    let bytes = decompress(data, format, format.row_bytes(tw) * rows)?;
    if format.predictor == 1 {
        return unpack(&bytes, format.bits, order, tw, rows, cols, put);
    }
    let mut tile = vec![0u16; tw * rows];
    unpack(&bytes, format.bits, order, tw, rows, tw, |r, c, v| {
        tile[r * tw + c] = v
    })?;
    let (stride, mask) = (format.stride(), ((1u32 << format.bits) - 1) as u16);
    for (r, row) in tile.chunks_exact_mut(tw).enumerate() {
        for i in stride..tw {
            row[i] = row[i].wrapping_add(row[i - stride]) & mask;
        }
        row[..cols]
            .iter()
            .enumerate()
            .for_each(|(c, &v)| put(r, c, v));
    }
    Ok(())
}

/// Decodes `rows` rows of a floating-point chunk, as `decode_int` does.
pub(super) fn decode_float(
    data: &[u8],
    format: &Format,
    order: Order,
    (tw, rows, cols): (usize, usize, usize),
    mut put: impl FnMut(usize, usize, f32),
) -> Result<(), PsdError> {
    let (wb, row_bytes) = (format.word_bytes(), format.row_bytes(tw));
    let mut bytes = decompress(data, format, row_bytes * rows)?.into_owned();
    let mut word = [0u8; 4];
    for (r, row) in bytes.chunks_exact_mut(row_bytes).enumerate() {
        if format.predictor == 1 {
            for c in 0..cols {
                let w = &row[c * wb..][..wb];
                match order {
                    Order::Big => word[..wb].copy_from_slice(w),
                    Order::Little => w
                        .iter()
                        .rev()
                        .zip(&mut word[..wb])
                        .for_each(|(&b, o)| *o = b),
                }
                put(r, c, float_word(&word[..wb]));
            }
            continue;
        }
        let stride = format.stride();
        for i in stride..row_bytes {
            row[i] = row[i].wrapping_add(row[i - stride]);
        }
        // Byte plane `k` (most significant first) holds byte `k` of every word.
        for c in 0..cols {
            (0..wb).for_each(|k| word[k] = row[k * tw + c]);
            put(r, c, float_word(&word[..wb]));
        }
    }
    Ok(())
}

/// A big-endian half, DNG 24-bit or single float.
fn float_word(b: &[u8]) -> f32 {
    match *b {
        [a, b] => half_to_f32(u16::from_be_bytes([a, b])),
        [a, b, c] => fp24_to_f32([a, b, c]),
        [a, b, c, d] => f32::from_be_bytes([a, b, c, d]),
        _ => unreachable!("word size is validated"),
    }
}

/// Sign, exponent of `exp_bits` biased by `bias`, and `man_bits` of mantissa,
/// with IEEE denormals, infinities and NaN.
fn small_float(sign: bool, exp: u32, man: u32, exp_bits: u32, man_bits: u32, bias: i32) -> f32 {
    let max_exp = (1 << exp_bits) - 1;
    let frac = man as f64 / (1u64 << man_bits) as f64;
    let magnitude = if exp == 0 {
        frac * 2f64.powi(1 - bias)
    } else if exp == max_exp {
        if man == 0 {
            f64::INFINITY
        } else {
            f64::NAN
        }
    } else {
        (1.0 + frac) * 2f64.powi(exp as i32 - bias)
    };
    (if sign { -magnitude } else { magnitude }) as f32
}

pub(super) fn half_to_f32(h: u16) -> f32 {
    small_float(
        h & 0x8000 != 0,
        (h >> 10 & 0x1f) as u32,
        (h & 0x3ff) as u32,
        5,
        10,
        15,
    )
}

fn fp24_to_f32(b: [u8; 3]) -> f32 {
    small_float(
        b[0] & 0x80 != 0,
        (b[0] & 0x7f) as u32,
        u16::from_be_bytes([b[1], b[2]]) as u32,
        7,
        16,
        63,
    )
}

/// Decodes a lossy JPEG chunk of `tw` samples (`tw / spp` pixels) by `th`
/// rows into `put`, keeping `rows` rows of `cols` samples. The frame must
/// cover those and fit inside the chunk before it is decoded.
pub(super) fn decode_lossy_jpeg(
    data: &[u8],
    spp: usize,
    (tw, th, rows, cols): (usize, usize, usize, usize),
    mut put: impl FnMut(usize, usize, u16),
) -> Result<(), PsdError> {
    let decoder = image::codecs::jpeg::JpegDecoder::new(std::io::Cursor::new(data))
        .map_err(|e| invalid(&format!("lossy JPEG: {e}")))?;
    let (w, h) = decoder.dimensions();
    let (w, h) = (w as usize, h as usize);
    if w * spp < cols || h < rows || w * spp > tw || h > th {
        return Err(invalid("lossy JPEG frame does not match its tile"));
    }
    let channels = decoder.color_type().channel_count() as usize;
    let bytes_per = decoder.color_type().bytes_per_pixel() as usize;
    if channels != spp || bytes_per != spp {
        return Err(invalid("lossy JPEG component count"));
    }
    let mut pixels = vec![0u8; decoder.total_bytes() as usize];
    decoder
        .read_image(&mut pixels)
        .map_err(|e| invalid(&format!("lossy JPEG: {e}")))?;
    for r in 0..rows {
        let row = &pixels[r * w * spp..][..cols];
        row.iter()
            .enumerate()
            .for_each(|(c, &v)| put(r, c, v as u16));
    }
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn small_floats_decode() {
        assert_eq!(half_to_f32(0x3c00), 1.0);
        assert_eq!(half_to_f32(0xc000), -2.0);
        assert_eq!(half_to_f32(0x0001), 2f32.powi(-24));
        assert_eq!(half_to_f32(0x7c00), f32::INFINITY);
        assert!(half_to_f32(0x7e00).is_nan());
        assert_eq!(fp24_to_f32([0x3f, 0x00, 0x00]), 1.0);
        assert_eq!(fp24_to_f32([0x3f, 0x80, 0x00]), 1.5);
        assert_eq!(fp24_to_f32([0xc0, 0x00, 0x00]), -2.0);
    }

    #[test]
    fn predictor_needs_matching_samples() {
        assert!(Format::new(DEFLATE, 16, 1, 2, 1, false).is_ok());
        assert!(Format::new(DEFLATE, 12, 1, 2, 1, false).is_err());
        assert!(Format::new(DEFLATE, 32, 3, 34894, 1, false).is_ok());
        assert!(Format::new(DEFLATE, 16, 1, 3, 1, false).is_err());
        assert!(Format::new(7, 16, 1, 2, 1, false).is_err());
        assert!(Format::new(LOSSY_JPEG, 8, 1, 1, 3, false).is_err());
        assert!(Format::new(LOSSY_JPEG, 8, 1, 1, 3, true).is_ok());
        assert!(Format::new(1, 16, 2, 1, 1, false).is_err());
    }
}
