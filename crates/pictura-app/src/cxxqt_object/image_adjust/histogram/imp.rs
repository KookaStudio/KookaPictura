use std::pin::Pin;
use std::sync::atomic::{AtomicBool, Ordering};

use cxx_qt::CxxQtType;
use pictura_codec::hdr_preview::PreviewOptions;
use pictura_core::{rec601_luma, BitDepth, ColorMode, Document, PsdRect, Samples};
use pictura_render::{
    cache_levels, composite_region_level, hdr_scene_region, level_count, level_size,
    native_composite_samples, stream_composite, supports_hdr_scene, PyramidLevel,
};

use super::compute::{luma16, reduce_plane, Bins, Read};
use super::plates;
use super::source::{scoped, Source};
use super::stats::{stats, Pointer};
use crate::cxxqt_object::display_preview::PreviewKind;
use crate::cxxqt_object::prepared_job::{Landed, PreparedJob};
use crate::cxxqt_object::qobject::PictureView;
use crate::cxxqt_object::tiles::LevelSnapshotJob;
use crate::cxxqt_object::PictureViewRust;

/// Rows one streamed uncached chunk composites.
const ROWS: u32 = 256;

/// The panel's histogram worker. Each start supersedes the held run and
/// takes the next ticket, so only the newest result lands.
#[derive(Default)]
pub(in crate::cxxqt_object) struct HistogramJob {
    pub(super) job: PreparedJob<Read>,
    pub(super) ticket: u64,
}

/// One histogram read, captured on the GUI thread.
#[derive(Clone)]
pub(in crate::cxxqt_object) struct Request {
    pub(in crate::cxxqt_object) source: Source,
    pub(in crate::cxxqt_object) path: Option<String>,
    pub(in crate::cxxqt_object) uncached: bool,
    /// The view-pyramid level a cached read uses (cache level − 1).
    pub(in crate::cxxqt_object) level: usize,
    /// The Entire Image read of `level` from the display tiles.
    pub(in crate::cxxqt_object) snapshot: Option<PyramidLevel>,
    pub(in crate::cxxqt_object) hdr: PreviewOptions,
    pub(in crate::cxxqt_object) allow_retained: bool,
}

/// The pyramid level a cached read uses for a `width`×`height` document: the
/// coarsest level the display pyramid holds under the Cache Levels preference.
pub(in crate::cxxqt_object) fn cached_level(
    width: u32,
    height: u32,
    max_cache_levels: usize,
) -> usize {
    level_count(width, height).min(max_cache_levels.max(1)) - 1
}

/// The extra channels whose planes cover the document.
fn extras(doc: &Document) -> Vec<&[u8]> {
    let size = doc.width as usize * doc.height as usize;
    doc.channels
        .iter()
        .map(|c| c.data.as_slice())
        .filter(|plane| plane.len() == size)
        .collect()
}

fn whole(width: u32, height: u32) -> PsdRect {
    PsdRect {
        top: 0,
        left: 0,
        bottom: height as i32,
        right: width as i32,
    }
}

/// The histogram `request` asks for. `None` when cancelled.
pub(in crate::cxxqt_object) fn compute(
    doc: &Document,
    request: &Request,
    cancel: &AtomicBool,
) -> Option<Bins> {
    // Alpha and spot channels belong to the document, not a layer, so they
    // are read whole whatever the Source; each plane's statistics count its
    // own pixels.
    let planes = extras(doc);
    let source = scoped(doc, request.source, request.path.as_deref());
    let (w, h) = (doc.width, doc.height);
    if let Some(mode) = plates::source_mode(doc) {
        return compute_source_mode(doc, &source, mode, &planes, request, cancel);
    }
    if !request.uncached {
        let level = request.level;
        let mut bins = Bins::new(256, planes.len(), (level + 1) as u8);
        match &request.snapshot {
            Some(snapshot) => bins.add_premultiplied(snapshot.data()),
            None => {
                let (lw, lh) = level_size(w, h, level);
                let read = composite_region_level(&source, whole(lw, lh), level, &|b| b);
                bins.add_premultiplied(read.data());
            }
        }
        for (i, plane) in planes.iter().enumerate() {
            bins.add_extra(i, &reduce_plane(plane, w as usize, h as usize, level));
        }
        return (!cancel.load(Ordering::Relaxed)).then_some(bins);
    }
    let depth = doc.source.depth();
    let mut bins = if depth == Some(BitDepth::ThirtyTwo) && supports_hdr_scene(&source) {
        let mut bins = Bins::new(256, planes.len(), 1);
        let mut top = 0;
        while top < h {
            if cancel.load(Ordering::Relaxed) {
                return None;
            }
            let bottom = (top + ROWS).min(h);
            let band = PsdRect {
                top: top as i32,
                left: 0,
                bottom: bottom as i32,
                right: w as i32,
            };
            if let Some(samples) = hdr_scene_region(&source, band, false) {
                bins.add_scene(&samples, request.hdr);
            }
            top = bottom;
        }
        bins
    } else if let (Some(BitDepth::Sixteen), Some(Samples::U16(samples))) =
        (depth, native_composite_samples(&source).as_ref())
    {
        // ponytail: the native composite is whole-document (8 bytes a pixel)
        // and cannot be cancelled midway; stream it by band once
        // pictura-render offers a native region read.
        if cancel.load(Ordering::Relaxed) {
            return None;
        }
        let mut bins = Bins::new(65536, planes.len(), 1);
        bins.add_planar_u16(samples.as_slice());
        bins
    } else {
        let mut bins = Bins::new(256, planes.len(), 1);
        stream_composite(&source, whole(w, h), ROWS, |_, chunk| {
            if !cancel.load(Ordering::Relaxed) {
                bins.add_planar(&chunk);
            }
        });
        bins
    };
    for (i, plane) in planes.iter().enumerate() {
        bins.add_extra(i, plane);
    }
    (!cancel.load(Ordering::Relaxed)).then_some(bins)
}

/// Straight planar RGB from premultiplied interleaved RGBA.
fn premultiplied_rgb(rgba: &[u8]) -> Vec<u8> {
    let n = rgba.len() / 4;
    let mut rgb = vec![0u8; 3 * n];
    for (i, px) in rgba.as_chunks::<4>().0.iter().enumerate() {
        let a = u32::from(px[3]);
        if a == 0 {
            continue;
        }
        let straight = |c: u8| ((u32::from(c) * 255 + a / 2) / a).min(255) as u8;
        rgb[i] = straight(px[0]);
        rgb[n + i] = straight(px[1]);
        rgb[2 * n + i] = straight(px[2]);
    }
    rgb
}

/// Bin planar 8-bit source plates over a cached level's premultiplied RGBA.
fn bin_cached_source(bins: &mut Bins, rgba: &[u8], rgb: &[u8], plates: &[u8], mode: ColorMode) {
    let n = rgba.len() / 4;
    let colors = plates::source_channels(mode);
    let has_luma = mode == ColorMode::Cmyk;
    let unit = bins.unit();
    if plates.len() < colors * n || rgb.len() < 3 * n {
        return;
    }
    for (i, px) in rgba.as_chunks::<4>().0.iter().enumerate() {
        if px[3] == 0 {
            continue;
        }
        let mut plate_levels = [0usize; 4];
        for (c, level) in plate_levels.iter_mut().enumerate().take(colors) {
            *level = usize::from(plates[c * n + i]) * unit;
        }
        let luma = if has_luma {
            usize::from(rec601_luma(rgb[i], rgb[n + i], rgb[2 * n + i])) * unit
        } else {
            0
        };
        plates::add_source_pixel(bins, mode, plate_levels, luma);
    }
}

/// Bin planar 16-bit source plates with the working native composite's alpha
/// and luminosity.
fn bin_u16_source(bins: &mut Bins, work: &[u16], plates: &[&[u16]], mode: ColorMode, n: usize) {
    let colors = plates::source_channels(mode);
    let has_luma = mode == ColorMode::Cmyk;
    if work.len() < 4 * n || plates.len() < colors {
        return;
    }
    for i in 0..n {
        if work[3 * n + i] == 0 {
            continue;
        }
        let mut plate_levels = [0usize; 4];
        for (c, level) in plate_levels.iter_mut().enumerate().take(colors) {
            *level = usize::from(plates[c][i]);
        }
        let luma = if has_luma {
            usize::from(luma16(work[i], work[n + i], work[2 * n + i]))
        } else {
            0
        };
        plates::add_source_pixel(bins, mode, plate_levels, luma);
    }
}

fn compute_source_mode(
    doc: &Document,
    source: &Document,
    mode: ColorMode,
    planes: &[&[u8]],
    request: &Request,
    cancel: &AtomicBool,
) -> Option<Bins> {
    let (w, h) = (doc.width, doc.height);
    let color_planes = plates::color_planes(mode);
    let retained = request.allow_retained
        && request.source == Source::EntireImage
        && plates::retained_current(doc, mode);
    if !request.uncached {
        let level = request.level;
        let mut bins = Bins::with_color_planes(256, color_planes, planes.len(), (level + 1) as u8);
        let (lw, lh) = level_size(w, h, level);
        let rgba = match &request.snapshot {
            Some(snapshot) => snapshot.data().to_vec(),
            None => composite_region_level(source, whole(lw, lh), level, &|b| b)
                .data()
                .to_vec(),
        };
        let rgb = premultiplied_rgb(&rgba);
        let source_plates = retained
            .then(|| plates::retained_u8(doc, mode, level))
            .flatten()
            .unwrap_or_else(|| plates::encode_rgb(mode, doc, &rgb));
        bin_cached_source(&mut bins, &rgba, &rgb, &source_plates, mode);
        for (i, plane) in planes.iter().enumerate() {
            bins.add_extra(i, &reduce_plane(plane, w as usize, h as usize, level));
        }
        return (!cancel.load(Ordering::Relaxed)).then_some(bins);
    }

    let n = w as usize * h as usize;
    if retained {
        if let Some(src) = plates::retained_planes_u8(doc, mode) {
            let mut bins = Bins::with_color_planes(256, color_planes, planes.len(), 1);
            stream_composite(source, whole(w, h), ROWS, |offset, chunk| {
                if cancel.load(Ordering::Relaxed) {
                    return;
                }
                let count = chunk.width as usize * chunk.height as usize;
                if chunk.data.len() < 4 * count {
                    return;
                }
                let rgb = &chunk.data[..3 * count];
                let base = offset as usize * w as usize;
                let unit = bins.unit();
                let colors = plates::source_channels(mode);
                let has_luma = mode == ColorMode::Cmyk;
                for i in 0..count {
                    if chunk.data[3 * count + i] == 0 {
                        continue;
                    }
                    let gi = base + i;
                    let mut plate_levels = [0usize; 4];
                    for (c, level) in plate_levels.iter_mut().enumerate().take(colors) {
                        *level = usize::from(src[c][gi]) * unit;
                    }
                    let luma = if has_luma {
                        usize::from(rec601_luma(rgb[i], rgb[count + i], rgb[2 * count + i])) * unit
                    } else {
                        0
                    };
                    plates::add_source_pixel(&mut bins, mode, plate_levels, luma);
                }
            });
            for (i, plane) in planes.iter().enumerate() {
                bins.add_extra(i, plane);
            }
            return (!cancel.load(Ordering::Relaxed)).then_some(bins);
        }
        if let Some(src) = plates::retained_planes_u16(doc, mode) {
            if let Some(Samples::U16(work)) = native_composite_samples(source).as_ref() {
                let mut bins = Bins::with_color_planes(65536, color_planes, planes.len(), 1);
                bin_u16_source(&mut bins, work.as_slice(), &src, mode, n);
                for (i, plane) in planes.iter().enumerate() {
                    bins.add_extra(i, plane);
                }
                return (!cancel.load(Ordering::Relaxed)).then_some(bins);
            }
        }
    }

    if let (Some(BitDepth::Sixteen), Some(Samples::U16(work))) = (
        doc.source.depth(),
        native_composite_samples(source).as_ref(),
    ) {
        let narrow: Vec<u8> = work.iter().map(|&s| (s >> 8) as u8).collect();
        if narrow.len() >= 4 * n {
            let encoded = plates::encode_rgb(mode, doc, &narrow[..3 * n]);
            let mut bins = Bins::with_color_planes(65536, color_planes, planes.len(), 1);
            let colors = plates::source_channels(mode);
            let has_luma = mode == ColorMode::Cmyk;
            for i in 0..n {
                if work[3 * n + i] == 0 {
                    continue;
                }
                let mut plate_levels = [0usize; 4];
                for (c, level) in plate_levels.iter_mut().enumerate().take(colors) {
                    *level = usize::from(encoded[c * n + i]) * 257;
                }
                let luma = if has_luma {
                    usize::from(luma16(work[i], work[n + i], work[2 * n + i]))
                } else {
                    0
                };
                plates::add_source_pixel(&mut bins, mode, plate_levels, luma);
            }
            for (i, plane) in planes.iter().enumerate() {
                bins.add_extra(i, plane);
            }
            return (!cancel.load(Ordering::Relaxed)).then_some(bins);
        }
    }

    let mut bins = Bins::with_color_planes(256, color_planes, planes.len(), 1);
    stream_composite(source, whole(w, h), ROWS, |_, chunk| {
        if cancel.load(Ordering::Relaxed) {
            return;
        }
        let count = chunk.width as usize * chunk.height as usize;
        if chunk.data.len() < 4 * count {
            return;
        }
        let rgb = &chunk.data[..3 * count];
        let encoded = plates::encode_rgb(mode, doc, rgb);
        let unit = bins.unit();
        let colors = plates::source_channels(mode);
        let has_luma = mode == ColorMode::Cmyk;
        for i in 0..count {
            if chunk.data[3 * count + i] == 0 {
                continue;
            }
            let mut plate_levels = [0usize; 4];
            for (c, level) in plate_levels.iter_mut().enumerate().take(colors) {
                *level = usize::from(encoded[c * count + i]) * unit;
            }
            let luma = if has_luma {
                usize::from(rec601_luma(rgb[i], rgb[count + i], rgb[2 * count + i])) * unit
            } else {
                0
            };
            plates::add_source_pixel(&mut bins, mode, plate_levels, luma);
        }
    });
    for (i, plane) in planes.iter().enumerate() {
        bins.add_extra(i, plane);
    }
    (!cancel.load(Ordering::Relaxed)).then_some(bins)
}

/// The document as it was before an active adjustment preview, if any.
fn preview_original(rust: &PictureViewRust) -> Option<Document> {
    let doc = rust.session.doc.as_ref()?;
    if let Some(preview) = rust
        .display_preview
        .as_ref()
        .filter(|preview| preview.kind == PreviewKind::Adjustment)
    {
        let mut original = doc.clone();
        for (path, before) in &preview.pre_layers {
            if let Some(layer) = pictura_render::resolve_path_mut(&mut original, path) {
                *layer = before.clone();
            }
        }
        return Some(original);
    }
    if rust.adjust_jobs.preview_active() {
        if let Some(preview) = rust.session.live.filter_preview() {
            let mut original = doc.clone();
            if let Some(layer) =
                pictura_render::resolve_path_mut(&mut original, &preview.layer_path)
            {
                let restored = preview.baseline.original(layer).into_owned();
                *layer = restored;
            }
            return Some(original);
        }
    }
    None
}

pub(in crate::cxxqt_object) fn histogram_start(
    view: Pin<&mut PictureView>,
    source: i32,
    uncached: bool,
) -> u64 {
    let mut rust = view.rust_mut();
    rust.histogram.job.stop();
    rust.histogram.job.discard();
    rust.histogram.ticket += 1;
    let ticket = rust.histogram.ticket;
    let Some(doc) = rust.session.doc.as_ref().cloned() else {
        return ticket;
    };
    let source = Source::from_index(source);
    let level = cached_level(doc.width, doc.height, cache_levels());
    let original = preview_original(&rust);
    let preview = original.is_some();
    let need_snapshot = !preview && !uncached && source == Source::EntireImage;
    let small = rust.tiles_sync();
    let snapshot = need_snapshot
        .then(|| {
            if small {
                rust.level_snapshot(level as u32)
            } else {
                rust.cached_level_snapshot(level as u32)
            }
        })
        .flatten();
    let snapshot_job = (need_snapshot && snapshot.is_none() && !small)
        .then(|| rust.level_snapshot_job(level as u32))
        .flatten();
    if need_snapshot && snapshot.is_none() && snapshot_job.is_none() && !small {
        return ticket;
    }
    let request = Request {
        source,
        path: rust.layer_target.single().map(str::to_owned),
        uncached,
        level,
        snapshot,
        hdr: rust.hdr_preview_options().unwrap_or_default(),
        allow_retained: true,
    };
    let revision = rust.session.content_revision;
    match original {
        Some(original) => {
            let adjusted_request = Request {
                allow_retained: false,
                ..request.clone()
            };
            rust.histogram
                .job
                .start(doc, revision, move |adjusted, cancel, _| {
                    let adjusted = compute(adjusted, &adjusted_request, cancel)?;
                    let original = compute(&original, &request, cancel)?;
                    Some(Read {
                        adjusted,
                        original: Some(original),
                    })
                });
        }
        None => {
            rust.histogram
                .job
                .start(doc, revision, move |doc, cancel, _| {
                    let snapshot = snapshot_job.and_then(LevelSnapshotJob::build);
                    let request = Request {
                        snapshot,
                        ..request.clone()
                    };
                    Some(Read {
                        adjusted: compute(doc, &request, cancel)?,
                        original: None,
                    })
                });
        }
    }
    ticket
}

pub(in crate::cxxqt_object) fn histogram_take(
    view: Pin<&mut PictureView>,
    ticket: u64,
) -> Vec<u64> {
    let mut rust = view.rust_mut();
    if ticket != rust.histogram.ticket {
        return vec![0];
    }
    if rust.histogram.job.running() {
        return Vec::new();
    }
    let revision = rust.session.content_revision;
    match rust.histogram.job.land(revision) {
        Landed::Ready(read) => read.encode(),
        _ => vec![0],
    }
}

pub(in crate::cxxqt_object) fn histogram_stats(
    bins: &[u64],
    scale: f64,
    first: i32,
    last: i32,
) -> Vec<f64> {
    let s = stats(bins, scale, Pointer::from_ends(first, last));
    vec![s.mean, s.std_dev, s.median, s.pixels, s.count, s.percentile]
}

pub(in crate::cxxqt_object) fn histogram_set_delay_for_test(view: Pin<&mut PictureView>, ms: i32) {
    view.rust_mut().histogram.job.set_delay_for_test(ms);
}
