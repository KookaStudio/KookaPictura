use std::pin::Pin;
use std::sync::atomic::{AtomicBool, Ordering};

use cxx_qt::CxxQtType;
use pictura_codec::hdr_preview::PreviewOptions;
use pictura_core::{BitDepth, Document, PsdRect, Samples};
use pictura_render::{
    cache_levels, composite_region_level, hdr_scene_region, level_count, level_size,
    native_composite_samples, stream_composite, supports_hdr_scene, PyramidLevel,
};

use super::compute::{reduce_plane, Bins};
use super::source::{scoped, Source};
use super::stats::{stats, Pointer};
use crate::cxxqt_object::prepared_job::{Landed, PreparedJob};
use crate::cxxqt_object::qobject::PictureView;

/// Rows one streamed uncached chunk composites.
const ROWS: u32 = 256;

/// The panel's histogram worker. Each start supersedes the held run and
/// takes the next ticket, so only the newest result lands.
#[derive(Default)]
pub(in crate::cxxqt_object) struct HistogramJob {
    pub(super) job: PreparedJob<Bins>,
    pub(super) ticket: u64,
}

/// One histogram read, captured on the GUI thread.
pub(in crate::cxxqt_object) struct Request {
    pub(in crate::cxxqt_object) source: Source,
    pub(in crate::cxxqt_object) path: Option<String>,
    pub(in crate::cxxqt_object) uncached: bool,
    /// The view-pyramid level a cached read uses (cache level − 1).
    pub(in crate::cxxqt_object) level: usize,
    /// The Entire Image read of `level` from the display tiles.
    pub(in crate::cxxqt_object) snapshot: Option<PyramidLevel>,
    pub(in crate::cxxqt_object) hdr: PreviewOptions,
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
    let snapshot = (!uncached && source == Source::EntireImage)
        .then(|| rust.level_snapshot(level as u32))
        .flatten();
    let request = Request {
        source,
        path: rust.layer_target.single().map(str::to_owned),
        uncached,
        level,
        snapshot,
        hdr: rust.hdr_preview_options().unwrap_or_default(),
    };
    let revision = rust.session.content_revision;
    rust.histogram
        .job
        .start(doc, revision, move |doc, cancel, _| {
            compute(doc, &request, cancel)
        });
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
        Landed::Ready(bins) => bins.encode(),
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
