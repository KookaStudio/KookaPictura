//! A reduced copy of part of a document for interactive filter previews.
//!
//! The Filter Gallery shows its stack on a [`FilterProxy`]: the visible region
//! of the document, box-averaged down to about the pane's device pixels, so a
//! preview costs what the pane shows rather than what the document holds. The
//! proxy is never committed; OK filters the full-resolution layer.
//!
//! ponytail: only pixel planes, raster masks and vector masks are reduced. Live
//! type, smart-object sources and layer-effect sizes still render at document
//! scale inside the proxy, so a preview over such layers is approximate beyond
//! the filter itself; scale them too if a gallery preview over one matters.

use pictura_core::{Coverage, Document, Layer, LayerMask, PixelBuffer, Plane, PsdRect};
use pictura_filters::{Filter, FilterError};
use rayon::prelude::*;

use crate::composite_route::{content_route, ContentRoute};
use crate::document_ops::for_each_layer;

mod cold_source;
pub use cold_source::{ColdSmartSource, PreparedSmartSource};

pub struct FilterProxy {
    doc: Document,
    selection: Option<Coverage>,
}

/// A raster mask's reduced coverage and the reduced composites at its two
/// extremes, for a live mask-stroke preview to interpolate between. Every
/// plane is `width × height` on the proxy grid; the composites are planar.
pub struct MaskExtremes {
    pub width: u32,
    pub height: u32,
    /// The mask's coverage at each proxy pixel, `default_color` outside its
    /// rect, as the mask edit document sees it.
    pub coverage: Vec<u8>,
    /// The proxy composited with the mask hiding everywhere.
    pub hidden: PixelBuffer,
    /// The proxy composited with the mask revealing everywhere.
    pub revealed: PixelBuffer,
}

impl FilterProxy {
    /// The part of `doc` inside `region` (clamped to the canvas), scaled by
    /// `scale` (clamped to `(0, 1]`), with `selection`, a canvas-sized mask,
    /// reduced alongside. `None` for an empty region.
    pub fn new(
        doc: &Document,
        selection: Option<&Coverage>,
        region: PsdRect,
        scale: f64,
    ) -> Option<Self> {
        let job = pictura_core::job::current();
        if job.as_ref().is_some_and(|job| job.cancelled()) {
            return None;
        }
        let region = region.clip_to(doc.width, doc.height)?;
        let scale = if scale.is_finite() && scale > 0.0 {
            scale.min(1.0)
        } else {
            1.0
        };
        let map = Map { region, scale };
        let full = map.rect(region);
        let mut proxy = doc.clone();
        proxy.width = full.width() as u32;
        proxy.height = full.height() as u32;
        proxy
            .source
            .replace_planes(None)
            .expect("valid source planes");
        proxy.channels.clear();
        for_each_layer(&mut proxy.layers, &mut |layer| {
            if !job.as_ref().is_some_and(|job| job.cancelled()) {
                reduce_layer(layer, &map);
            }
        });
        if job.as_ref().is_some_and(|job| job.cancelled()) {
            return None;
        }
        // A layerless document composites from its flat image; a layered one
        // composites its layers, so the reduced composite is unused.
        proxy
            .composite
            .replace(if proxy.layers.is_empty() {
                reduce_flat(doc.composite.buffer(), &map, full)
            } else {
                PixelBuffer::new(
                    full.width() as u32,
                    full.height() as u32,
                    doc.composite.channels,
                )
            })
            .expect("valid composite");
        let selection = selection.and_then(|coverage| {
            let data = coverage.plane_within(region)?;
            let (rect, samples) = map.plane(&data, 0, region)?;
            Coverage::new(rect, samples.into(), coverage.outside())
        });
        if job.as_ref().is_some_and(|job| job.cancelled()) {
            return None;
        }
        Some(Self {
            doc: proxy,
            selection,
        })
    }

    fn smart_preview_room(
        doc: &Document,
        path: &str,
        region: PsdRect,
        budget: usize,
    ) -> Option<usize> {
        let region = region.clip_to(doc.width, doc.height)?;
        let mut layer_count = 0usize;
        let mut count = doc.layers.clone();
        crate::document_ops::for_each_layer(&mut count, &mut |_| {
            layer_count = layer_count.saturating_add(1);
        });
        let per_pixel = layer_count.checked_mul(64)?.checked_add(256)?;
        let estimate = (region.width() as usize)
            .checked_mul(region.height() as usize)
            .and_then(|pixels| pixels.checked_mul(per_pixel))?;
        let room = budget
            .min(crate::layer_source::source_budget())
            .checked_sub(estimate)?;
        let mut candidate = doc.clone();
        let target = crate::resolve_path_mut(&mut candidate, path)?;
        pictura_codec::retire_layer_content(target);
        Self::reduces_faithfully(&candidate).then_some(room)
    }

    fn smart_stage_room(doc: &Document, path: &str, budget: usize) -> Option<usize> {
        Self::smart_preview_room(
            doc,
            path,
            PsdRect {
                top: 0,
                left: 0,
                bottom: doc.height as i32,
                right: doc.width as i32,
            },
            budget,
        )
    }

    /// Check the full-document estimate before staging a new chain.
    pub fn smart_stage_allowed(doc: &Document, path: &str, budget: usize) -> bool {
        crate::resolve_path(doc, path)
            .and_then(|layer| layer.smart_object())
            .and_then(|object| crate::layer_source::embedded_source_if_ready(object, doc))
            .is_some_and(|source| {
                Self::smart_stage_room(doc, path, budget)
                    .is_some_and(|room| source.data.len() <= room)
            })
    }

    /// Prepare a detached decoder job after the normal staging admission.
    pub fn cold_smart_source(doc: &Document, path: &str, budget: usize) -> Option<ColdSmartSource> {
        let object = crate::resolve_path(doc, path)?.smart_object()?;
        ColdSmartSource::new(object, doc, Self::smart_stage_room(doc, path, budget)?)
    }

    /// Check the input region before sampling a warm cached chain.
    pub fn smart_cached_allowed(
        doc: &Document,
        path: &str,
        region: PsdRect,
        budget: usize,
    ) -> bool {
        crate::resolve_path(doc, path)
            .and_then(|layer| crate::layer_source::filtered_source_if_ready(layer, doc))
            .is_some_and(|cached| {
                Self::smart_preview_room(doc, path, region, budget)
                    .is_some_and(|room| cached.buffer.data.len() <= room)
            })
    }

    /// Stage a chain from a retained decoded source without another cache lookup.
    pub fn render_staged_smart(
        doc: &mut Document,
        path: &str,
        budget: usize,
        unfiltered_prefix: bool,
    ) -> Option<PixelBuffer> {
        if !Self::smart_stage_allowed(doc, path, budget) {
            return None;
        }
        let object = crate::resolve_path(doc, path)?.smart_object()?;
        let source = crate::layer_source::embedded_source_if_ready(object, doc)?;
        render_staged_with_source(doc, path, &source, unfiltered_prefix)
    }

    /// Stage against a privately decoded and reserved source. Admission can
    /// change while the decoder is on the worker.
    pub fn render_staged_prepared_smart(
        doc: &mut Document,
        path: &str,
        budget: usize,
        unfiltered_prefix: bool,
        prepared: &PreparedSmartSource<'_>,
    ) -> Option<PixelBuffer> {
        let object = crate::resolve_path(doc, path)?.smart_object()?;
        let room = Self::smart_stage_room(doc, path, budget)?;
        let source = prepared.for_object(object, doc, room)?;
        render_staged_with_source(doc, path, source, unfiltered_prefix)
    }

    /// Filter a reduced copy of an already-rendered Smart Filter chain whose
    /// mask allows full coverage. A cold cache is a refusal.
    pub fn render_cached_smart(
        doc: &Document,
        path: &str,
        region: PsdRect,
        scale: f64,
        filters: &[Filter],
        gpu_enabled: bool,
        budget: usize,
    ) -> Option<PixelBuffer> {
        if !Self::smart_cached_allowed(doc, path, region, budget) {
            return None;
        }
        let layer = crate::resolve_path(doc, path)?;
        let object = layer.smart_object()?;
        if !object.smart_filters_enabled
            || object.stack_mode.is_some()
            || crate::smart_filter::filter_mask_limits_coverage(object)
            || object
                .smart_filters
                .iter()
                .any(|f| f.enabled && crate::decode_smart_filter(f).is_none())
        {
            return None;
        }
        let cached = crate::layer_source::filtered_source_if_ready(layer, doc)?;
        let region = region.clip_to(doc.width, doc.height)?;
        let scale = if scale.is_finite() && scale > 0.0 {
            scale.min(1.0)
        } else {
            1.0
        };
        let map = Map { region, scale };
        let mut proxy = Self::new(doc, None, region, scale)?;
        let target = crate::resolve_path_mut(&mut proxy.doc, path)?;
        let mut channels = Vec::new();
        let mut bounds = None;
        for (index, id) in [0, 1, 2, -1].into_iter().enumerate() {
            let (rect, samples) = map.plane(
                &cached.buffer.data,
                index * cached.buffer.height as usize,
                cached.rect,
            )?;
            bounds = Some(rect);
            channels.push(pictura_core::Channel {
                id,
                data: samples.into(),
            });
        }
        pictura_codec::retire_layer_content(target);
        target.rect = bounds?;
        *target.channels_mut() = channels;
        let lock = target.lock;
        target.lock = pictura_core::LockFlags::default();
        for filter in filters {
            crate::apply_filter(target, filter, None, gpu_enabled).ok()?;
        }
        target.lock = lock;
        Some(crate::composite_rgba(&proxy.doc))
    }

    pub fn width(&self) -> u32 {
        self.doc.width
    }

    pub fn height(&self) -> u32 {
        self.doc.height
    }

    /// The reduced document, for a caller that composites it itself.
    pub fn into_document(self) -> Document {
        self.doc
    }

    /// Whether a proxy of `doc` draws what the document draws, only smaller:
    /// no visible layer carries layer effects, live type, a smart-object source
    /// or smart filters, a fill layer, or an undecoded vector fill, which keep
    /// their document-scale sizes inside the proxy (see the module note).
    pub fn reduces_faithfully(doc: &Document) -> bool {
        fn faithful(layer: &Layer) -> bool {
            // A hidden layer draws nothing, so its content cannot make the
            // reduced copy differ from the document.
            if !layer.visible {
                return true;
            }
            let effects = crate::document_ops::has_layer_style(layer);
            let route = match content_route(layer) {
                ContentRoute::PassThroughGroup
                | ContentRoute::IsolatedGroup
                | ContentRoute::Adjustment(_)
                | ContentRoute::UndecodedAdjustment
                | ContentRoute::Pixels => true,
                ContentRoute::Fill(_) => !crate::document_ops::is_fill_content_layer(layer),
                ContentRoute::SmartFiltered
                | ContentRoute::SmartSource
                | ContentRoute::TypeSource
                | ContentRoute::UndecodedVectorFill => false,
            };
            !effects && route && layer.children().iter().all(faithful)
        }
        doc.layers.iter().all(faithful)
    }

    /// The proxy composited with `filters` applied in order to the layer at
    /// panel path `layer`, gated by the reduced selection. An empty stack
    /// composites the proxy unfiltered.
    pub fn render(
        &self,
        layer: &str,
        filters: &[Filter],
        gpu_enabled: bool,
    ) -> Result<PixelBuffer, FilterError> {
        let mut doc = self.doc.clone();
        if !filters.is_empty() {
            let target = crate::resolve_path_mut(&mut doc, layer)
                .ok_or_else(|| FilterError::Unsupported("no such layer".to_string()))?;
            for filter in filters {
                crate::apply_filter(target, filter, self.selection.as_ref(), gpu_enabled)?;
            }
        }
        Ok(crate::composite_rgba(&doc))
    }

    /// The reduced coverage of the raster mask of the layer at panel path
    /// `layer`, with the proxy composited under a constant-0 and a constant-255
    /// mask. `None` without such a mask.
    pub fn mask_extremes(&self, layer: &str) -> Option<MaskExtremes> {
        let (w, h) = (self.doc.width, self.doc.height);
        let filter_base = layer.strip_suffix("/@sf");
        let mask = crate::mask_coverage_layer(&self.doc, layer)?;
        let (mw, mh) = (mask.rect.width().max(0), mask.rect.height().max(0));
        let data = mask
            .data
            .as_ref()
            .filter(|data| data.len() == (mw * mh) as usize);
        let mut coverage = vec![mask.default_color; w as usize * h as usize];
        if let Some(data) = data {
            for (y, row) in coverage.chunks_mut(w as usize).enumerate() {
                let my = y as i32 - mask.rect.top;
                if !(0..mh).contains(&my) {
                    continue;
                }
                for (x, value) in row.iter_mut().enumerate() {
                    let mx = x as i32 - mask.rect.left;
                    if (0..mw).contains(&mx) {
                        *value = data[(my * mw + mx) as usize];
                    }
                }
            }
        }
        let flat = |value: u8| {
            let mut doc = self.doc.clone();
            let canvas = PsdRect {
                top: 0,
                left: 0,
                bottom: h as i32,
                right: w as i32,
            };
            if let Some(base) = filter_base {
                if let Some(target) = crate::resolve_path_mut(&mut doc, base) {
                    let data = vec![value; w as usize * h as usize].into();
                    pictura_codec::edit_layer(target, |parts| {
                        if let Some(so) = parts.smart_object.as_mut() {
                            so.filter_mask = Some(pictura_core::FilterMask { rect: canvas, data });
                        }
                    });
                }
            } else if let Some(mask) =
                crate::resolve_path_mut(&mut doc, layer).and_then(|l| l.mask.as_mut())
            {
                mask.rect = canvas;
                mask.default_color = value;
                mask.data = Some(vec![value; w as usize * h as usize].into());
            }
            crate::composite_rgba(&doc)
        };
        Some(MaskExtremes {
            width: w,
            height: h,
            coverage,
            hidden: flat(0),
            revealed: flat(255),
        })
    }
}

pub(crate) fn render_staged_with_source(
    doc: &mut Document,
    path: &str,
    source: &PixelBuffer,
    unfiltered_prefix: bool,
) -> Option<PixelBuffer> {
    let layer = crate::resolve_path(doc, path)?;
    let object = layer.smart_object()?;
    let route = content_route(layer);
    let filter = matches!(route, ContentRoute::SmartFiltered);
    if !filter {
        if object.stack_mode.is_some()
            || object
                .smart_filters
                .iter()
                .any(crate::smart_filter::in_chain)
        {
            return None;
        }
        if matches!(route, ContentRoute::Pixels) && !unfiltered_prefix {
            return Some(crate::composite_rgba(doc));
        }
        if !matches!(route, ContentRoute::Pixels | ContentRoute::SmartSource) {
            return None;
        }
    }
    let rect = layer.rect.clip_to(doc.width, doc.height)?;
    let base = crate::smart_source::scale_smart_source(source, layer.rect, rect)?;
    let pixels = if filter {
        let filtered = crate::apply_smart_filter_chain(
            &base,
            &object.smart_filters,
            object.smart_filters_enabled,
        );
        crate::smart_filter::mix_filter_mask(&base, filtered, object, [rect.left, rect.top])
    } else {
        base
    };
    let channels = crate::type_channels::type_channels(&pixels);
    let target = crate::resolve_path_mut(doc, path)?;
    pictura_codec::retire_layer_content(target);
    target.rect = rect;
    *target.channels_mut() = channels;
    Some(crate::composite_rgba(doc))
}

/// Document coordinates inside `region` to proxy coordinates.
struct Map {
    region: PsdRect,
    scale: f64,
}

impl Map {
    fn x(&self, v: i32) -> i32 {
        ((f64::from(v) - f64::from(self.region.left)) * self.scale).round() as i32
    }

    fn y(&self, v: i32) -> i32 {
        ((f64::from(v) - f64::from(self.region.top)) * self.scale).round() as i32
    }

    /// A vector-mask vertex, in 1/256 pixels on both sides.
    fn point(&self, [x, y]: [i32; 2]) -> [i32; 2] {
        let map = |v: i32, origin: i32| {
            ((f64::from(v) - f64::from(origin) * 256.0) * self.scale).round() as i32
        };
        [map(x, self.region.left), map(y, self.region.top)]
    }

    /// The proxy rect of a document rect already inside the region, never
    /// thinner than one pixel.
    fn rect(&self, r: PsdRect) -> PsdRect {
        let (left, top) = (self.x(r.left), self.y(r.top));
        PsdRect {
            top,
            left,
            bottom: self.y(r.bottom).max(top + 1),
            right: self.x(r.right).max(left + 1),
        }
    }

    /// Reduce the plane `data` covering `rect` to its part inside the region:
    /// the proxy rect and its samples, or `None` when nothing is inside.
    /// Reduce the `rect`-sized channel that starts at row `first_row` of
    /// `data` (a stacked buffer holds one channel per `height` rows), read row
    /// by row so a tiled plane is never materialized.
    fn plane(
        &self,
        data: &Plane<u8>,
        first_row: usize,
        rect: PsdRect,
    ) -> Option<(PsdRect, Vec<u8>)> {
        let (sw, sh) = (rect.width().max(0) as usize, rect.height().max(0) as usize);
        if data.len() < (first_row + sh) * sw {
            return None;
        }
        let sub = rect.intersect(self.region)?;
        let out = self.rect(sub);
        let window = Window {
            x: (sub.left - rect.left) as usize,
            y: (sub.top - rect.top) as usize,
            w: sub.width() as usize,
            h: sub.height() as usize,
        };
        let samples = box_reduce(
            data,
            first_row,
            sw,
            window,
            out.width() as usize,
            out.height() as usize,
        );
        if pictura_core::job::current().is_some_and(|job| job.cancelled()) {
            return None;
        }
        Some((out, samples))
    }
}

const EMPTY: PsdRect = PsdRect {
    top: 0,
    left: 0,
    bottom: 0,
    right: 0,
};

fn reduce_flat(flat: &PixelBuffer, map: &Map, full: PsdRect) -> PixelBuffer {
    let canvas = PsdRect {
        top: 0,
        left: 0,
        bottom: flat.height as i32,
        right: flat.width as i32,
    };
    let n = flat.pixel_count();
    let mut out = PixelBuffer::new(full.width() as u32, full.height() as u32, flat.channels);
    let m = out.pixel_count();
    for c in 0..flat.channels as usize {
        let first_row = c * flat.height as usize;
        if let Some((_, samples)) = (flat.data.len() >= (c + 1) * n)
            .then(|| map.plane(&flat.data, first_row, canvas))
            .flatten()
        {
            if samples.len() == m {
                out.data[c * m..(c + 1) * m].copy_from_slice(&samples);
            }
        }
    }
    out
}

fn reduce_layer(layer: &mut Layer, map: &Map) {
    let rect = layer.rect;
    let mut reduced = None;
    for channel in layer.channels_mut() {
        match map.plane(&channel.data, 0, rect) {
            Some((r, samples)) => {
                channel.data = samples.into();
                reduced = Some(r);
            }
            None => channel.data = Vec::new().into(),
        }
    }
    layer.rect = match reduced {
        Some(rect) => rect,
        // A channel-less fill layer draws from its rect; an adjustment layer
        // ignores it, so only fills need the mapped rect.
        None if crate::document_ops::is_fill_content_layer(layer) => {
            rect.intersect(map.region).map_or(EMPTY, |r| map.rect(r))
        }
        None => EMPTY,
    };
    if let Some(mask) = &mut layer.mask {
        *mask = reduce_mask(mask, map);
    }
    if let Some(vector) = &mut layer.vector_mask {
        for point in vector.subpaths.iter_mut().flat_map(|s| &mut s.points) {
            *point = map.point(*point);
        }
        // Also retires the sampling cache and its identity, which describe the
        // full-size path.
        vector.set_feather(vector.feather() * map.scale);
    }
    layer.discard_raw_channels();
    layer.source_channels = None;
}

fn reduce_mask(mask: &LayerMask, map: &Map) -> LayerMask {
    let mut out = mask.clone();
    match &mask.data {
        Some(data) => match map.plane(data, 0, mask.rect) {
            Some((rect, samples)) => {
                out.rect = rect;
                out.data = Some(samples.into());
            }
            None => {
                out.rect = EMPTY;
                out.data = None;
            }
        },
        None => {
            out.rect = mask
                .rect
                .intersect(map.region)
                .map_or(EMPTY, |r| map.rect(r))
        }
    }
    out
}

#[derive(Clone, Copy)]
struct Window {
    x: usize,
    y: usize,
    w: usize,
    h: usize,
}

/// Average `window` of the `stride`-wide plane `src` down to `dw × dh`: each
/// output sample is the mean of the source cells its footprint covers, so
/// fine detail averages out rather than aliasing. Rows run in parallel.
fn box_reduce(
    src: &Plane<u8>,
    first_row: usize,
    stride: usize,
    window: Window,
    dw: usize,
    dh: usize,
) -> Vec<u8> {
    let job = pictura_core::job::current();
    #[cfg(test)]
    let completed = std::sync::atomic::AtomicU64::new(0);
    let span = |o: usize, n: usize, d: usize| {
        let a = o * n / d;
        (a, ((o + 1) * n / d).max(a + 1))
    };
    let xs: Vec<(usize, usize)> = (0..dw).map(|x| span(x, window.w, dw)).collect();
    let mut out = vec![0u8; dw * dh];
    out.par_chunks_mut(dw).enumerate().for_each(|(oy, row)| {
        #[cfg(test)]
        if let Some(job) = &job {
            let done = completed.load(std::sync::atomic::Ordering::Relaxed);
            if done > 0 && crate::filter::cancel_test_support::checkpoint(job, "proxy-reduce", done)
            {
                return;
            }
        }
        if job.as_ref().is_some_and(|job| job.cancelled()) {
            return;
        }
        let (y0, y1) = span(oy, window.h, dh);
        // Whole source rows add into per-column sums, which vectorizes; each
        // output then sums its columns. A column holds at most 255 per row.
        let mut columns = vec![0u32; window.w];
        let mut bytes = vec![0u8; window.w.min(4096)];
        for y in y0..y1 {
            if job.as_ref().is_some_and(|job| job.cancelled()) {
                return;
            }
            for (chunk, sums) in columns.chunks_mut(4096).enumerate() {
                if job.as_ref().is_some_and(|job| job.cancelled()) {
                    return;
                }
                let offset = (first_row + window.y + y) * stride + window.x + chunk * 4096;
                let source = &mut bytes[..sums.len()];
                src.read_into(offset, source);
                for (sum, &v) in sums.iter_mut().zip(source.iter()) {
                    *sum += u32::from(v);
                }
            }
        }
        for (px, &(x0, x1)) in row.iter_mut().zip(&xs) {
            let mut sum = 0u64;
            for chunk in columns[x0..x1].chunks(4096) {
                if job.as_ref().is_some_and(|job| job.cancelled()) {
                    return;
                }
                sum += chunk.iter().map(|&v| u64::from(v)).sum::<u64>();
            }
            let n = ((y1 - y0) * (x1 - x0)) as u64;
            *px = ((sum + n / 2) / n) as u8;
        }
        #[cfg(test)]
        completed.fetch_add(1, std::sync::atomic::Ordering::Relaxed);
    });
    out
}

#[cfg(test)]
mod tests {
    use super::*;

    fn rect(left: i32, top: i32, right: i32, bottom: i32) -> PsdRect {
        PsdRect {
            top,
            left,
            bottom,
            right,
        }
    }

    #[test]
    fn cancelled_proxy_reduction_discards_partial_output() {
        let doc = doc_with_layer(256, 256, rect(0, 0, 256, 256));
        let before = doc.layers[0].channels()[0].data.clone();
        let token = pictura_core::job::JobProgress::new();
        let pause = crate::filter::cancel_test_support::pause_once(&token, "proxy-reduce");
        let worker_token = token.clone();
        let worker = std::thread::spawn(move || {
            let result = pictura_core::job::scope(&worker_token, || {
                FilterProxy::new(&doc, None, rect(0, 0, 256, 256), 0.5)
            });
            (result, doc)
        });
        let reached = pause.wait();
        token.cancel();
        pause.release();
        let (result, doc) = worker.join().expect("preview worker did not panic");
        assert!(reached && pause.completed_units() > 0);
        assert!(!pause.did_work());
        assert!(result.is_none());
        assert_eq!(doc.layers[0].channels()[0].data, before);
    }

    #[test]
    fn box_reduce_reads_a_tiled_plane_in_place() {
        let (w, h) = (600usize, 520usize);
        let bytes: Vec<u8> = (0..w * h).map(|i| (i * 31 % 251) as u8).collect();
        let flat = Plane::from(bytes.clone());
        let mut tiled = Plane::from(bytes);
        tiled.tile(w, h);
        let held = tiled.clone();
        tiled.write_rect_from(300..301, 300..301, w, &[7]);
        let mut reference = flat.clone();
        reference.write_rect_from(300..301, 300..301, w, &[7]);
        let window = Window {
            x: 13,
            y: 9,
            w: 500,
            h: 480,
        };
        let got =
            pictura_core::assert_no_materialization(|| box_reduce(&tiled, 0, w, window, 125, 120));
        let want = box_reduce(&reference, 0, w, window, 125, 120);
        assert_eq!(got, want);
        drop(held);
    }

    #[test]
    fn box_reduce_averages_each_footprint() {
        // 4×2 → 2×1: each output is the mean of a 2×2 block.
        let src = [0, 10, 100, 200, 20, 30, 100, 0];
        let window = Window {
            x: 0,
            y: 0,
            w: 4,
            h: 2,
        };
        assert_eq!(
            box_reduce(&Plane::from(src.to_vec()), 0, 4, window, 2, 1),
            vec![15, 100]
        );
        // Scale 1 copies the window.
        let window = Window {
            x: 1,
            y: 0,
            w: 2,
            h: 2,
        };
        assert_eq!(
            box_reduce(&Plane::from(src.to_vec()), 0, 4, window, 2, 2),
            vec![10, 100, 30, 100]
        );
    }

    fn doc_with_layer(w: u32, h: u32, layer_rect: PsdRect) -> Document {
        let rgba: Vec<u8> = (0..w * h).flat_map(|_| [255, 255, 255, 255]).collect();
        let mut doc = Document::from_rgba("doc", w, h, &rgba);
        let (lw, lh) = (layer_rect.width() as usize, layer_rect.height() as usize);
        let layer = &mut doc.layers[0];
        layer.rect = layer_rect;
        for channel in layer.channels_mut() {
            channel.data = (0..lw * lh)
                .map(|i| if i % lw < lw / 2 { 0 } else { 200 })
                .collect::<Vec<u8>>()
                .into();
        }
        doc
    }

    // [mvp_faithful]
    #[test]
    fn only_a_scale_free_document_reduces_faithfully() {
        let mut doc = doc_with_layer(40, 30, rect(0, 0, 40, 30));
        assert!(FilterProxy::reduces_faithfully(&doc));

        let mut styled = doc.clone();
        pictura_codec::edit_layer(styled.layers[0].as_mut(), |parts| {
            parts.extra_blocks.push(pictura_core::LayerBlock {
                key: *b"lfx2",
                data: vec![0u8; 4].into(),
            })
        });
        assert!(!FilterProxy::reduces_faithfully(&styled));
        styled.layers[0].visible = false;
        assert!(
            FilterProxy::reduces_faithfully(&styled),
            "a hidden styled layer draws nothing"
        );

        let group = pictura_codec::layer_from_parts(pictura_core::LayerParts {
            is_group: true,
            children: pictura_core::LayerStack::from_layers(vec![
                crate::composite_route::tests::type_layer(Vec::new()),
            ]),
            ..Default::default()
        });
        doc.layers = pictura_core::LayerStack::from_layers(vec![doc.layers[0].clone(), group]);
        assert!(!FilterProxy::reduces_faithfully(&doc), "nested live type");
    }

    #[test]
    fn proxy_maps_layers_and_region_to_the_reduced_grid() {
        let doc = doc_with_layer(100, 80, rect(10, 20, 50, 60));
        let proxy = FilterProxy::new(&doc, None, rect(0, 0, 100, 80), 0.5).unwrap();
        assert_eq!((proxy.width(), proxy.height()), (50, 40));
        assert_eq!(proxy.doc.layers[0].rect, rect(5, 10, 25, 30));
        assert_eq!(proxy.doc.layers[0].channels()[0].data.len(), 20 * 20);
        // A region crops: only the part of the layer inside it survives, at
        // region-relative coordinates.
        let crop = FilterProxy::new(&doc, None, rect(30, 0, 100, 40), 1.0).unwrap();
        assert_eq!((crop.width(), crop.height()), (70, 40));
        assert_eq!(crop.doc.layers[0].rect, rect(0, 20, 20, 40));
        // A layer outside the region is emptied.
        let none = FilterProxy::new(&doc, None, rect(60, 0, 100, 80), 1.0).unwrap();
        assert_eq!(none.doc.layers[0].rect, EMPTY);
        assert!(FilterProxy::new(&doc, None, rect(200, 0, 300, 80), 1.0).is_none());
    }

    #[test]
    fn full_scale_proxy_renders_like_the_document() {
        let doc = doc_with_layer(40, 30, rect(0, 0, 40, 30));
        let proxy = FilterProxy::new(&doc, None, rect(0, 0, 40, 30), 1.0).unwrap();
        let filter = Filter::GaussianBlur { radius: 2.0 };
        let got = proxy
            .render("0", std::slice::from_ref(&filter), false)
            .unwrap();
        let mut want = doc.clone();
        crate::apply_filter(&mut want.layers[0], &filter, None, false).unwrap();
        assert_eq!(got, crate::composite_rgba(&want));
        // The proxy itself is untouched by a render.
        assert_eq!(
            proxy.render("0", &[], false).unwrap(),
            crate::composite_rgba(&doc)
        );
    }

    /// A vector mask showing only the left half of a canvas `w` wide.
    fn left_half_mask(w: i32, h: i32) -> pictura_core::VectorMask {
        let p = |x: i32, y: i32| [x * 256, y * 256];
        pictura_core::VectorMask {
            subpaths: vec![pictura_core::VectorSubpath {
                closed: true,
                points: vec![p(0, 0), p(w / 2, 0), p(w / 2, h), p(0, h)],
                ..Default::default()
            }],
            ..Default::default()
        }
    }

    #[test]
    fn reduced_vector_mask_keeps_its_place() {
        let mut doc = doc_with_layer(40, 40, rect(0, 0, 40, 40));
        doc.layers[0].vector_mask = Some(left_half_mask(40, 40));
        let whole = FilterProxy::new(&doc, None, rect(0, 0, 40, 40), 0.5).unwrap();
        let mask = whole.doc.layers[0].vector_mask.as_ref().unwrap();
        assert_eq!(mask.subpaths[0].points[1], [10 * 256, 0]);
        assert_eq!(mask.subpaths[0].points[2], [10 * 256, 20 * 256]);
        // A crop moves the path with the region.
        let crop = FilterProxy::new(&doc, None, rect(10, 8, 40, 40), 1.0).unwrap();
        let mask = crop.doc.layers[0].vector_mask.as_ref().unwrap();
        assert_eq!(mask.subpaths[0].points[1], [10 * 256, -8 * 256]);
    }

    #[test]
    fn reduced_vector_mask_scales_its_feather() {
        let mut doc = doc_with_layer(40, 40, rect(0, 0, 40, 40));
        let mut mask = left_half_mask(40, 40);
        mask.set_feather(8.0);
        let full_size = mask.ident();
        doc.layers[0].vector_mask = Some(mask);
        let proxy = FilterProxy::new(&doc, None, rect(0, 0, 40, 40), 0.25).unwrap();
        let mask = proxy.doc.layers[0].vector_mask.as_ref().unwrap();
        assert_eq!(mask.feather(), 2.0);
        assert_ne!(mask.ident(), full_size, "the feather cache key must differ");
    }

    #[test]
    fn full_scale_proxy_keeps_a_masked_multiply_layer() {
        let mut doc = doc_with_layer(40, 30, rect(0, 0, 40, 30));
        doc.layers[0].blend = pictura_core::BlendMode::Multiply;
        doc.layers[0].vector_mask = Some(left_half_mask(40, 30));
        let proxy = FilterProxy::new(&doc, None, rect(0, 0, 40, 30), 1.0).unwrap();
        assert_eq!(
            proxy.render("0", &[], false).unwrap(),
            crate::composite_rgba(&doc)
        );
    }

    #[test]
    fn selection_is_reduced_with_the_document() {
        let doc = doc_with_layer(40, 40, rect(0, 0, 40, 40));
        let selection = LayerMask {
            rect: rect(0, 0, 40, 40),
            data: Some(vec![255u8; 1600].into()),
            ..Default::default()
        };
        let proxy = FilterProxy::new(
            &doc,
            Some(&selection.edit_coverage().expect("valid mask geometry")),
            rect(0, 0, 40, 40),
            0.25,
        )
        .unwrap();
        let reduced = proxy.selection.as_ref().unwrap();
        assert_eq!(reduced.rect(), rect(0, 0, 10, 10));
        assert_eq!(reduced.row(0, 0, 10), vec![255; 10]);
    }

    #[test]
    fn mask_extremes_reduce_the_coverage_and_bracket_the_composite() {
        let mut doc = doc_with_layer(40, 40, rect(0, 0, 40, 40));
        let unmasked = doc.clone();
        // Left half hidden, right half revealed; the rect covers the top 20 rows,
        // so the default colour shows below it.
        doc.layers[0].mask = Some(LayerMask {
            rect: rect(0, 0, 40, 20),
            default_color: 255,
            data: Some(
                (0..800)
                    .map(|i| if i % 40 < 20 { 0u8 } else { 255 })
                    .collect::<Vec<_>>()
                    .into(),
            ),
            ..Default::default()
        });
        let proxy = FilterProxy::new(&doc, None, rect(0, 0, 40, 40), 0.5).unwrap();
        let ex = proxy.mask_extremes("0").unwrap();
        assert_eq!((ex.width, ex.height), (20, 20));
        assert_eq!(ex.coverage[0], 0, "hidden half");
        assert_eq!(ex.coverage[15], 255, "revealed half");
        assert_eq!(ex.coverage[15 * 20], 255, "default colour outside the rect");

        let revealed = FilterProxy::new(&unmasked, None, rect(0, 0, 40, 40), 0.5)
            .unwrap()
            .render("0", &[], false)
            .unwrap();
        assert_eq!(
            ex.revealed, revealed,
            "255 everywhere is the unmasked layer"
        );
        let mut hidden = unmasked;
        hidden.layers[0].visible = false;
        let hidden = FilterProxy::new(&hidden, None, rect(0, 0, 40, 40), 0.5)
            .unwrap()
            .render("0", &[], false)
            .unwrap();
        assert_eq!(ex.hidden, hidden, "0 everywhere hides the layer");
        assert!(FilterProxy::new(&doc, None, rect(0, 0, 40, 40), 0.5)
            .unwrap()
            .mask_extremes("9")
            .is_none());
    }
}
