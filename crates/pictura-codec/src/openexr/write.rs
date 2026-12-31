//! A flattened 32-bit document to a single-part scanline OpenEXR file.

use std::path::Path;

use exr::block::writer::ChunksWriter;
use exr::block::{BlockIndex, UncompressedBlock};
use exr::meta::attribute::{ChannelDescription, LineOrder, SampleType, Text};
use exr::meta::header::Header;
use exr::meta::BlockDescription;
use exr::prelude::{f16, Compression, Vec2};
use pictura_color::{Chromaticities, Linearizer, Profile};
use pictura_core::{BitDepth, ColorMode, Document, Samples};
use rayon::prelude::*;

use super::HALF_MAX;
use crate::error::PsdError;
use crate::save::{write_atomic_with, BeforeWrite};
use crate::write_stream::Sink;

/// OpenEXR Options.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct ExrOptions {
    /// Write 16-bit half floats instead of 32-bit floats.
    pub half: bool,
    /// The OpenEXR compression code: 0 None, 1 RLE, 2 ZIPS, 3 ZIP, 4 PIZ,
    /// 5 PXR24, 6 B44, 7 B44A, 8 DWAA, 9 DWAB.
    pub compression: u8,
}

impl Default for ExrOptions {
    fn default() -> Self {
        Self {
            half: false,
            compression: 3,
        }
    }
}

impl ExrOptions {
    pub const MAX_COMPRESSION: u8 = 9;

    fn compression(self) -> Compression {
        match self.compression {
            0 => Compression::Uncompressed,
            1 => Compression::RLE,
            2 => Compression::ZIP1,
            4 => Compression::PIZ,
            5 => Compression::PXR24,
            6 => Compression::B44,
            7 => Compression::B44A,
            8 => Compression::DWAA(None),
            9 => Compression::DWAB(None),
            _ => Compression::ZIP16,
        }
    }

    /// The code of `compression`; ZIP for one the writer does not offer.
    pub(super) fn code(compression: Compression) -> u8 {
        match compression {
            Compression::Uncompressed => 0,
            Compression::RLE => 1,
            Compression::ZIP1 => 2,
            Compression::PIZ => 4,
            Compression::PXR24 => 5,
            Compression::B44 => 6,
            Compression::B44A => 7,
            Compression::DWAA(_) => 8,
            Compression::DWAB(_) => 9,
            _ => 3,
        }
    }
}

/// Whether `doc` can be written as OpenEXR: 32-bit RGB or Grayscale.
pub fn supports_document(doc: &Document) -> bool {
    doc.source.depth() == Some(BitDepth::ThirtyTwo)
        && doc.source.mode().is_none()
        && matches!(doc.mode, ColorMode::Rgb | ColorMode::Grayscale)
}

/// Write `pixels`, the document's flattened straight-alpha RGBA samples in its
/// own colour space (a Grayscale document repeats its gray), to `path`.
/// `before_write` runs before the destination is replaced; false aborts the
/// save and leaves it untouched.
pub fn save(
    doc: &Document,
    pixels: &[[f32; 4]],
    options: ExrOptions,
    path: &Path,
    before_write: Option<&BeforeWrite<'_>>,
) -> Result<(), PsdError> {
    let check = || before_write.is_none_or(|guard| guard());
    write_atomic_with(path, &check, |sink| encode(sink, doc, pixels, options))
}

/// [`save`] from the document's stored merged planes, for a caller without a
/// renderer.
pub(crate) fn encode_stored(
    sink: &mut Sink<'_>,
    doc: &Document,
    options: ExrOptions,
) -> Result<(), PsdError> {
    let missing = || PsdError::Unsupported("OpenEXR needs a 32-bit RGB or Grayscale image".into());
    let planes = doc.source.planes().as_ref().ok_or_else(missing)?;
    let Samples::F32(samples) = &planes.samples else {
        return Err(missing());
    };
    let n = doc.width as usize * doc.height as usize;
    let colours = doc.mode.color_channels() as usize;
    let samples = samples.to_vec();
    if !supports_document(doc) || samples.len() < colours * n {
        return Err(missing());
    }
    let alpha = doc
        .composite
        .signed_merged_alpha()
        .then(|| samples.get(colours * n..(colours + 1) * n))
        .flatten();
    let pixels: Vec<[f32; 4]> = (0..n)
        .map(|i| {
            let c = |c: usize| samples[c.min(colours - 1) * n + i];
            [c(0), c(1), c(2), alpha.map_or(1.0, |a| a[i])]
        })
        .collect();
    encode(sink, doc, &pixels, options)
}

/// The profile the document's samples are encoded in.
fn document_profile(doc: &Document) -> Profile {
    let gray = doc.mode == ColorMode::Grayscale;
    let own = doc.source.working_profile().as_deref().map(<[u8]>::to_vec);
    let icc = if gray {
        own.or_else(crate::gray_profile::registered_working_gray)
    } else {
        own
    };
    icc.and_then(|icc| Profile::from_icc(&icc).ok())
        .filter(|p| p.is_gray_space() == gray)
        .unwrap_or_else(|| {
            if gray {
                Profile::gray_gamma22()
            } else {
                Profile::srgb()
            }
        })
}

fn error(e: exr::error::Error) -> PsdError {
    PsdError::Invalid(format!("write failed: {e}"))
}

fn encode(
    sink: &mut Sink<'_>,
    doc: &Document,
    pixels: &[[f32; 4]],
    options: ExrOptions,
) -> Result<(), PsdError> {
    let (width, height) = (doc.width as usize, doc.height as usize);
    if !supports_document(doc) {
        return Err(PsdError::Unsupported(
            "OpenEXR needs a 32-bit RGB or Grayscale document".into(),
        ));
    }
    if width == 0 || height == 0 || pixels.len() != width * height {
        return Err(PsdError::Invalid("OpenEXR image size".into()));
    }
    let gray = doc.mode == ColorMode::Grayscale;
    let has_alpha = pixels.par_iter().any(|p| p[3] < 1.0);
    let profile = document_profile(doc).to_icc();
    let linearizer = || {
        Profile::from_icc(&profile)
            .and_then(|p| Linearizer::new(&p))
            .map_err(|e| PsdError::Unsupported(format!("OpenEXR colour: {e}")))
    };
    let primaries = linearizer()?.chromaticities();

    // Channels in name order, as the format requires, with their pixel slot.
    let names: &[(&str, usize)] = match (gray, has_alpha) {
        (true, true) => &[("A", 3), ("Y", 0)],
        (true, false) => &[("Y", 0)],
        (false, true) => &[("A", 3), ("B", 2), ("G", 1), ("R", 0)],
        (false, false) => &[("B", 2), ("G", 1), ("R", 0)],
    };
    let kind = if options.half {
        SampleType::F16
    } else {
        SampleType::F32
    };
    let channels = names
        .iter()
        .map(|(name, _)| ChannelDescription::named(*name, kind))
        .collect();
    let mut header = Header::new(Text::from(""), (width, height), channels).with_encoding(
        options.compression(),
        BlockDescription::ScanLines,
        LineOrder::Increasing,
    );
    header.own_attributes.layer_name = None;
    header.shared_attributes.pixel_aspect = crate::document_pixel_aspect_ratio(doc) as f32;
    header.shared_attributes.chromaticities = (!gray).then(|| chromaticities(&primaries));

    let lines = header.compression.scan_lines_per_block();
    let batch = rayon::current_num_threads().max(1) * 2;
    let headers: exr::meta::Headers = std::iter::once(header).collect();
    exr::block::write(sink.seekable(), headers, true, |meta, writer| {
        let blocks: Vec<_> = pixels.chunks(width * lines).enumerate().collect();
        for group in blocks.chunks(batch) {
            let chunks = group
                .par_iter()
                .map(|(index, rows)| {
                    let linearizer = linearizer()
                        .map_err(|e| exr::error::Error::Invalid(e.to_string().into()))?;
                    let block = UncompressedBlock {
                        index: BlockIndex {
                            layer: 0,
                            pixel_position: Vec2(0, index * lines),
                            pixel_size: Vec2(width, rows.len() / width),
                            level: Vec2(0, 0),
                        },
                        data: block_bytes(rows, width, names, &linearizer, options.half),
                    };
                    Ok((*index, block.compress_to_chunk(&meta.headers)?))
                })
                .collect::<Result<Vec<_>, exr::error::Error>>()?;
            for (index, chunk) in chunks {
                writer.write_chunk(index, chunk)?;
            }
        }
        Ok(())
    })
    .map_err(error)
}

fn chromaticities(c: &Chromaticities) -> exr::meta::attribute::Chromaticities {
    let xy = |[x, y]: [f64; 2]| Vec2(x as f32, y as f32);
    exr::meta::attribute::Chromaticities {
        red: xy(c.red),
        green: xy(c.green),
        blue: xy(c.blue),
        white: xy(c.white),
    }
}

/// One block's samples in native byte order: for each row, each channel's run.
fn block_bytes(
    rows: &[[f32; 4]],
    width: usize,
    names: &[(&str, usize)],
    linearizer: &Linearizer,
    half: bool,
) -> Vec<u8> {
    let mut linear: Vec<[f32; 3]> = rows.iter().map(|p| [p[0], p[1], p[2]]).collect();
    linearizer.apply(&mut linear);
    let mut out = Vec::with_capacity(rows.len() * names.len() * if half { 2 } else { 4 });
    for (linear, rows) in linear.chunks_exact(width).zip(rows.chunks_exact(width)) {
        for (_, slot) in names {
            for (colour, pixel) in linear.iter().zip(rows) {
                let alpha = pixel[3].clamp(0.0, 1.0);
                // A transparent pixel's colour is light it adds, stored as it
                // is; the reader leaves it undivided too.
                let value = if *slot == 3 {
                    alpha
                } else if alpha > 0.0 {
                    colour[*slot] * alpha
                } else {
                    colour[*slot]
                };
                if half {
                    let value = f16::from_f32(value.clamp(-HALF_MAX, HALF_MAX));
                    out.extend_from_slice(&value.to_ne_bytes());
                } else {
                    out.extend_from_slice(&value.to_ne_bytes());
                }
            }
        }
    }
    out
}
