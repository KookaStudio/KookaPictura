//! Strip and tile codecs beyond uncompressed and lossless JPEG (#1796): zlib
//! deflate (8), PackBits (32773), lossy JPEG (34892), the TIFF and DNG
//! predictors, and 16-, 24- and 32-bit floating-point words.
//!
//! Built from the DNG 1.4 specification, TIFF 6.0 and Adobe's TIFF Technical
//! Note 3 (the floating-point predictor).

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
        // Lossless and lossy JPEG carry their own prediction; earlier readers
        // ignored a stray Predictor tag on them, so these do too.
        let predictor = if matches!(compression, 7 | LOSSY_JPEG) {
            1
        } else {
            predictor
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

/// A chunk's decompressed bytes, read one row at a time: a declared tile far
/// larger than its data never costs more than a row of memory.
enum Rows<'a> {
    Raw(&'a [u8]),
    Deflate(flate2::read::ZlibDecoder<&'a [u8]>),
    PackBits(PackBits<'a>),
}

impl<'a> Rows<'a> {
    fn new(data: &'a [u8], format: &Format) -> Self {
        match format.compression {
            DEFLATE => Self::Deflate(flate2::read::ZlibDecoder::new(data)),
            PACKBITS => Self::PackBits(PackBits {
                src: data,
                at: 0,
                run: 0,
                repeat: None,
            }),
            _ => Self::Raw(data),
        }
    }

    /// Fills `row` with the next decompressed bytes; short data fails.
    fn fill(&mut self, row: &mut [u8]) -> Result<(), PsdError> {
        match self {
            Self::Raw(data) => {
                let (head, rest) = data
                    .split_at_checked(row.len())
                    .ok_or(PsdError::Truncated)?;
                row.copy_from_slice(head);
                *data = rest;
                Ok(())
            }
            Self::Deflate(decoder) => decoder.read_exact(row).map_err(|e| match e.kind() {
                std::io::ErrorKind::UnexpectedEof => PsdError::Truncated,
                _ => invalid(&format!("deflate: {e}")),
            }),
            Self::PackBits(packbits) => packbits.fill(row),
        }
    }
}

/// A PackBits stream whose runs may cross the rows it is read in.
struct PackBits<'a> {
    src: &'a [u8],
    at: usize,
    /// Bytes left in the current run: a repeat of `repeat`, else a literal.
    run: usize,
    repeat: Option<u8>,
}

impl PackBits<'_> {
    fn byte(&mut self) -> Result<u8, PsdError> {
        let b = *self.src.get(self.at).ok_or(PsdError::Truncated)?;
        self.at += 1;
        Ok(b)
    }

    fn fill(&mut self, out: &mut [u8]) -> Result<(), PsdError> {
        let mut di = 0;
        while di < out.len() {
            if self.run == 0 {
                match self.byte()? as i8 {
                    -128 => continue,
                    c if c >= 0 => (self.run, self.repeat) = (c as usize + 1, None),
                    c => (self.run, self.repeat) = ((1 - c as i32) as usize, Some(self.byte()?)),
                }
            }
            let n = self.run.min(out.len() - di);
            match self.repeat {
                Some(v) => out[di..di + n].fill(v),
                None => {
                    let src = self
                        .src
                        .get(self.at..self.at + n)
                        .ok_or(PsdError::Truncated)?;
                    out[di..di + n].copy_from_slice(src);
                    self.at += n;
                }
            }
            self.run -= n;
            di += n;
        }
        Ok(())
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
    let mut source = Rows::new(data, format);
    let mut bytes = vec![0u8; format.row_bytes(tw)];
    if format.predictor == 1 {
        for r in 0..rows {
            source.fill(&mut bytes)?;
            unpack(&bytes, format.bits, order, tw, 1, cols, |_, c, v| {
                put(r, c, v)
            })?;
        }
        return Ok(());
    }
    let mut row = vec![0u16; tw];
    let (stride, mask) = (format.stride(), ((1u32 << format.bits) - 1) as u16);
    for r in 0..rows {
        source.fill(&mut bytes)?;
        unpack(&bytes, format.bits, order, tw, 1, tw, |_, c, v| row[c] = v)?;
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
    let mut source = Rows::new(data, format);
    let mut row = vec![0u8; row_bytes];
    let mut word = [0u8; 4];
    for r in 0..rows {
        source.fill(&mut row)?;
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
/// cover those and fit inside the chunk, and its pixels fit `max_bytes`,
/// before it is decoded.
pub(super) fn decode_lossy_jpeg(
    data: &[u8],
    spp: usize,
    max_bytes: u64,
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
    if decoder.total_bytes() > max_bytes {
        return Err(invalid("lossy JPEG frame exceeds the allocation budget"));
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
        // A stray predictor on lossless or lossy JPEG is ignored.
        assert_eq!(Format::new(7, 16, 1, 2, 1, false).unwrap().predictor, 1);
        assert_eq!(
            Format::new(LOSSY_JPEG, 8, 1, 2, 3, true).unwrap().predictor,
            1
        );
        assert!(Format::new(LOSSY_JPEG, 8, 1, 1, 3, false).is_err());
        assert!(Format::new(LOSSY_JPEG, 8, 1, 1, 3, true).is_ok());
        assert!(Format::new(1, 16, 2, 1, 1, false).is_err());
    }
}
