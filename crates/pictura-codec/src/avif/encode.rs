//! AVIF export (#1834): the document's Gray or RGB samples are converted to
//! YCbCr (or kept as GBR for lossless), encoded as AV1 still frames through
//! rav1e (lossy) or gamut-av1 (lossless), and wrapped by [`super::writer`].

use gamut_av1::{encode_still_intra16_with, encode_still_intra_with, Av1Colour, Av1StillConfig};
use gamut_color::{
    BitDepth as GamutBitDepth, ChromaSubsampling, ColorRange, ColourPrimaries,
    MatrixCoefficients as GamutMatrixCoefficients, Planar16, Planar8,
    TransferCharacteristics as GamutTransferCharacteristics,
};
use pictura_core::{BitDepth, ColorMode, Document, Samples};
use rav1e::color::{ChromaSampling, ColorDescription, PixelRange};
use rav1e::config::{EncoderConfig, SpeedSettings};
use rav1e::prelude::{
    ColorPrimaries, Config, Context, EncoderStatus, MatrixCoefficients, Pixel,
    TransferCharacteristics,
};

use super::writer::{self, Image, Metadata};
use crate::save::Raster;

/// The AVIF Options dialog's settings.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct AvifOptions {
    /// 0 (smallest) to 100 (best); ignored when lossless.
    pub quality: u8,
    /// rav1e speed preset: 0 slowest to 10 fastest.
    pub speed: u8,
    /// Lossless: GBR 4:4:4 (or monochrome) AV1 at quantizer index 0 on the WHT
    /// path, exact at the written depth.
    pub lossless: bool,
    /// Full-resolution chroma; 4:2:0 otherwise. Ignored when lossless.
    pub chroma444: bool,
}

impl Default for AvifOptions {
    fn default() -> Self {
        Self {
            quality: 80,
            speed: 6,
            lossless: false,
            chroma444: true,
        }
    }
}

/// BT.601 luma weights: the matrix written for lossy colour.
const KR: f64 = pictura_color::rec601::LUMA[0];
const KB: f64 = pictura_color::rec601::LUMA[2];

/// One plane set ready for an AV1 encoder: Y and, unless monochrome, U and V
/// at the chroma size.
struct Planes {
    width: usize,
    height: usize,
    chroma: ChromaSampling,
    data: [Vec<u16>; 3],
}

fn ycbcr(colours: &[Vec<u16>], width: usize, height: usize, bits: u8, subsample: bool) -> Planes {
    let max = f64::from((1u32 << bits) - 1);
    let half = f64::from(1u32 << (bits - 1));
    let kg = 1.0 - KR - KB;
    let n = width * height;
    let mut y = Vec::with_capacity(n);
    let mut cb = Vec::with_capacity(n);
    let mut cr = Vec::with_capacity(n);
    for ((&r, &g), &b) in colours[0][..n]
        .iter()
        .zip(&colours[1][..n])
        .zip(&colours[2][..n])
    {
        let (r, g, b) = (f64::from(r), f64::from(g), f64::from(b));
        let l = KR * r + kg * g + KB * b;
        y.push(l.round().clamp(0.0, max) as u16);
        cb.push((b - l) / (2.0 * (1.0 - KB)) + half);
        cr.push((r - l) / (2.0 * (1.0 - KR)) + half);
    }
    let quantize = |v: f64| v.round().clamp(0.0, max) as u16;
    if !subsample {
        return Planes {
            width,
            height,
            chroma: ChromaSampling::Cs444,
            data: [
                y,
                cb.into_iter().map(quantize).collect(),
                cr.into_iter().map(quantize).collect(),
            ],
        };
    }
    let (cw, ch) = (width.div_ceil(2), height.div_ceil(2));
    let average = |plane: &[f64]| -> Vec<u16> {
        let mut out = Vec::with_capacity(cw * ch);
        for cy in 0..ch {
            for cx in 0..cw {
                let mut sum = 0.0;
                let mut count = 0.0;
                for y in 2 * cy..(2 * cy + 2).min(height) {
                    for x in 2 * cx..(2 * cx + 2).min(width) {
                        sum += plane[y * width + x];
                        count += 1.0;
                    }
                }
                out.push(quantize(sum / count));
            }
        }
        out
    };
    Planes {
        width,
        height,
        chroma: ChromaSampling::Cs420,
        data: [y, average(&cb), average(&cr)],
    }
}

/// rav1e tiles for an image, from its size alone, so output does not depend
/// on the machine's thread count.
fn tiles(width: usize, height: usize) -> usize {
    (width * height / (512 * 512)).clamp(1, 16)
}

fn encode_planes<P: Pixel>(
    planes: &Planes,
    bits: u8,
    quantizer: u8,
    speed: u8,
    colour: Option<ColorDescription>,
) -> Option<(Vec<u8>, Vec<u8>)> {
    let mut speed_settings = SpeedSettings::from_preset(speed.min(10));
    speed_settings.rdo_lookahead_frames = 1;
    let mut config = EncoderConfig::with_speed_preset(speed.min(10));
    config.width = planes.width;
    config.height = planes.height;
    config.bit_depth = usize::from(bits);
    config.chroma_sampling = planes.chroma;
    config.pixel_range = PixelRange::Full;
    config.color_description = colour;
    config.still_picture = true;
    config.quantizer = usize::from(quantizer);
    config.min_quantizer = quantizer;
    config.tiles = tiles(planes.width, planes.height);
    config.speed_settings = speed_settings;
    let mut context: Context<P> = Config::new()
        .with_encoder_config(config)
        .new_context()
        .ok()?;
    let mut frame = context.new_frame();
    let count = if planes.chroma == ChromaSampling::Cs400 {
        1
    } else {
        3
    };
    for (index, source) in planes.data.iter().enumerate().take(count) {
        let width = if index == 0 || planes.chroma != ChromaSampling::Cs420 {
            planes.width
        } else {
            planes.width.div_ceil(2)
        };
        let plane = &mut frame.planes[index];
        let mut slice = plane.mut_slice(Default::default());
        for (row, src) in slice.rows_iter_mut().zip(source.chunks_exact(width)) {
            for (dst, &v) in row[..width].iter_mut().zip(src) {
                *dst = P::cast_from(v);
            }
        }
    }
    context.send_frame(frame).ok()?;
    context.flush();
    let mut data = Vec::new();
    loop {
        match context.receive_packet() {
            Ok(packet) => data.extend_from_slice(&packet.data),
            Err(EncoderStatus::Encoded) => continue,
            Err(EncoderStatus::LimitReached) => break,
            Err(_) => return None,
        }
    }
    (!data.is_empty()).then(|| (data, context.container_sequence_header()))
}

fn encode_image(
    planes: &Planes,
    bits: u8,
    quantizer: u8,
    speed: u8,
    colour: Option<ColorDescription>,
) -> Option<Image> {
    let (data, config) = if bits > 8 {
        encode_planes::<u16>(planes, bits, quantizer, speed, colour)?
    } else {
        encode_planes::<u8>(planes, bits, quantizer, speed, colour)?
    };
    Some(Image { data, config })
}

/// gamut's sampling for the lossless layouts: 4:4:4 or monochrome.
fn gamut_chroma(chroma: ChromaSampling) -> ChromaSubsampling {
    match chroma {
        ChromaSampling::Cs400 => ChromaSubsampling::Cs400,
        _ => ChromaSubsampling::Cs444,
    }
}

fn planar8(planes: &Planes) -> Option<Planar8> {
    let data = [
        planes.data[0].iter().map(|&v| v as u8).collect(),
        planes.data[1].iter().map(|&v| v as u8).collect(),
        planes.data[2].iter().map(|&v| v as u8).collect(),
    ];
    Planar8::from_planes_subsampled(
        planes.width as u32,
        planes.height as u32,
        gamut_chroma(planes.chroma),
        data,
    )
    .ok()
}

fn planar16(planes: &Planes) -> Option<Planar16> {
    Planar16::from_planes_subsampled(
        planes.width as u32,
        planes.height as u32,
        gamut_chroma(planes.chroma),
        GamutBitDepth::Ten,
        planes.data.clone(),
    )
    .ok()
}

/// The four-byte AV1CodecConfigurationRecord gamut's config describes.
fn av1c(config: &Av1StillConfig) -> [u8; 4] {
    [
        0x81,
        (config.seq_profile << 5) | (config.seq_level_idx_0 & 0x1f),
        (config.seq_tier_0 << 7)
            | (u8::from(config.high_bitdepth) << 6)
            | (u8::from(config.twelve_bit) << 5)
            | (u8::from(config.monochrome) << 4)
            | (config.chroma_subsampling_x << 3)
            | (config.chroma_subsampling_y << 2)
            | (config.chroma_sample_position & 0x3),
        0,
    ]
}

fn lossless_colour(srgb: bool, gray: bool) -> Av1Colour {
    let (primaries, transfer) = if srgb {
        (ColourPrimaries::Bt709, GamutTransferCharacteristics::Srgb)
    } else {
        (
            ColourPrimaries::Unspecified,
            GamutTransferCharacteristics::Unspecified,
        )
    };
    Av1Colour {
        primaries,
        transfer,
        matrix: if gray {
            GamutMatrixCoefficients::Unspecified
        } else {
            GamutMatrixCoefficients::Identity
        },
        range: ColorRange::Full,
    }
}

/// Encode `planes` as a true lossless AV1 still through gamut-av1.
fn encode_lossless(planes: &Planes, bits: u8, colour: Av1Colour) -> Option<Image> {
    let still = if bits > 8 {
        encode_still_intra16_with(&planar16(planes)?, 0, colour)
            .ok()?
            .0
    } else {
        encode_still_intra_with(&planar8(planes)?, 0, colour)
            .ok()?
            .0
    };
    Some(Image {
        data: still.obus,
        config: av1c(&still.config).to_vec(),
    })
}

/// Colour planes, the optional alpha plane, and their bit depth.
type SourcePlanes = (Vec<Vec<u16>>, Option<Vec<u16>>, u8);

/// The document's Gray or RGB planes and alpha at the depth AVIF stores: 10
/// bits from 16-bit native planes, 8 bits from the composite otherwise.
fn document_planes(doc: &Document, raster: &Raster) -> Option<SourcePlanes> {
    let n = (doc.width as usize).checked_mul(doc.height as usize)?;
    if n == 0 || raster.rgba.len() < n * 4 {
        return None;
    }
    let gray = doc.document_color_mode() == ColorMode::Grayscale;
    let colours = if gray { 1 } else { 3 };
    let native = doc
        .source
        .planes()
        .as_ref()
        .and_then(|store| match &store.samples {
            Samples::U16(v)
                if store.depth == BitDepth::Sixteen
                    && v.len() >= colours * n
                    && doc.source.mode().is_none() =>
            {
                Some(v.as_slice())
            }
            _ => None,
        });
    if let Some(v) = native {
        let ten = |s: &[u16]| -> Vec<u16> {
            s.iter()
                .map(|&v| ((u32::from(v) * 1023 + 32767) / 65535) as u16)
                .collect()
        };
        let planes = (0..colours).map(|c| ten(&v[c * n..(c + 1) * n])).collect();
        let alpha = (v.len() >= (colours + 1) * n)
            .then(|| ten(&v[colours * n..(colours + 1) * n]))
            .filter(|a| a.iter().any(|&a| a != 1023));
        return Some((planes, alpha, 10));
    }
    let pixels = raster.rgba.as_chunks::<4>().0;
    let planes = (0..colours)
        .map(|c| pixels.iter().take(n).map(|p| u16::from(p[c])).collect())
        .collect();
    let alpha = pixels
        .iter()
        .take(n)
        .any(|p| p[3] != 255)
        .then(|| pixels.iter().take(n).map(|p| u16::from(p[3])).collect());
    Some((planes, alpha, 8))
}

/// Encode `doc` as AVIF with `options`, embedding `icc` when given and the
/// document's EXIF and XMP. `None` when the encoder refuses.
pub(crate) fn encode_document(
    doc: &Document,
    raster: &Raster,
    icc: Option<&[u8]>,
    options: &AvifOptions,
) -> Option<Vec<u8>> {
    let (colours, alpha, bits) = document_planes(doc, raster)?;
    let (width, height) = (doc.width as usize, doc.height as usize);
    let gray = colours.len() == 1;
    let quantizer = ((255 * (100 - u32::from(options.quality.min(100)))) / 100) as u8;
    let speed = options.speed.min(10);
    let (planes, matrix) = if gray {
        let [y] = <[Vec<u16>; 1]>::try_from(colours).ok()?;
        (
            Planes {
                width,
                height,
                chroma: ChromaSampling::Cs400,
                data: [y, Vec::new(), Vec::new()],
            },
            MatrixCoefficients::Unspecified,
        )
    } else if options.lossless {
        // GBR coding: Y carries green, U blue and V red, so no colour
        // conversion rounds the samples.
        let [r, g, b] = <[Vec<u16>; 3]>::try_from(colours).ok()?;
        (
            Planes {
                width,
                height,
                chroma: ChromaSampling::Cs444,
                data: [g, b, r],
            },
            MatrixCoefficients::Identity,
        )
    } else {
        (
            ycbcr(&colours, width, height, bits, !options.chroma444),
            MatrixCoefficients::BT601,
        )
    };
    // CICP names sRGB only when the pixels are sRGB: the embedded profile,
    // or with none embedded the working profile, decides.
    let working = doc.source.working_profile().as_deref().map(<[u8]>::to_vec);
    let srgb = icc.or(working.as_deref()).is_none_or(is_srgb);
    let (primaries, transfer) = if srgb {
        (ColorPrimaries::BT709, TransferCharacteristics::SRGB)
    } else {
        (
            ColorPrimaries::Unspecified,
            TransferCharacteristics::Unspecified,
        )
    };
    let color = if options.lossless {
        encode_lossless(&planes, bits, lossless_colour(srgb, gray))?
    } else {
        let colour = ColorDescription {
            color_primaries: primaries,
            transfer_characteristics: transfer,
            matrix_coefficients: matrix,
        };
        encode_image(&planes, bits, quantizer, speed, Some(colour))?
    };
    let alpha = match alpha {
        Some(alpha) => {
            let alpha = Planes {
                width,
                height,
                chroma: ChromaSampling::Cs400,
                data: [alpha, Vec::new(), Vec::new()],
            };
            Some(if options.lossless {
                encode_lossless(&alpha, bits, lossless_colour(false, true))?
            } else {
                encode_image(&alpha, bits, quantizer, speed, None)?
            })
        }
        None => None,
    };
    let resources = crate::decode_image_resources(doc);
    let find = |ids: &[u16]| {
        resources
            .iter()
            .find(|r| ids.contains(&r.id) && !r.data.is_empty())
            .map(|r| r.data.clone())
    };
    let exif = find(&[crate::EXIF_DATA_1, crate::EXIF_DATA_3]).and_then(|data| {
        let tiff = data.strip_prefix(b"Exif\0\0").unwrap_or(&data);
        (tiff.starts_with(b"II*\0") || tiff.starts_with(b"MM\0*")).then(|| tiff.to_vec())
    });
    Some(writer::write(
        width as u32,
        height as u32,
        bits,
        planes.chroma,
        &color,
        alpha.as_ref(),
        writer::Colour {
            primaries: primaries as u16,
            transfer: transfer as u16,
            matrix: matrix as u16,
            icc,
        },
        Metadata {
            exif: exif.as_deref(),
            xmp: find(&[crate::XMP_METADATA]).as_deref(),
        },
    ))
}

fn is_srgb(icc: &[u8]) -> bool {
    pictura_color::Profile::from_icc(icc).is_ok_and(|p| p.is_srgb())
}
