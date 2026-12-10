//! The full-resolution tile encodings beyond lossless JPEG (#1796): deflate
//! and PackBits 16-bit samples, deflated half and single floats behind the
//! floating-point predictor, and lossy JPEG for linear images.

use std::io::Write;

use super::{invalid, ljpeg_encode, Value, TILE};
use crate::error::PsdError;

/// How `write_dng` stores the full-resolution tiles.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub enum DngEncoding {
    /// Compression 7, 16-bit samples.
    #[default]
    LosslessJpeg,
    /// Compression 8, 16-bit samples behind a horizontal predictor.
    Deflate,
    /// Compression 32773, 16-bit samples, every row packed alone.
    PackBits,
    /// Compression 8, `v / 65535` as IEEE halves behind the float predictor.
    Float16,
    /// Compression 8, `v / 65535` as IEEE singles behind the float predictor.
    Float32,
    /// Compression 34892, 8-bit gamma-encoded baseline JPEG; linear only.
    LossyJpeg,
}

const COMPRESSION_LJPEG: u16 = 7;
const COMPRESSION_DEFLATE: u16 = 8;
const COMPRESSION_PACKBITS: u16 = 32773;
const COMPRESSION_LOSSY_JPEG: u16 = 34892;
const LOSSY_QUALITY: u8 = 90;
const LOSSY_GAMMA: f64 = 2.2;

impl DngEncoding {
    /// Every encoding but lossless JPEG is DNG 1.4.
    pub(super) fn needs_dng_1_4(self) -> bool {
        self != Self::LosslessJpeg
    }

    pub(super) fn compression(self) -> u16 {
        match self {
            Self::LosslessJpeg => COMPRESSION_LJPEG,
            Self::Deflate | Self::Float16 | Self::Float32 => COMPRESSION_DEFLATE,
            Self::PackBits => COMPRESSION_PACKBITS,
            Self::LossyJpeg => COMPRESSION_LOSSY_JPEG,
        }
    }

    fn float_bytes(self) -> Option<usize> {
        match self {
            Self::Float16 => Some(2),
            Self::Float32 => Some(4),
            _ => None,
        }
    }

    /// The predictor and its stride in samples: DNG's X2 variants keep a
    /// mosaic's differences inside one CFA colour.
    fn predictor(self, spp: usize, mosaic: bool) -> (u16, usize) {
        match (self, mosaic) {
            (Self::Deflate, true) => (34892, 2),
            (Self::Deflate, false) => (2, spp),
            (Self::Float16 | Self::Float32, true) => (34894, 2),
            (Self::Float16 | Self::Float32, false) => (3, spp),
            _ => (1, 0),
        }
    }

    /// The image IFD's sample tags: bits, sample format, predictor, levels.
    pub(super) fn sample_tags(self, spp: usize, mosaic: bool) -> Vec<(u16, Value)> {
        use super::super::{
            BITS_PER_SAMPLE, BLACK_LEVEL, LINEARIZATION_TABLE, PREDICTOR, SAMPLE_FORMAT,
            WHITE_LEVEL,
        };
        let bits = match self {
            Self::LossyJpeg => 8,
            _ => self.float_bytes().map_or(16, |b| b as u16 * 8),
        };
        let mut tags = vec![
            (BITS_PER_SAMPLE, Value::Short(vec![bits; spp])),
            (BLACK_LEVEL, Value::Long(vec![0; spp])),
        ];
        let (predictor, _) = self.predictor(spp, mosaic);
        if predictor != 1 {
            tags.push((PREDICTOR, Value::Short(vec![predictor])));
        }
        if self.float_bytes().is_some() {
            tags.push((SAMPLE_FORMAT, Value::Short(vec![3; spp])));
            tags.push((WHITE_LEVEL, Value::Long(vec![1; spp])));
        } else {
            tags.push((WHITE_LEVEL, Value::Long(vec![65535; spp])));
        }
        if self == Self::LossyJpeg {
            let table = (0..256)
                .map(|i| (65535.0 * (i as f64 / 255.0).powf(LOSSY_GAMMA)).round() as u16)
                .collect();
            tags.push((LINEARIZATION_TABLE, Value::Short(table)));
        }
        tags
    }
}

fn zlib(bytes: &[u8]) -> Vec<u8> {
    let mut encoder = flate2::write::ZlibEncoder::new(Vec::new(), flate2::Compression::default());
    encoder.write_all(bytes).expect("writing to a Vec");
    encoder.finish().expect("writing to a Vec")
}

/// An IEEE half, rounded to nearest even.
pub(super) fn f32_to_half(f: f32) -> u16 {
    let x = f.to_bits();
    let sign = ((x >> 16) & 0x8000) as u16;
    let exp = ((x >> 23) & 0xff) as i32;
    let man = x & 0x7f_ffff;
    if exp == 0xff {
        return sign | 0x7c00 | if man != 0 { 0x200 } else { 0 };
    }
    let e = exp - 127 + 15;
    if e >= 0x1f {
        return sign | 0x7c00;
    }
    let round = |value: u32, rem: u32, mid: u32| {
        if rem > mid || (rem == mid && value & 1 == 1) {
            value + 1
        } else {
            value
        }
    };
    if e <= 0 {
        if e < -10 {
            return sign;
        }
        let m = man | 0x80_0000;
        let shift = (14 - e) as u32;
        return sign | round(m >> shift, m & ((1 << shift) - 1), 1 << (shift - 1)) as u16;
    }
    // A carry out of the mantissa rounds up into the exponent, or to infinity.
    sign | round(((e as u32) << 10) | (man >> 13), man & 0x1fff, 0x1000) as u16
}

/// One `TILE × TILE` tile of `spp` interleaved samples, encoded.
pub(super) fn encode_tile(
    encoding: DngEncoding,
    tile: &[u16],
    spp: usize,
    mosaic: bool,
) -> Result<Vec<u8>, PsdError> {
    let tw = TILE * spp;
    let (predictor, stride) = encoding.predictor(spp, mosaic);
    match encoding {
        DngEncoding::LosslessJpeg => {
            let (frame_width, components) = if mosaic { (TILE / 2, 2) } else { (TILE, 3) };
            Ok(ljpeg_encode::encode(tile, frame_width, TILE, components))
        }
        DngEncoding::Deflate | DngEncoding::PackBits => {
            let mut bytes = Vec::with_capacity(tile.len() * 2);
            for row in tile.chunks_exact(tw) {
                let row: Vec<u16> = if predictor == 1 {
                    row.to_vec()
                } else {
                    (0..tw)
                        .map(|i| match i.checked_sub(stride) {
                            Some(j) => row[i].wrapping_sub(row[j]),
                            None => row[i],
                        })
                        .collect()
                };
                let le: Vec<u8> = row.iter().flat_map(|v| v.to_le_bytes()).collect();
                match encoding {
                    DngEncoding::PackBits => crate::write::encode_packbits_row(&le, &mut bytes),
                    _ => bytes.extend(le),
                }
            }
            Ok(match encoding {
                DngEncoding::Deflate => zlib(&bytes),
                _ => bytes,
            })
        }
        DngEncoding::Float16 | DngEncoding::Float32 => {
            let wb = encoding.float_bytes().expect("a float encoding");
            let mut bytes = vec![0u8; tile.len() * wb];
            for (row, out) in tile.chunks_exact(tw).zip(bytes.chunks_exact_mut(tw * wb)) {
                for (i, &v) in row.iter().enumerate() {
                    let f = v as f32 / 65535.0;
                    let word = match wb {
                        2 => f32_to_half(f).to_be_bytes().to_vec(),
                        _ => f.to_be_bytes().to_vec(),
                    };
                    // Byte plane `k` (most significant first) holds byte `k`.
                    word.iter()
                        .enumerate()
                        .for_each(|(k, &b)| out[k * tw + i] = b);
                }
                for i in (stride..out.len()).rev() {
                    out[i] = out[i].wrapping_sub(out[i - stride]);
                }
            }
            Ok(zlib(&bytes))
        }
        DngEncoding::LossyJpeg => {
            let encoded: Vec<u8> = tile
                .iter()
                .map(|&v| (255.0 * (v as f64 / 65535.0).powf(1.0 / LOSSY_GAMMA)).round() as u8)
                .collect();
            let mut out = Vec::new();
            image::codecs::jpeg::JpegEncoder::new_with_quality(&mut out, LOSSY_QUALITY)
                .encode(
                    &encoded,
                    TILE as u32,
                    TILE as u32,
                    image::ExtendedColorType::Rgb8,
                )
                .map_err(|error| invalid(&format!("lossy JPEG tile: {error}")))?;
            Ok(out)
        }
    }
}
