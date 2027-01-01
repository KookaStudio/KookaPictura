//! OpenEXR to a 32-bit document.

use std::collections::{BTreeMap, HashSet};
use std::panic::{catch_unwind, AssertUnwindSafe};

use exr::block::chunk::{Chunk, CompressedBlock};
use exr::block::UncompressedBlock;
use exr::compression::Compression;
use exr::math::Vec2;
use exr::meta::attribute::SampleType;
use exr::meta::header::Header;
use exr::meta::MetaData;
use pictura_color::{Chromaticities, Profile};
use pictura_core::{
    BitDepth, Channel, ColorMode, Document, Layer, LayerContent, LayerParts, LayerStack, LockFlags,
    PixelBuffer, Plane, PsdRect, Samples, SourceChannels, SourcePlanes,
};
use rayon::prelude::*;

use super::images::{self, Selection};
use super::{luma_chroma, subsampled, ExrOptions, HALF_MAX};
use crate::error::PsdError;
use crate::probe::ImageBudget;

/// An opened OpenEXR image.
pub struct ExrDocument {
    pub doc: Document,
    /// What the file held besides the opened images, for the user; `None` when
    /// nothing was left out.
    pub omitted: Option<String>,
    /// What writing the flattened document over the file would lose: the other
    /// layers, the omitted content and the pixels outside the display window.
    /// `None` when nothing is.
    pub overwrite_loses: Option<String>,
    /// The main image's own pixel type and compression.
    pub options: ExrOptions,
}

/// A decoded file: its images over one canvas, the main one first.
struct Decoded {
    canvas: (u32, u32),
    images: Vec<Image>,
    chromaticities: Option<Chromaticities>,
    pixel_aspect: f64,
    /// Parts, layers and channels that were not opened.
    left_out: Vec<String>,
    options: ExrOptions,
}

/// One image: planar straight-alpha samples over its data window.
struct Image {
    name: Option<String>,
    rect: PsdRect,
    colours: Vec<Vec<f32>>,
    alpha: Option<Vec<f32>>,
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

/// Decode `bytes` to a 32-bit document with a layer for each image it holds,
/// the main one at the bottom and the others hidden. `name` names a layer the
/// file does not. A panic in the decoder is reported as a damaged file.
pub fn decode_document(
    bytes: &[u8],
    name: &str,
    budget: ImageBudget,
) -> Result<ExrDocument, PsdError> {
    let mut file = decode_guarded(bytes, budget, true)?;
    let mut lost = std::mem::take(&mut file.left_out);
    let omitted = (!lost.is_empty()).then(|| {
        format!(
            "Part of the OpenEXR file was not opened; left out: {}.",
            lost.join("; ")
        )
    });
    match file.images.len() - 1 {
        0 => {}
        1 => lost.insert(0, "1 other layer".to_string()),
        n => lost.insert(0, format!("{n} other layers")),
    }
    let (rect, canvas) = (file.images[0].rect, file.canvas);
    if rect.left < 0
        || rect.top < 0
        || i64::from(rect.right) > i64::from(canvas.0)
        || i64::from(rect.bottom) > i64::from(canvas.1)
    {
        lost.push("pixels outside the display window".to_string());
    }
    Ok(ExrDocument {
        options: file.options,
        doc: build(file, name)?,
        omitted,
        overwrite_loses: (!lost.is_empty()).then(|| lost.join("; ")),
    })
}

/// Decode the main image to sRGB RGBA8, clipped at white, for the 8-bit import edges
/// (Place, thumbnails, stacks).
pub fn decode(bytes: &[u8], budget: ImageBudget) -> Option<(Vec<u8>, u32, u32)> {
    let doc = build(decode_guarded(bytes, budget, false).ok()?, "").ok()?;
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

fn decode_guarded(bytes: &[u8], budget: ImageBudget, all: bool) -> Result<Decoded, PsdError> {
    catch_unwind(AssertUnwindSafe(|| decode_file(bytes, budget, all)))
        .unwrap_or_else(|_| Err(invalid("damaged OpenEXR file")))
}

/// One part's wanted channels while its blocks are read.
struct PartPlanes {
    /// The plane each channel of the part goes to, `None` for an unwanted one.
    slots: Vec<Option<usize>>,
    size: (usize, usize),
    sampling: Vec<Vec2<usize>>,
    planes: Vec<Vec<f32>>,
    seen: HashSet<(usize, usize)>,
    covered: usize,
}

impl PartPlanes {
    fn new(header: &Header, wanted: &[usize]) -> Self {
        let mut slots = vec![None; header.channels.list.len()];
        for (slot, &channel) in wanted.iter().enumerate() {
            slots[channel] = Some(slot);
        }
        let size = (header.layer_size.0, header.layer_size.1);
        let sampling: Vec<Vec2<usize>> = wanted
            .iter()
            .map(|&i| header.channels.list[i].sampling)
            .collect();
        let planes = sampling
            .iter()
            .map(|step| vec![0f32; (size.0 / step.0) * (size.1 / step.1)])
            .collect();
        Self {
            slots,
            size,
            sampling,
            planes,
            seen: HashSet::new(),
            covered: 0,
        }
    }

    fn store(&mut self, block: Block) -> Result<(), PsdError> {
        if !self.seen.insert((block.x, block.y)) {
            return Err(invalid("damaged OpenEXR file: repeated block"));
        }
        self.covered += block.width * block.height;
        let width = self.size.0;
        for ((plane, samples), step) in self
            .planes
            .iter_mut()
            .zip(&block.planes)
            .zip(&self.sampling)
        {
            let (first, run) = (block.y.div_ceil(step.1), block.width / step.0);
            for (row, line) in samples.chunks_exact(run).enumerate() {
                let at = (first + row) * (width / step.0) + block.x / step.0;
                plane[at..at + run].copy_from_slice(line);
            }
        }
        Ok(())
    }
}

/// Decode the main image, and with `all` every other one.
fn decode_file(bytes: &[u8], budget: ImageBudget, all: bool) -> Result<Decoded, PsdError> {
    if !super::is_exr(bytes) {
        return Err(invalid("not an OpenEXR file"));
    }
    let (sites, factors) = subsampled::find(bytes).unwrap_or_default();
    let reader =
        exr::block::read(subsampled::Unsampled::new(bytes, sites), false).map_err(exr_error)?;
    let mut meta = reader.meta_data().clone();
    let mut plan = images::plan(&mut meta.headers, &factors, budget, all)?;

    let mut wanted: BTreeMap<usize, Vec<usize>> = BTreeMap::new();
    for image in &plan.images {
        wanted.entry(image.part).or_default().extend(image.stored());
    }
    let mut parts: BTreeMap<usize, PartPlanes> = wanted
        .into_iter()
        .map(|(part, wanted)| (part, PartPlanes::new(&meta.headers[part], &wanted)))
        .collect();
    let batch = rayon::current_num_threads().max(1) * 2;
    let main_part = plan.images[0].part;
    let mut chunks = reader.all_chunks(false).map_err(exr_error)?;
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
            .filter(|chunk| parts.contains_key(&chunk.layer_index))
            .map(|chunk| {
                let part = chunk.layer_index;
                let slots = &parts[&part].slots;
                // A panic here is damage to this part alone.
                let block = catch_unwind(AssertUnwindSafe(|| {
                    extract(chunk, &meta, &meta.headers[part], slots)
                }));
                let damaged = || Err(invalid("damaged OpenEXR file"));
                (part, block.unwrap_or_else(|_| damaged()))
            })
            .collect::<Vec<_>>();
        for (part, block) in blocks {
            let Some(planes) = parts.get_mut(&part) else {
                continue;
            };
            let stored = block.and_then(|block| match block {
                Some(block) => planes.store(block),
                None => Ok(()),
            });
            if let Err(error) = stored {
                if part == main_part {
                    return Err(error);
                }
                parts.remove(&part);
            }
        }
    }
    parts.retain(|_, p| p.covered == p.size.0 * p.size.1);
    if !parts.contains_key(&main_part) {
        return Err(invalid("damaged OpenEXR file: missing blocks"));
    }
    let (images, damaged) = plan
        .images
        .into_iter()
        .partition(|image| parts.contains_key(&image.part));
    plan.images = images;
    let damaged: Vec<_> = Vec::into_iter(damaged)
        .map(|image| (image, "damaged".to_string()))
        .collect();
    plan.left_out.splice(0..0, images::refusals(&damaged));

    let main = &meta.headers[plan.images[0].part];
    let shared = &main.shared_attributes;
    let xy = |v: Vec2<f32>| [f64::from(v.0), f64::from(v.1)];
    let chromaticities = shared.chromaticities.map(|c| Chromaticities {
        red: xy(c.red),
        green: xy(c.green),
        blue: xy(c.blue),
        white: xy(c.white),
    });
    let options = ExrOptions {
        half: plan.images[0]
            .stored()
            .iter()
            .all(|&i| main.channels.list[i].sample_type == SampleType::F16),
        compression: ExrOptions::code(main.compression),
    };
    let (canvas, _) = images::windows(main, budget)?;
    let mut stored: BTreeMap<usize, _> = parts
        .into_iter()
        .map(|(part, p)| (part, p.planes.into_iter()))
        .collect();
    let images = plan
        .images
        .iter()
        .map(|selection| {
            let header = &meta.headers[selection.part];
            let planes = stored
                .get_mut(&selection.part)
                .expect("the part was read")
                .by_ref()
                .take(selection.stored().len())
                .collect();
            finish(selection, header, planes, chromaticities, budget)
        })
        .collect::<Result<Vec<_>, _>>()?;
    Ok(Decoded {
        canvas,
        images,
        chromaticities,
        pixel_aspect: f64::from(shared.pixel_aspect),
        left_out: plan.left_out,
        options,
    })
}

/// Turn an image's stored `planes` into finite, straight-alpha colour.
fn finish(
    selection: &Selection,
    header: &Header,
    mut planes: Vec<Vec<f32>>,
    chromaticities: Option<Chromaticities>,
    budget: ImageBudget,
) -> Result<Image, PsdError> {
    let (_, rect) = images::windows(header, budget)?;
    let (width, height) = (rect.width() as usize, rect.height() as usize);
    let chroma_step = selection.chroma_step(header)?;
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
    Ok(Image {
        name: selection.name.clone(),
        rect,
        colours,
        alpha,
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
    slots: &[Option<usize>],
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
    let mut planes = vec![Vec::new(); slots.iter().flatten().count()];
    for (channel, slot) in channels.iter().zip(slots) {
        if let Some(slot) = *slot {
            let step = channel.sampling;
            planes[slot].reserve_exact((width / step.0) * height.div_ceil(step.1));
        }
    }
    let mut rest = &block.data[..];
    for row in y..y + height {
        for (channel, slot) in channels.iter().zip(slots) {
            if !row.is_multiple_of(channel.sampling.1) {
                continue;
            }
            let bytes = width / channel.sampling.0 * channel.sample_type.bytes_per_sample();
            let (line, after) = rest.split_at_checked(bytes).ok_or_else(damaged)?;
            rest = after;
            if let Some(slot) = *slot {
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

fn build(file: Decoded, name: &str) -> Result<Document, PsdError> {
    let (width, height) = file.canvas;
    let n = width as usize * height as usize;
    let whole = PsdRect {
        top: 0,
        left: 0,
        bottom: height as i32,
        right: width as i32,
    };
    let colours = file
        .images
        .iter()
        .map(|image| image.colours.len())
        .max()
        .unwrap_or(1);
    let gray = colours == 1;
    let mode = if gray {
        ColorMode::Grayscale
    } else {
        ColorMode::Rgb
    };
    let only = file.images.len() == 1;

    // Only the main image shows, so the merged image is that one.
    let main = &file.images[0];
    let rect = main.rect;
    let mut merged = vec![0f32; n * (colours + 1)];
    for (c, plane) in merged.chunks_exact_mut(n).take(colours).enumerate() {
        let from = &main.colours[c.min(main.colours.len() - 1)];
        on_canvas(from, rect, file.canvas, plane);
    }
    let covers =
        rect.left <= 0 && rect.top <= 0 && rect.right >= whole.right && rect.bottom >= whole.bottom;
    let merged_alpha = match &main.alpha {
        Some(alpha) => {
            let plane = &mut merged[colours * n..];
            on_canvas(alpha, rect, file.canvas, plane);
            !covers || plane.iter().any(|a| *a != 1.0)
        }
        None if covers => false,
        // Outside its data window an image without alpha is still transparent.
        None => {
            let opaque = vec![1.0; rect.width() as usize * rect.height() as usize];
            on_canvas(&opaque, rect, file.canvas, &mut merged[colours * n..]);
            true
        }
    };
    if !merged_alpha {
        merged.truncate(colours * n);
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
    let layers = file
        .images
        .into_iter()
        .enumerate()
        .map(|(i, image)| {
            let background = only && image.alpha.is_none() && image.rect == whole;
            layer(image, name, colours, background, i == 0)
        })
        .collect();
    doc.layers = LayerStack::from_layers(layers);

    let profile = if gray {
        Profile::linear_gray()
    } else {
        file.chromaticities
            .and_then(|c| Profile::linear_rgb(&c))
            .or_else(|| Profile::linear_rgb(&Chromaticities::REC709))
            .expect("Rec. 709 is an RGB space")
    };
    crate::embed_document_icc(&mut doc, &profile.to_icc());
    if file.pixel_aspect.is_finite() && (0.01..=100.0).contains(&file.pixel_aspect) {
        crate::set_document_pixel_aspect_ratio(&mut doc, file.pixel_aspect);
    }
    Ok(doc)
}

/// The 32-bit layer of `image` in a document with `colours` colour channels; a
/// luminance image in an RGB document repeats its gray.
fn layer(image: Image, name: &str, colours: usize, background: bool, visible: bool) -> Layer {
    let rect = image.rect;
    let mut channels = Vec::with_capacity(colours + 1);
    let mut native = Vec::with_capacity(colours + 1);
    let mut push = |id: i16, data: Plane<u8>, samples: Samples| {
        channels.push(Channel { id, data });
        native.push((id, samples));
    };
    let repeats = colours / image.colours.len();
    for (c, plane) in image.colours.into_iter().enumerate() {
        let narrowed: Plane<u8> = narrow(&plane).into();
        let samples = Samples::F32(plane.into());
        for id in c..c + repeats {
            push(id as i16, narrowed.clone(), samples.clone());
        }
    }
    if !background {
        let alpha = image
            .alpha
            .unwrap_or_else(|| vec![1.0; rect.width() as usize * rect.height() as usize]);
        push(-1, narrow(&alpha).into(), Samples::F32(alpha.into()));
    }
    let lock = if background {
        LockFlags::default()
            .with(LockFlags::TRANSPARENCY, true)
            .with(LockFlags::POSITION, true)
    } else {
        LockFlags::default()
    };
    let name = if background {
        "Background".to_string()
    } else {
        image.name.unwrap_or_else(|| name.to_string())
    };
    let mut layer = Layer::from_parts(
        LayerParts {
            name,
            rect,
            channels,
            background,
            visible,
            lock,
            ..Default::default()
        },
        LayerContent::Pixel,
    );
    layer.source_channels = Some(SourceChannels::new(BitDepth::ThirtyTwo, rect, native));
    layer
}
