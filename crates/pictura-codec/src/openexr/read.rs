//! OpenEXR to a 32-bit document.

use std::borrow::Cow;
use std::collections::HashSet;
use std::io::Cursor;
use std::panic::{catch_unwind, AssertUnwindSafe};

use exr::block::chunk::{Chunk, CompressedBlock};
use exr::block::UncompressedBlock;
use exr::compression::Compression;
use exr::math::Vec2;
use exr::meta::attribute::SampleType;
use exr::meta::header::Header;
use exr::meta::{BlockDescription, MetaData};
use pictura_color::{Chromaticities, Profile};
use pictura_core::{
    BitDepth, Channel, ColorMode, Document, Layer, LayerContent, LayerParts, LayerStack, LockFlags,
    PixelBuffer, PsdRect, Samples, SourceChannels, SourcePlanes,
};
use rayon::prelude::*;

use super::{luma_chroma, subsampled, ExrOptions, HALF_MAX};
use crate::budget::DecodeBudget;
use crate::error::PsdError;
use crate::probe::ImageBudget;

/// An opened OpenEXR image.
pub struct ExrDocument {
    pub doc: Document,
    /// What the file held besides the opened image, for the user; `None` when
    /// nothing was left out.
    pub omitted: Option<String>,
    /// What writing the document over the file would lose: the omitted content
    /// and the pixels outside the display window. `None` when nothing is.
    pub overwrite_loses: Option<String>,
    /// The file's own pixel type and compression.
    pub options: ExrOptions,
}

/// The channels of one part that make up an image, as indices into its
/// channel list.
struct Selection {
    part: usize,
    /// Three entries for RGB, one for luminance; `None` reads as 0.
    colours: Vec<Option<usize>>,
    /// Whether the three colours are `Y`, `RY` and `BY`.
    luma_chroma: bool,
    alpha: Option<usize>,
}

impl Selection {
    fn rgb(part: usize, colours: Vec<Option<usize>>, alpha: Option<usize>) -> Self {
        Self {
            part,
            colours,
            luma_chroma: false,
            alpha,
        }
    }

    /// A luminance image, in colour when either chroma channel is there.
    fn luminance(part: usize, y: usize, chroma: [Option<usize>; 2], alpha: Option<usize>) -> Self {
        let luma_chroma = chroma.iter().any(Option::is_some);
        let mut colours = vec![Some(y)];
        if luma_chroma {
            colours.extend(chroma);
        }
        Self {
            part,
            colours,
            luma_chroma,
            alpha,
        }
    }

    /// The channels to decode, colours first.
    fn stored(&self) -> Vec<usize> {
        self.colours
            .iter()
            .flatten()
            .chain(&self.alpha)
            .copied()
            .collect()
    }

    /// The factor the chroma is subsampled by, 1 or 2. Every other channel of
    /// the image has to be at full resolution.
    fn chroma_step(&self, header: &Header) -> Result<usize, PsdError> {
        let sampling = |i: usize| header.channels.list[i].sampling;
        let chroma: Vec<usize> = match self.luma_chroma {
            true => self.colours[1..].iter().flatten().copied().collect(),
            false => Vec::new(),
        };
        let step = chroma.first().map_or(Vec2(1, 1), |&i| sampling(i));
        let supported = matches!(step, Vec2(1, 1) | Vec2(2, 2))
            && self.stored().into_iter().all(|i| {
                sampling(i)
                    == if chroma.contains(&i) {
                        step
                    } else {
                        Vec2(1, 1)
                    }
            });
        if supported {
            Ok(step.0)
        } else {
            Err(unsupported("OpenEXR images with this channel subsampling"))
        }
    }

    fn uses(&self, channel: usize) -> bool {
        self.alpha == Some(channel) || self.colours.contains(&Some(channel))
    }
}

/// The decoded image: planar straight-alpha samples over the data window.
struct Decoded {
    canvas: (u32, u32),
    rect: PsdRect,
    colours: Vec<Vec<f32>>,
    alpha: Option<Vec<f32>>,
    chromaticities: Option<Chromaticities>,
    pixel_aspect: f64,
    /// Parts and channels that were not opened.
    left_out: Vec<String>,
    options: ExrOptions,
}

pub(super) fn invalid(what: &str) -> PsdError {
    PsdError::Invalid(what.into())
}

pub(super) fn unsupported(what: &str) -> PsdError {
    PsdError::Unsupported(what.into())
}

pub(super) fn exr_error(error: exr::error::Error) -> PsdError {
    use exr::error::Error;
    match error {
        Error::NotSupported(what) if what.contains("deep") => unsupported("deep OpenEXR images"),
        Error::NotSupported(what) => PsdError::Unsupported(format!("OpenEXR: {what}")),
        Error::Invalid(what) => PsdError::Invalid(format!("damaged OpenEXR file: {what}")),
        Error::Io(_) | Error::Aborted => invalid("damaged OpenEXR file"),
    }
}

/// Decode `bytes` to a 32-bit document. A panic in the decoder is reported as
/// a damaged file.
pub fn decode_document(
    bytes: &[u8],
    name: &str,
    budget: ImageBudget,
) -> Result<ExrDocument, PsdError> {
    let mut image = decode_guarded(bytes, budget)?;
    let mut lost = std::mem::take(&mut image.left_out);
    let omitted = (!lost.is_empty()).then(|| {
        format!(
            "Only the main OpenEXR image was opened; left out: {}.",
            lost.join("; ")
        )
    });
    let (rect, canvas) = (image.rect, image.canvas);
    if rect.left < 0
        || rect.top < 0
        || i64::from(rect.right) > i64::from(canvas.0)
        || i64::from(rect.bottom) > i64::from(canvas.1)
    {
        lost.push("pixels outside the display window".to_string());
    }
    Ok(ExrDocument {
        options: image.options,
        doc: build(image, name)?,
        omitted,
        overwrite_loses: (!lost.is_empty()).then(|| lost.join("; ")),
    })
}

/// Decode `bytes` to sRGB RGBA8, clipped at white, for the 8-bit import edges
/// (Place, thumbnails, stacks).
pub fn decode(bytes: &[u8], budget: ImageBudget) -> Option<(Vec<u8>, u32, u32)> {
    let doc = decode_document(bytes, "", budget).ok()?.doc;
    let planes = doc.source.planes().as_ref()?;
    let Samples::F32(samples) = &planes.samples else {
        return None;
    };
    let n = doc.width as usize * doc.height as usize;
    let colours = doc.mode.color_channels() as usize;
    let samples = samples.to_vec();
    let mut pixels: Vec<[f32; 3]> = (0..n)
        .map(|i| std::array::from_fn(|c| samples[c.min(colours - 1) * n + i].clamp(0.0, 1.0)))
        .collect();
    let icc = doc.source.working_profile().as_deref()?.to_vec();
    pixels.par_chunks_mut(1 << 14).for_each(|chunk| {
        crate::float_display::profile_to_srgb(&icc, chunk);
    });
    let byte = |v: f32| (v.clamp(0.0, 1.0) * 255.0).round() as u8;
    let alpha = samples.get(colours * n..(colours + 1) * n);
    let mut out = Vec::with_capacity(n * 4);
    for (i, pixel) in pixels.iter().enumerate() {
        out.extend(pixel.map(byte));
        out.push(alpha.map_or(255, |a| byte(a[i])));
    }
    Some((out, doc.width, doc.height))
}

fn decode_guarded(bytes: &[u8], budget: ImageBudget) -> Result<Decoded, PsdError> {
    catch_unwind(AssertUnwindSafe(|| decode_image(bytes, budget)))
        .unwrap_or_else(|_| Err(invalid("damaged OpenEXR file")))
}

fn decode_image(bytes: &[u8], budget: ImageBudget) -> Result<Decoded, PsdError> {
    if !super::is_exr(bytes) {
        return Err(invalid("not an OpenEXR file"));
    }
    let (bytes, factors) = match subsampled::strip(bytes) {
        Some((stripped, factors)) => (Cow::Owned(stripped), factors),
        None => (Cow::Borrowed(bytes), Vec::new()),
    };
    let reader = exr::block::read(Cursor::new(&bytes[..]), false).map_err(exr_error)?;
    let mut meta = reader.meta_data().clone();
    let selection = select(&meta.headers)?;
    if !factors.is_empty() {
        subsampled::restore(&mut meta.headers, &factors, selection.part)?;
    }
    let header = &meta.headers[selection.part];
    let chroma_step = selection.chroma_step(header)?;
    let (canvas, rect) = windows(header, budget)?;
    check_budget(&meta.headers, &selection, canvas, rect, budget)?;

    let (width, height) = (rect.width() as usize, rect.height() as usize);
    let wanted = selection.stored();
    let sampling: Vec<Vec2<usize>> = wanted
        .iter()
        .map(|&i| header.channels.list[i].sampling)
        .collect();
    let mut planes: Vec<Vec<f32>> = sampling
        .iter()
        .map(|step| vec![0f32; (width / step.0) * (height / step.1)])
        .collect();
    let mut seen = HashSet::new();
    let mut covered = 0usize;
    let batch = rayon::current_num_threads().max(1) * 2;
    let mut chunks = reader
        .all_chunks(false)
        .map_err(exr_error)?
        .filter(|chunk| {
            chunk
                .as_ref()
                .map_or(true, |chunk| chunk.layer_index == selection.part)
        });
    loop {
        let pending = chunks
            .by_ref()
            .take(batch)
            .collect::<Result<Vec<Chunk>, _>>()
            .map_err(exr_error)?;
        if pending.is_empty() {
            break;
        }
        let blocks = pending
            .into_par_iter()
            .map(|chunk| extract(chunk, &meta, header, &wanted))
            .collect::<Result<Vec<_>, _>>()?;
        for block in blocks.into_iter().flatten() {
            if !seen.insert((block.x, block.y)) {
                return Err(invalid("damaged OpenEXR file: repeated block"));
            }
            covered += block.width * block.height;
            for ((plane, samples), step) in planes.iter_mut().zip(&block.planes).zip(&sampling) {
                let (first, run) = (block.y.div_ceil(step.1), block.width / step.0);
                for (row, line) in samples.chunks_exact(run).enumerate() {
                    let at = (first + row) * (width / step.0) + block.x / step.0;
                    plane[at..at + run].copy_from_slice(line);
                }
            }
        }
    }
    if covered != width * height {
        return Err(invalid("damaged OpenEXR file: missing blocks"));
    }

    let mut alpha = selection.alpha.and_then(|_| planes.pop());
    let absent = (width / chroma_step) * (height / chroma_step);
    let mut planes = planes.into_iter();
    let mut colours: Vec<Vec<f32>> = selection
        .colours
        .iter()
        .map(|c| match c {
            Some(_) => planes.next().expect("one plane per stored channel"),
            None => vec![0.0; absent],
        })
        .collect();
    let shared = &header.shared_attributes;
    let xy = |v: Vec2<f32>| [f64::from(v.0), f64::from(v.1)];
    let chromaticities = shared.chromaticities.map(|c| Chromaticities {
        red: xy(c.red),
        green: xy(c.green),
        blue: xy(c.blue),
        white: xy(c.white),
    });
    if selection.luma_chroma {
        for plane in &mut colours {
            plane.par_iter_mut().for_each(|v| *v = finite(*v));
        }
        let weights = chromaticities
            .and_then(|c| c.luminance_weights())
            .or_else(|| Chromaticities::REC709.luminance_weights())
            .expect("Rec. 709 is an RGB space")
            .map(|w| w as f32);
        luma_chroma::to_rgb(&mut colours, (width, height), chroma_step == 2, weights);
    }
    if let Some(alpha) = &mut alpha {
        alpha
            .par_iter_mut()
            .for_each(|a| *a = finite(*a).clamp(0.0, 1.0));
    }
    for plane in &mut colours {
        let alpha = alpha.as_deref();
        plane
            .par_iter_mut()
            .enumerate()
            .for_each(|(i, v)| match alpha {
                Some(alpha) if alpha[i] > 0.0 && alpha[i] < 1.0 => {
                    *v = (finite(*v) / alpha[i]).clamp(f32::MIN, f32::MAX);
                }
                _ => *v = finite(*v),
            });
    }
    if alpha.as_ref().is_some_and(|a| a.iter().all(|a| *a == 1.0)) {
        alpha = None;
    }
    Ok(Decoded {
        canvas,
        rect,
        colours,
        alpha,
        chromaticities,
        pixel_aspect: f64::from(shared.pixel_aspect),
        left_out: left_out(&meta.headers, &selection),
        options: ExrOptions {
            half: wanted
                .iter()
                .all(|&i| header.channels.list[i].sample_type == SampleType::F16),
            compression: ExrOptions::code(header.compression),
        },
    })
}

fn finite(value: f32) -> f32 {
    if value.is_nan() {
        0.0
    } else if value.is_infinite() {
        HALF_MAX.copysign(value)
    } else {
        value
    }
}

/// Pick the image to open: the first part with unprefixed colour channels,
/// else the first with a complete prefixed layer.
fn select(headers: &[Header]) -> Result<Selection, PsdError> {
    let find = |header: &Header, name: &str| {
        header
            .channels
            .list
            .iter()
            .position(|c| c.name.as_slice() == name.as_bytes())
    };
    for (part, header) in headers.iter().enumerate() {
        let colours: Vec<_> = ["R", "G", "B"].iter().map(|c| find(header, c)).collect();
        let alpha = find(header, "A");
        if colours.iter().any(Option::is_some) {
            return Ok(Selection::rgb(part, colours, alpha));
        }
        if let Some(y) = find(header, "Y") {
            let chroma = ["RY", "BY"].map(|c| find(header, c));
            return Ok(Selection::luminance(part, y, chroma, alpha));
        }
    }
    for (part, header) in headers.iter().enumerate() {
        for channel in &header.channels.list {
            let name = channel.name.to_string();
            let Some((prefix, _)) = name.rsplit_once('.') else {
                continue;
            };
            let layer = |c: &str| find(header, &format!("{prefix}.{c}"));
            let rgb: Vec<_> = ["R", "G", "B"].iter().map(|c| layer(c)).collect();
            if rgb.iter().all(Option::is_some) {
                return Ok(Selection::rgb(part, rgb, layer("A")));
            }
            if let Some(y) = layer("Y") {
                let chroma = ["RY", "BY"].map(&layer);
                return Ok(Selection::luminance(part, y, chroma, layer("A")));
            }
        }
    }
    Err(unsupported(
        "OpenEXR files without an RGB or luminance image",
    ))
}

/// Name the parts and channels the selection leaves behind.
fn left_out(headers: &[Header], selection: &Selection) -> Vec<String> {
    const SHOWN: usize = 6;
    let mut left = Vec::new();
    match headers.len() - 1 {
        0 => {}
        1 => left.push("1 other part".to_string()),
        n => left.push(format!("{n} other parts")),
    }
    let channels: Vec<String> = headers[selection.part]
        .channels
        .list
        .iter()
        .enumerate()
        .filter(|(i, _)| !selection.uses(*i))
        .map(|(_, c)| c.name.to_string())
        .collect();
    if !channels.is_empty() {
        let more = channels.len().saturating_sub(SHOWN);
        let mut text = format!(
            "channel{} {}",
            if channels.len() == 1 { "" } else { "s" },
            channels[..channels.len().min(SHOWN)].join(", ")
        );
        if more > 0 {
            text.push_str(&format!(" and {more} more"));
        }
        left.push(text);
    }
    left
}

/// The canvas size and the layer rectangle on it: the display window and the
/// data window relative to it.
fn windows(header: &Header, budget: ImageBudget) -> Result<((u32, u32), PsdRect), PsdError> {
    let display = header.shared_attributes.display_window;
    let side = |v: usize| {
        u32::try_from(v)
            .ok()
            .filter(|v| *v > 0 && *v <= budget.max_dimension)
            .ok_or_else(|| unsupported("OpenEXR image dimensions"))
    };
    let canvas = (side(display.size.0)?, side(display.size.1)?);
    let (width, height) = (side(header.layer_size.0)?, side(header.layer_size.1)?);
    let origin = header.own_attributes.layer_position;
    let edge = |data: i32, display: i32, size: u32| {
        let start = i64::from(data) - i64::from(display);
        let end = start + i64::from(size);
        Some((i32::try_from(start).ok()?, i32::try_from(end).ok()?))
    };
    let position = display.position;
    let horizontal = edge(origin.0, position.0, width);
    let vertical = edge(origin.1, position.1, height);
    let (Some((left, right)), Some((top, bottom))) = (horizontal, vertical) else {
        return Err(invalid("damaged OpenEXR file: data window"));
    };
    Ok((
        canvas,
        PsdRect {
            top,
            left,
            bottom,
            right,
        },
    ))
}

/// Refuse an image or a block over the budget before any chunk is read. Every
/// part's blocks are read, so every part's block size counts.
fn check_budget(
    headers: &[Header],
    selection: &Selection,
    canvas: (u32, u32),
    rect: PsdRect,
    budget: ImageBudget,
) -> Result<(), PsdError> {
    let mut charge = DecodeBudget::new(budget);
    for header in headers {
        if header.deep {
            return Err(unsupported("deep OpenEXR images"));
        }
        let (width, rows) = match header.blocks {
            BlockDescription::ScanLines => (
                header.layer_size.0,
                header.compression.scan_lines_per_block(),
            ),
            BlockDescription::Tiles(tiles) => (tiles.tile_size.0, tiles.tile_size.1),
        };
        DecodeBudget::new(budget).charge(
            "OpenEXR block",
            &[width, rows, header.channels.bytes_per_pixel],
        )?;
    }
    // Per pixel and channel: 4 bytes of float and 1 of the 8-bit working copy.
    let channels = selection.colours.len() + 1;
    let canvas = [canvas.0 as usize, canvas.1 as usize];
    let layer = [rect.width() as usize, rect.height() as usize];
    for [width, height] in [canvas, layer] {
        for _ in 0..channels {
            charge.charge("OpenEXR plane", &[width, height, 5])?;
        }
    }
    if selection.luma_chroma {
        charge.charge(
            "OpenEXR chroma",
            &[layer[0], layer[1], luma_chroma::SCRATCH_BYTES],
        )?;
    }
    Ok(())
}

/// Refuse a DWA block whose stored section sizes are beyond what its pixels
/// can hold. The crate allocates from them, and an allocation that fails
/// aborts the process instead of returning an error.
fn check_dwa_sizes(chunk: &Chunk, header: &Header) -> Result<(), PsdError> {
    if !matches!(
        header.compression,
        Compression::DWAA(_) | Compression::DWAB(_)
    ) {
        return Ok(());
    }
    let data = match &chunk.compressed_block {
        CompressedBlock::ScanLine(block) => &block.compressed_pixels_le,
        CompressedBlock::Tile(block) => &block.compressed_pixels_le,
        _ => return Ok(()),
    };
    // Eleven little-endian counters lead the block; a shorter one is refused
    // by the crate.
    let Some(counters) = data.get(..88) else {
        return Ok(());
    };
    let counter = |i: usize| {
        u64::from_le_bytes(
            counters[i * 8..i * 8 + 8]
                .try_into()
                .expect("eight bytes per counter"),
        )
    };
    let size = header
        .get_block_data_indices(&chunk.compressed_block)
        .and_then(|block| header.get_absolute_block_pixel_coordinates(block))
        .map_err(exr_error)?
        .size;
    let (width, rows) = (size.0, size.1);
    let bytes = (width * rows * header.channels.bytes_per_pixel) as u64;
    // The DCT works on whole 8x8 cells, one value per cell pixel at most.
    let cells = (width.next_multiple_of(8) * rows.next_multiple_of(8)) as u64
        * header.channels.list.len() as u64;
    let limits = [
        (1, bytes),     // raw channels
        (6, 2 * bytes), // run-length tokens
        (7, bytes),     // run-length channels
        (8, cells),     // AC coefficients
        (9, cells),     // DC coefficients
    ];
    // A block stored raw has pixels here, not counters.
    if data.len() as u64 != bytes && limits.iter().any(|&(i, limit)| counter(i) > limit) {
        return Err(invalid("damaged OpenEXR file: block size"));
    }
    Ok(())
}

struct Block {
    x: usize,
    y: usize,
    width: usize,
    height: usize,
    /// One plane per wanted channel, at that channel's own resolution.
    planes: Vec<Vec<f32>>,
}

/// Decompress one chunk and keep the wanted channels; `None` for a reduced
/// resolution level.
fn extract(
    chunk: Chunk,
    meta: &MetaData,
    header: &Header,
    wanted: &[usize],
) -> Result<Option<Block>, PsdError> {
    check_dwa_sizes(&chunk, header)?;
    let block = if subsampled::applies_to(header) {
        subsampled::decompress(chunk, header)?
    } else {
        UncompressedBlock::decompress_chunk(chunk, meta, false).map_err(exr_error)?
    };
    if (block.index.level.0, block.index.level.1) != (0, 0) {
        return Ok(None);
    }
    let (width, height) = (block.index.pixel_size.0, block.index.pixel_size.1);
    let (x, y) = (block.index.pixel_position.0, block.index.pixel_position.1);
    let damaged = || invalid("damaged OpenEXR file: block size");
    if width == 0
        || height == 0
        || x + width > header.layer_size.0
        || y + height > header.layer_size.1
    {
        return Err(damaged());
    }
    let channels = &header.channels.list;
    let mut planes: Vec<Vec<f32>> = wanted
        .iter()
        .map(|&i| {
            let step = channels[i].sampling;
            Vec::with_capacity((width / step.0) * height.div_ceil(step.1))
        })
        .collect();
    let mut rest = &block.data[..];
    for row in y..y + height {
        for (index, channel) in channels.iter().enumerate() {
            if !row.is_multiple_of(channel.sampling.1) {
                continue;
            }
            let bytes = width / channel.sampling.0 * channel.sample_type.bytes_per_sample();
            let (line, after) = rest.split_at_checked(bytes).ok_or_else(damaged)?;
            rest = after;
            if let Some(slot) = wanted.iter().position(|&i| i == index) {
                push_samples(line, channel.sample_type, &mut planes[slot]);
            }
        }
    }
    if !rest.is_empty() {
        return Err(damaged());
    }
    Ok(Some(Block {
        x,
        y,
        width,
        height,
        planes,
    }))
}

/// Append one row of samples, which the crate hands over in native byte order.
fn push_samples(bytes: &[u8], kind: SampleType, out: &mut Vec<f32>) {
    let words = || bytes.as_chunks::<4>().0.iter();
    match kind {
        SampleType::F16 => out.extend(
            bytes
                .as_chunks::<2>()
                .0
                .iter()
                .map(|b| exr::prelude::f16::from_ne_bytes(*b).to_f32()),
        ),
        SampleType::F32 => out.extend(words().map(|b| f32::from_ne_bytes(*b))),
        SampleType::U32 => out.extend(words().map(|b| u32::from_ne_bytes(*b) as f32)),
    }
}

/// Copy the part of `plane` (over `rect`) that lies on the canvas.
fn on_canvas(plane: &[f32], rect: PsdRect, canvas: (u32, u32), out: &mut [f32]) {
    let (width, height) = (canvas.0 as i32, canvas.1 as i32);
    let (left, right) = (rect.left.max(0), rect.right.min(width));
    if left >= right {
        return;
    }
    let run = (right - left) as usize;
    let stride = rect.width() as usize;
    for y in rect.top.max(0)..rect.bottom.min(height) {
        let from = (y - rect.top) as usize * stride + (left - rect.left) as usize;
        let to = y as usize * width as usize + left as usize;
        out[to..to + run].copy_from_slice(&plane[from..from + run]);
    }
}

fn narrow(plane: &[f32]) -> Vec<u8> {
    plane.iter().map(|&v| Samples::narrow_f32(v)).collect()
}

fn build(image: Decoded, name: &str) -> Result<Document, PsdError> {
    let (width, height) = image.canvas;
    let n = width as usize * height as usize;
    let rect = image.rect;
    let whole = PsdRect {
        top: 0,
        left: 0,
        bottom: height as i32,
        right: width as i32,
    };
    let gray = image.colours.len() == 1;
    let mode = if gray {
        ColorMode::Grayscale
    } else {
        ColorMode::Rgb
    };
    let background = image.alpha.is_none() && rect == whole;
    let covers =
        rect.left <= 0 && rect.top <= 0 && rect.right >= whole.right && rect.bottom >= whole.bottom;
    // Outside its data window an image without alpha is still transparent.
    let alpha = match image.alpha {
        Some(alpha) => Some(alpha),
        None if background => None,
        None => Some(vec![1.0; rect.width() as usize * rect.height() as usize]),
    };

    let colours = image.colours.len();
    let mut merged = vec![0f32; n * (colours + 1)];
    for (c, plane) in image.colours.iter().chain(&alpha).enumerate() {
        on_canvas(plane, rect, image.canvas, &mut merged[c * n..(c + 1) * n]);
    }
    let merged_alpha =
        alpha.is_some() && (!covers || merged[colours * n..].iter().any(|a| *a != 1.0));
    if !merged_alpha {
        merged.truncate(colours * n);
    }

    let mut channels = Vec::with_capacity(colours + 1);
    let mut native = Vec::with_capacity(colours + 1);
    for (c, plane) in image.colours.into_iter().enumerate() {
        channels.push(Channel {
            id: c as i16,
            data: narrow(&plane).into(),
        });
        native.push((c as i16, Samples::F32(plane.into())));
    }
    if let Some(alpha) = alpha {
        channels.push(Channel {
            id: -1,
            data: narrow(&alpha).into(),
        });
        native.push((-1, Samples::F32(alpha.into())));
    }

    // The working model stays 8-bit; the source depth marks the document 32-bit.
    let mut doc = Document::new(width, height, mode, BitDepth::Eight);
    doc.composite
        .replace(PixelBuffer {
            width,
            height,
            channels: (colours + usize::from(merged_alpha)) as u8,
            data: narrow(&merged).into(),
        })
        .map_err(|_| invalid("OpenEXR image layout"))?;
    doc.source
        .set_native(
            Some(BitDepth::ThirtyTwo),
            Some(SourcePlanes {
                depth: BitDepth::ThirtyTwo,
                width,
                height,
                samples: Samples::F32(merged.into()),
            }),
        )
        .map_err(|_| invalid("OpenEXR image layout"))?;
    doc.composite.set_signed_merged_alpha(merged_alpha);
    let lock = if background {
        LockFlags::default()
            .with(LockFlags::TRANSPARENCY, true)
            .with(LockFlags::POSITION, true)
    } else {
        LockFlags::default()
    };
    let mut layer = Layer::from_parts(
        LayerParts {
            name: if background { "Background" } else { name }.to_string(),
            rect,
            channels,
            background,
            lock,
            ..Default::default()
        },
        LayerContent::Pixel,
    );
    layer.source_channels = Some(SourceChannels::new(BitDepth::ThirtyTwo, rect, native));
    doc.layers = LayerStack::from_layers(vec![layer]);

    let profile = if gray {
        Profile::linear_gray()
    } else {
        image
            .chromaticities
            .and_then(|c| Profile::linear_rgb(&c))
            .or_else(|| Profile::linear_rgb(&Chromaticities::REC709))
            .expect("Rec. 709 is an RGB space")
    };
    crate::embed_document_icc(&mut doc, &profile.to_icc());
    if image.pixel_aspect.is_finite() && (0.01..=100.0).contains(&image.pixel_aspect) {
        crate::set_document_pixel_aspect_ratio(&mut doc, image.pixel_aspect);
    }
    Ok(doc)
}
