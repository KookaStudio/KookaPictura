use super::helpers::paint_timing;
use cxx_qt_lib::{QImage, QImageFormat};
use pictura_codec::buffer_to_srgb;
use pictura_core::{BlendMode, Document, Layer, LayerMask, PixelBuffer, PsdRect};
use pictura_paint::stamp::{layer_surface, sample_scope, surface_from_composite, CloneSampling};
use pictura_render::PyramidLevel;
use std::time::Instant;
/// The pure half of a region refresh: the clamped origin, the working-space
/// buffer and its straight-sRGB frame. Patching the view is the caller's.
pub(super) struct RegionComposite {
    pub(super) x0: i32,
    pub(super) y0: i32,
    pub(super) clipped: PsdRect,
    pub(super) raw: PixelBuffer,
    /// The display copy; `None` for a whole-document region of a large
    /// document, whose deferred landing never reads it (#1290), so the caller
    /// converts on demand ([`RegionComposite::take_srgb`]).
    pub(super) srgb: Option<PixelBuffer>,
}

impl RegionComposite {
    /// Whether the region covers the document, so it replaces the composite
    /// instead of patching it.
    pub(super) fn is_whole(&self, doc: &Document) -> bool {
        self.x0 == 0
            && self.y0 == 0
            && self.clipped.width() == doc.width as i32
            && self.clipped.height() == doc.height as i32
    }

    /// The display copy, converted now if it was skipped.
    pub(super) fn take_srgb(&mut self, doc: &Document) -> PixelBuffer {
        self.srgb
            .take()
            .unwrap_or_else(|| display_copy(doc, &self.raw))
    }
}

/// The straight-sRGB display copy of a composited buffer.
fn display_copy(doc: &Document, raw: &PixelBuffer) -> PixelBuffer {
    #[cfg(test)]
    DISPLAY_COPIES.set(DISPLAY_COPIES.get() + 1);
    pictura_codec::display_to_srgb(doc, raw).into_owned()
}

#[cfg(test)]
std::thread_local! {
    /// Display copies made on this thread, for the lazy-copy test.
    pub(super) static DISPLAY_COPIES: std::cell::Cell<u64> = const { std::cell::Cell::new(0) };
}

/// Composite each rectangle of `doc` without touching the view's composite
/// cache. `None` entries are empty clamps. The document is cloned so the
/// renderer can borrow it mutably; the clone shares its planes.
pub(super) fn composite_regions(
    doc: &Document,
    rects: &[PsdRect],
    gpu_compute: bool,
) -> Vec<RegionComposite> {
    let mut clone = doc.clone();
    let mut cache = pictura_render::DocumentComposite::new(&mut clone);
    let t = Instant::now();
    let refreshed = cache.render(
        pictura_render::CompositeScope::Regions(rects.to_vec()),
        gpu_compute,
    );
    paint_timing::record("rr_composite_region", t.elapsed());
    let t = Instant::now();
    let out = refreshed
        .into_iter()
        .filter_map(|refreshed| {
            let (w, h) = (refreshed.buffer.width, refreshed.buffer.height);
            if w == 0 || h == 0 {
                return None;
            }
            let large = u64::from(w) * u64::from(h) > super::tiles::SYNC_PIXELS;
            let whole = (w, h) == (doc.width, doc.height);
            let srgb = (!(whole && large)).then(|| display_copy(doc, &refreshed.buffer));
            Some(RegionComposite {
                x0: refreshed.rect.left,
                y0: refreshed.rect.top,
                clipped: refreshed.rect,
                raw: refreshed.buffer,
                srgb,
            })
        })
        .collect();
    paint_timing::record("rr_buffer_to_srgb", t.elapsed());
    out
}

/// The `w × h` region of planar `buffer` at `(x0, y0)`, every channel kept.
/// The caller clamps the region to the buffer.
pub(super) fn crop_planar(buffer: &PixelBuffer, x0: i32, y0: i32, w: u32, h: u32) -> PixelBuffer {
    let (fw, plane) = (buffer.width as usize, buffer.pixel_count());
    let (x0, y0, w, h) = (x0 as usize, y0 as usize, w as usize, h as usize);
    let fh = plane.checked_div(fw).unwrap_or(0);
    let mut data = Vec::with_capacity(w * h * buffer.channels as usize);
    for c in 0..buffer.channels as usize {
        for y in y0..y0 + h {
            // Read the region of the stacked row, not the whole plane: a
            // tiled composite plane must not be materialized just to crop.
            let row = c * fh + y;
            if y >= fh || x0 + w > fw || (row + 1) * fw > buffer.data.len() {
                continue;
            }
            let at = data.len();
            data.resize(at + w, 0);
            buffer
                .data
                .read_rect_into(x0..x0 + w, row..row + 1, fw, &mut data[at..]);
        }
    }
    PixelBuffer {
        width: w as u32,
        height: h as u32,
        channels: buffer.channels,
        data: data.into(),
    }
}
/// The mask a new fill or adjustment layer receives when the matching default
/// is enabled: the active selection when there is one, else a white
/// document-sized reveal-all mask.
pub(super) fn default_layer_mask(
    doc: &Document,
    selection: Option<pictura_core::Coverage>,
) -> LayerMask {
    selection
        .map(|coverage| LayerMask {
            rect: PsdRect {
                top: 0,
                left: 0,
                bottom: doc.height as i32,
                right: doc.width as i32,
            },
            default_color: 0,
            data: Some(
                coverage
                    .plane_within(PsdRect {
                        top: 0,
                        left: 0,
                        bottom: doc.height as i32,
                        right: doc.width as i32,
                    })
                    .expect("valid document coverage"),
            ),
            ..Default::default()
        })
        .unwrap_or_else(|| LayerMask {
            rect: PsdRect {
                top: 0,
                left: 0,
                bottom: doc.height as i32,
                right: doc.width as i32,
            },
            default_color: 255,
            disabled: false,
            data: Some(vec![255u8; doc.width as usize * doc.height as usize].into()),
            // Bit 0 is `MASK_FLAG_UNLINKED`; the remaining `Default` flags (0)
            // leave a new mask linked, matching `add_layer_mask`.
            ..Default::default()
        })
}

/// A document-sized selection plane cropped to `rect` in mask-local coordinates
/// (row-major over the rectangle); pixels outside the document are unselected.
pub(super) fn crop_selection(data: &[u8], doc_w: u32, doc_h: u32, rect: PsdRect) -> Vec<u8> {
    crop_rows(doc_w, doc_h, rect, |y, xs, out| {
        let src = y * doc_w as usize;
        out.copy_from_slice(&data[src + xs.start..src + xs.end]);
    })
}

/// A `rect`-sized crop of a `doc_w × doc_h` coverage whose document row `y`,
/// columns `xs`, `read` copies; zero outside the document.
fn crop_rows(
    doc_w: u32,
    doc_h: u32,
    rect: PsdRect,
    read: impl Fn(usize, std::ops::Range<usize>, &mut [u8]),
) -> Vec<u8> {
    let (w, h) = (rect.width().max(0) as usize, rect.height().max(0) as usize);
    let mut out = vec![0u8; w * h];
    if w == 0 || h == 0 {
        return out;
    }
    let x0 = rect.left.max(0);
    let x1 = rect.right.min(doc_w as i32);
    if x1 <= x0 {
        return out;
    }
    let (col0, cols) = ((x0 - rect.left) as usize, (x1 - x0) as usize);
    for y in 0..h {
        let dy = rect.top + y as i32;
        if dy < 0 || dy >= doc_h as i32 {
            continue;
        }
        let dst = y * w + col0;
        read(
            dy as usize,
            x0 as usize..x1 as usize,
            &mut out[dst..dst + cols],
        );
    }
    out
}
/// The buffer a wand samples: the composited layer stack when present,
/// otherwise the embedded PSD composite.
pub(super) fn current_buffer(doc: &Document, gpu_compute: bool) -> PixelBuffer {
    current_buffer_with_blend_time(doc, gpu_compute).0
}

pub(super) fn current_buffer_with_blend_time(
    doc: &Document,
    gpu_compute: bool,
) -> (PixelBuffer, Option<u64>) {
    if doc.layers.is_empty() {
        (doc.composite.buffer().clone(), None)
    } else {
        let (buffer, _, blend_ns) = pictura_render::composite_with_blend_time(
            pictura_render::CompositeRequest::whole(doc, gpu_compute),
        );
        (buffer, blend_ns)
    }
}
/// Convert the document to a packed RGBA `QImage`.
pub(super) fn document_to_image(doc: &Document, gpu_compute: bool) -> QImage {
    let buffer = current_buffer(doc, gpu_compute);
    buffer_to_image(&buffer_to_srgb(doc, &buffer))
}
/// The 4-byte PSD blend key as a `String` (e.g. `"mul "`).
pub(super) fn blend_key(mode: BlendMode) -> String {
    String::from_utf8_lossy(&mode.to_psd_key()).into_owned()
}
/// Convert a pixel layer's planar channels to an RGBA `QImage`, or `None` for an
/// empty rect, a missing/wrong-sized color channel, or an alpha mismatch.
pub(super) fn layer_image(layer: &Layer) -> Option<QImage> {
    layer_image_within(layer, layer.rect)
}
/// [`layer_image`] of the part of the layer inside `rect` (document pixels,
/// clipped to the layer's rect), so a canvas-sized layer around a small mark
/// costs the mark (#1207).
pub(super) fn layer_image_within(layer: &Layer, rect: PsdRect) -> Option<QImage> {
    layer_buffer_within(layer, rect).map(|buffer| buffer_to_image(&buffer))
}
/// A pixel layer's planar channels as a gray+alpha (2) or RGBA (4) buffer, with
/// [`layer_image`]'s refusals.
pub(super) fn layer_buffer(layer: &Layer) -> Option<PixelBuffer> {
    layer_buffer_within(layer, layer.rect)
}
/// [`layer_buffer`] of the part of the layer inside `rect`. The planes are read
/// row by row: reading a banded plane whole would materialize and keep a copy
/// of it until its next write (#1207).
pub(super) fn layer_buffer_within(layer: &Layer, rect: PsdRect) -> Option<PixelBuffer> {
    let own = layer.rect;
    let rect = rect.intersect(own)?;
    let (lw, lh) = (own.width() as usize, own.height() as usize);
    let (width, height) = (rect.width() as usize, rect.height() as usize);
    let (x0, y0) = (
        (rect.left - own.left) as usize,
        (rect.top - own.top) as usize,
    );
    let full = lw * lh;
    let plane = width * height;
    let channel = |id: i16| {
        layer
            .channels()
            .iter()
            .find(|c| c.id == id)
            .map(|c| &c.data)
    };
    let job = pictura_core::job::current();
    let copy = |src: &pictura_core::Plane<u8>, dst: &mut [u8]| {
        for (y, row) in dst.chunks_exact_mut(width).enumerate() {
            let start = (y0 + y) * lw + x0;
            for (i, dst) in row.chunks_mut(4096).enumerate() {
                if job.as_ref().is_some_and(|job| job.cancelled()) {
                    return None;
                }
                src.read_into(start + i * 4096, dst);
            }
        }
        Some(())
    };

    let alpha = channel(-1);
    if alpha.is_some_and(|a| a.len() != full) {
        return None;
    }
    let colour: Vec<&pictura_core::Plane<u8>> = if channel(1).is_none() && channel(2).is_none() {
        vec![channel(0)?]
    } else {
        vec![channel(0)?, channel(1)?, channel(2)?]
    };
    if colour.iter().any(|c| c.len() != full) {
        return None;
    }
    let channels = colour.len() + 1;
    let len = plane.checked_mul(channels)?;
    let mut data = if job.is_none() {
        vec![0u8; len]
    } else {
        let mut data = Vec::new();
        data.try_reserve_exact(len).ok()?;
        while data.len() < len {
            if job.as_ref().is_some_and(|job| job.cancelled()) {
                return None;
            }
            data.resize(data.len().saturating_add(4096).min(len), 0);
        }
        data
    };
    for (k, src) in colour.iter().enumerate() {
        copy(src, &mut data[k * plane..(k + 1) * plane])?;
    }
    let last = &mut data[colour.len() * plane..];
    match alpha {
        Some(a) => copy(a, last)?,
        None => {
            for chunk in last.chunks_mut(4096) {
                if job.as_ref().is_some_and(|job| job.cancelled()) {
                    return None;
                }
                chunk.fill(255);
            }
        }
    }
    Some(PixelBuffer {
        width: width as u32,
        height: height as u32,
        channels: channels as u8,
        data: data.into(),
    })
}
/// Downsample a pixel layer's planar channels straight into a `size`-bounded
/// RGBA `QImage` (long edge `size`, aspect kept), without first materializing a
/// full-resolution RGBA image. Nearest-neighbour: cost is O(target), not
/// O(layer pixels). Returns `None` for the same empty/invalid layers as
/// [`layer_image`].
pub(super) fn layer_thumbnail_image(layer: &Layer, size: u32) -> Option<QImage> {
    let width = layer.rect.width();
    let height = layer.rect.height();
    if width <= 0 || height <= 0 {
        return None;
    }
    let (width, height) = (width as u32, height as u32);
    let (tw, th) = if width >= height {
        (
            size,
            ((height as u64 * size as u64) / width as u64).max(1) as u32,
        )
    } else {
        (
            ((width as u64 * size as u64) / height as u64).max(1) as u32,
            size,
        )
    };

    if layer.smart_object().is_some() && !layer.channels().iter().any(|c| c.id == 0) {
        return thumbnail_pixels(layer, tw, th, (0, 0, i64::from(tw), i64::from(th)));
    }
    let plane = (width * height) as usize;
    let channel = |id: i16| {
        layer
            .channels()
            .iter()
            .find(|c| c.id == id)
            .map(|c| &c.data)
    };

    let gray = channel(1).is_none() && channel(2).is_none();
    let c0 = channel(0)?;
    if c0.len() != plane {
        return None;
    }
    let (c1, c2) = if gray {
        (c0, c0)
    } else {
        let (c1, c2) = (channel(1)?, channel(2)?);
        if c1.len() != plane || c2.len() != plane {
            return None;
        }
        (c1, c2)
    };
    let alpha = match channel(-1) {
        Some(a) if a.len() == plane => Some(a),
        Some(_) => return None,
        None => None,
    };

    let mut rgba = vec![0u8; (tw * th * 4) as usize];
    for ty in 0..th {
        let sy = ty as usize * height as usize / th as usize;
        for tx in 0..tw {
            let sx = tx as usize * width as usize / tw as usize;
            let si = sy * width as usize + sx;
            let o = ((ty * tw + tx) * 4) as usize;
            rgba[o] = c0.sample(si)?;
            rgba[o + 1] = c1.sample(si)?;
            rgba[o + 2] = c2.sample(si)?;
            rgba[o + 3] = match alpha {
                Some(a) => a.sample(si)?,
                None => 255,
            };
        }
    }
    Some(rgba_image(rgba, tw as i32, th as i32))
}
/// Sample a pixel layer's RGBA at layer-local `(x, y)`, or `None` when the
/// layer's channels are absent/misshaped or the coordinate is out of bounds.
pub(super) fn layer_pixel(layer: &Layer, x: u32, y: u32) -> Option<[u8; 4]> {
    let width = layer.rect.width();
    let height = layer.rect.height();
    if width <= 0 || height <= 0 {
        return None;
    }
    let (width, height) = (width as u32, height as u32);
    if x >= width || y >= height {
        return None;
    }
    let plane = (width * height) as usize;
    let at = (y * width + x) as usize;
    let channel = |id: i16| {
        layer
            .channels()
            .iter()
            .find(|c| c.id == id)
            .map(|c| &c.data)
    };
    let c0 = channel(0)?;
    if c0.len() != plane {
        return None;
    }
    let (r, g, b) = if channel(1).is_none() && channel(2).is_none() {
        let v = c0.sample(at)?;
        (v, v, v)
    } else {
        let (c1, c2) = (channel(1)?, channel(2)?);
        if c1.len() != plane || c2.len() != plane {
            return None;
        }
        (c0.sample(at)?, c1.sample(at)?, c2.sample(at)?)
    };
    let a = match channel(-1) {
        Some(a) if a.len() == plane => a.sample(at)?,
        Some(_) => return None,
        None => 255,
    };
    Some([r, g, b, a])
}

/// True when `path` is inside the isolation scope: the path equals a set
/// member or is a descendant of one. `None` means no isolation, so every path
/// is in.
fn in_isolation(isolation: Option<&[String]>, path: &str) -> bool {
    isolation.is_none_or(|set| {
        set.iter()
            .any(|m| path == m || path.strip_prefix(m).is_some_and(|r| r.starts_with('/')))
    })
}

/// Collect the panel paths of every Auto-Select hit at `(x, y)`, topmost
/// first. A hit is a visible, non-zero-opacity, non-adjustment pixel layer
/// whose rect covers the point and whose own channel alpha there is non-zero,
/// scoped to `isolation`. Stops after `limit` hits (`0` = all).
///
/// ponytail: layer masks, clipping, effects, and live type/shape rendering are
/// ignored; the layer's own channel alpha decides.
fn collect_hits(
    layers: &[Layer],
    prefix: &str,
    x: i32,
    y: i32,
    isolation: Option<&[String]>,
    limit: usize,
    out: &mut Vec<String>,
) {
    for (i, layer) in layers.iter().enumerate().rev() {
        if limit != 0 && out.len() >= limit {
            return;
        }
        if !layer.visible || layer.opacity == 0 {
            continue;
        }
        let path = if prefix.is_empty() {
            i.to_string()
        } else {
            format!("{prefix}/{i}")
        };
        if layer.is_group() {
            collect_hits(layer.children(), &path, x, y, isolation, limit, out);
            continue;
        }
        if layer.has_adjustment_content() {
            continue;
        }
        let lx = x - layer.rect.left;
        let ly = y - layer.rect.top;
        if lx < 0 || ly < 0 {
            continue;
        }
        if in_isolation(isolation, &path)
            && layer_pixel(layer, lx as u32, ly as u32).is_some_and(|px| px[3] > 0)
        {
            out.push(path);
        }
    }
}

/// The panel path of the topmost visible pixel layer covering document
/// `(x, y)`, or `None`. `group` resolves a nested hit to its top-level
/// ancestor. When `isolation` is `Some`, only a layer in the set (or a
/// descendant of one) is a hit, so the Layers panel's Selected filter scopes
/// Auto-Select.
pub(super) fn auto_select_path(
    doc: &Document,
    x: i32,
    y: i32,
    group: bool,
    isolation: Option<&[String]>,
) -> Option<String> {
    let mut hits = Vec::new();
    collect_hits(&doc.layers, "", x, y, isolation, 1, &mut hits);
    let hit = hits.into_iter().next()?;
    if !group {
        return Some(hit);
    }
    // Group mode resolves to a group. With no isolation that is the top-level
    // ancestor; with isolation it is the shortest ancestor-or-self that is in
    // the set, so the pick never escapes the isolated set (a child-only set
    // keeps the child rather than its unisolated parent).
    if let Some(set) = isolation {
        for (i, _) in hit.match_indices('/') {
            let prefix = &hit[..i];
            if set.iter().any(|m| m == prefix) {
                return Some(prefix.to_string());
            }
        }
        return Some(hit);
    }
    Some(hit.split('/').next().unwrap_or(&hit).to_string())
}

/// Every layer path the Auto-Select hit test considers a hit at `(x, y)`,
/// topmost first. The same rules as [`auto_select_path`] without group
/// resolution; used by the Move tool's canvas context menu to list the layers
/// under the pointer.
pub(super) fn layers_under_point(
    doc: &Document,
    x: i32,
    y: i32,
    isolation: Option<&[String]>,
) -> Vec<String> {
    let mut out = Vec::new();
    collect_hits(&doc.layers, "", x, y, isolation, 0, &mut out);
    out
}

/// The `size`-bounded extent (long edge `size`, short edge proportional) that
/// preserves `width`:`height` and is never more extreme than 3:1: round the
/// proportional short edge, then raise it if it is below one third of the long
/// edge, matching the delegate's `letterboxedThumb`.
pub(super) fn aspect_thumbnail_extent(width: u32, height: u32, size: u32) -> (u32, u32) {
    let short =
        |edge: u32, long: u32| ((edge as f64 * size as f64 / long as f64).round() as u32).max(1);
    let (tw, th) = if width >= height {
        (size, short(height, width))
    } else {
        (short(width, height), size)
    };
    if tw > th.saturating_mul(3) {
        (tw, tw.div_ceil(3))
    } else if th > tw.saturating_mul(3) {
        (th.div_ceil(3), th)
    } else {
        (tw, th)
    }
}
/// Panel Options "Entire Document": render a pixel layer over the document's
/// aspect ratio, placing its pixels at their document position (`rect.left/top`)
/// scaled into the document-sized thumbnail, so a small layer appears small in
/// its document context and a full-width layer leaves no transparent strip.
pub(super) fn layer_thumbnail_positioned(
    layer: &Layer,
    doc_width: u32,
    doc_height: u32,
    size: u32,
) -> Option<QImage> {
    if doc_width == 0 || doc_height == 0 || size == 0 {
        return None;
    }
    let width = layer.rect.width();
    let height = layer.rect.height();
    if width <= 0 || height <= 0 {
        return None;
    }
    let (tw, th) = aspect_thumbnail_extent(doc_width, doc_height, size);
    let scale_x = tw as f64 / doc_width as f64;
    let scale_y = th as f64 / doc_height as f64;
    let dest_left = (layer.rect.left as f64 * scale_x).round() as i64;
    let dest_top = (layer.rect.top as f64 * scale_y).round() as i64;
    let dest_w = ((width as f64 * scale_x).round() as i64).max(1);
    let dest_h = ((height as f64 * scale_y).round() as i64).max(1);
    thumbnail_pixels(layer, tw, th, (dest_left, dest_top, dest_w, dest_h))
}

fn thumbnail_pixels(
    layer: &Layer,
    tw: u32,
    th: u32,
    destination: (i64, i64, i64, i64),
) -> Option<QImage> {
    let (dest_left, dest_top, dest_w, dest_h) = destination;
    let source = if layer.smart_object().is_some() && !layer.channels().iter().any(|c| c.id == 0) {
        Some(pictura_render::smart_object_thumbnail_source(
            layer,
            dest_w.min(i64::from(tw)) as i32,
            dest_h.min(i64::from(th)) as i32,
        )?)
    } else {
        None
    };
    let (src_w, src_h) = source.as_ref().map_or_else(
        || (layer.rect.width() as u32, layer.rect.height() as u32),
        |buffer| (buffer.width, buffer.height),
    );
    if src_w == 0 || src_h == 0 {
        return None;
    }

    let mut rgba = vec![0u8; (tw as u64 * th as u64 * 4) as usize];
    for py in 0..th as i64 {
        for px in 0..tw as i64 {
            if px < dest_left
                || py < dest_top
                || px >= dest_left + dest_w
                || py >= dest_top + dest_h
            {
                continue;
            }
            let sx = (((px - dest_left) as u64 * src_w as u64) / dest_w as u64)
                .min(src_w as u64 - 1) as u32;
            let sy = (((py - dest_top) as u64 * src_h as u64) / dest_h as u64).min(src_h as u64 - 1)
                as u32;
            let [r, g, b, a] = if let Some(buffer) = &source {
                let [a, r, g, b] = sample_planar_argb(buffer, sx as i32, sy as i32).to_be_bytes();
                [r, g, b, a]
            } else if let Some(pixel) = layer_pixel(layer, sx, sy) {
                pixel
            } else {
                continue;
            };
            let o = ((py as u32 * tw + px as u32) * 4) as usize;
            rgba[o..o + 4].copy_from_slice(&[r, g, b, a]);
        }
    }
    Some(rgba_image(rgba, tw as i32, th as i32))
}
/// A fill layer's square (1:1) content preview: a flat swatch for a solid fill,
/// a scaled ramp for a gradient, or a scaled pattern tile. `None` for an
/// adjustment or an undecodable block. The panel draws a fill row's preview in a
/// 1:1 card (#982), so the preview is rendered square rather than at the
/// document aspect, which would squash a ramp or tile into the card.
pub(super) fn fill_thumbnail_image(
    layer: &Layer,
    doc: &Document,
    size: u32,
    patterns: &[pictura_codec::PatternPixels],
) -> Option<QImage> {
    if size == 0 || doc.width == 0 || doc.height == 0 {
        return None;
    }
    let adjustment = layer.fill_content()?;
    let rect = if layer.rect.width() > 0 && layer.rect.height() > 0 {
        layer.rect
    } else {
        PsdRect {
            top: 0,
            left: 0,
            bottom: doc.height as i32,
            right: doc.width as i32,
        }
    };
    let (tw, th) = (size, size);
    let rgba: Vec<u8> = match adjustment {
        pictura_core::FillContent::Solid([r, g, b, a]) => {
            let mut out = Vec::with_capacity((tw * th * 4) as usize);
            for _ in 0..(tw * th) {
                out.extend_from_slice(&[*r, *g, *b, *a]);
            }
            out
        }
        pictura_core::FillContent::Gradient(params) => {
            pictura_render::gradient_rgba(tw as i32, th as i32, params)
                .into_iter()
                .flatten()
                .collect()
        }
        pictura_core::FillContent::Pattern(params) => {
            pictura_render::pattern_preview_rgba(patterns, params, rect, tw, th)
                .into_iter()
                .flatten()
                .collect()
        }
    };
    Some(rgba_image(rgba, tw as i32, th as i32))
}

/// The `0xAARRGGBB` value of a planar buffer pixel, or 0 out of bounds.
///
/// Mirrors [`buffer_to_image`]'s plane rules: 1 plane is opaque grey, 2 is grey
/// plus alpha, 3 is opaque RGB, 4 is RGBA.
pub(super) fn sample_planar_argb(buffer: &PixelBuffer, x: i32, y: i32) -> u32 {
    if x < 0 || y < 0 || x >= buffer.width as i32 || y >= buffer.height as i32 {
        return 0;
    }
    let plane = buffer.width as usize * buffer.height as usize;
    let i = y as usize * buffer.width as usize + x as usize;
    // One sample read from its band: indexing the plane would materialize a whole
    // diverged composite for a single pixel, seconds on a very large document.
    let at = |i: usize| buffer.data.sample(i).unwrap_or(0);
    let (r, g, b, a) = match buffer.channels {
        0 => return 0,
        1 => {
            let v = at(i);
            (v, v, v, 255)
        }
        2 => {
            let v = at(i);
            (v, v, v, at(plane + i))
        }
        channels if channels >= 4 => (at(i), at(plane + i), at(2 * plane + i), at(3 * plane + i)),
        _ => (at(i), at(plane + i), at(2 * plane + i), 255),
    };
    ((a as u32) << 24) | ((r as u32) << 16) | ((g as u32) << 8) | (b as u32)
}

/// Average the `size`×`size` box centred on `(x, y)` from the eyedropper
/// `scope`: 0 Current Layer, 1 Current & Below, 2 All Layers, 3 All Layers No
/// Adjustments, 4 Current & Below No Adjustments. `0` when nothing is sampled.
pub(super) fn sample_argb_scoped(
    doc: &Document,
    path: &str,
    x: i32,
    y: i32,
    size: i32,
    scope: i32,
) -> u32 {
    let Some(image) = eyedropper_surface(doc, path, scope) else {
        return 0;
    };
    let radius = (size.clamp(1, 101) - 1) / 2;
    let (mut r, mut g, mut b, mut a, mut n) = (0u32, 0u32, 0u32, 0u32, 0u32);
    for sy in (y - radius).max(0)..=(y + radius).min(image.height - 1) {
        for sx in (x - radius).max(0)..=(x + radius).min(image.width - 1) {
            let p = image.data[(sy * image.width + sx) as usize];
            r += p[0] as u32;
            g += p[1] as u32;
            b += p[2] as u32;
            a += p[3] as u32;
            n += 1;
        }
    }
    if n == 0 {
        return 0;
    }
    ((a / n) << 24) | ((r / n) << 16) | ((g / n) << 8) | (b / n)
}

// The sampling surface for one scope; `None` when the scope cannot be read
// (no such layer, or a group/adjustment for Current Layer).
fn eyedropper_surface(
    doc: &Document,
    path: &str,
    scope: i32,
) -> Option<pictura_paint::healing::RgbaImage> {
    match scope {
        0 => layer_surface(doc, path),
        4 => {
            let mut scope_doc = doc.clone();
            truncate_above(&mut scope_doc.layers, &parse_layer_path(path)?);
            strip_adjustments(&mut scope_doc.layers);
            Some(surface_from_composite(&pictura_render::composite_rgba(
                &scope_doc,
            )))
        }
        _ => {
            let sampling = if scope == 1 {
                CloneSampling::CurrentAndBelow
            } else {
                CloneSampling::AllLayers
            };
            let scope_doc = sample_scope(doc, path, sampling, scope == 3)?;
            Some(surface_from_composite(&pictura_render::composite_rgba(
                &scope_doc,
            )))
        }
    }
}

fn parse_layer_path(path: &str) -> Option<Vec<usize>> {
    if path.is_empty() {
        return None;
    }
    path.split('/').map(|s| s.parse::<usize>().ok()).collect()
}

fn truncate_above(layers: &mut pictura_core::LayerStack, path: &[usize]) {
    fn walk(layers: &mut pictura_core::LayerStack, parent: &mut Vec<usize>, path: &[usize]) {
        let Some((&index, rest)) = path.split_first() else {
            return;
        };
        layers.truncate(parent, index + 1);
        if rest.is_empty() {
            return;
        }
        parent.push(index);
        walk(layers, parent, rest);
        parent.pop();
    }
    walk(layers, &mut Vec::new(), path);
}

fn strip_adjustments(layers: &mut pictura_core::LayerStack) {
    layers.retain_tree(&[], &mut |layer| !layer.has_adjustment_content());
}

/// Pixels `start .. start + out.len()` of a planar 8-bit buffer (1 = gray,
/// 2 = gray+alpha, 3 = RGB, 4 = RGBA) as straight RGBA, read channel by
/// channel in place so a tiled plane is never materialized. Gray replicates
/// across RGB; RGB gets opaque alpha.
fn rgba_run(buffer: &PixelBuffer, start: usize, out: &mut [[u8; 4]]) {
    let plane = buffer.pixel_count();
    let channels = buffer.channels as usize;
    let n = out.len();
    let read = |c: usize| {
        let mut run = vec![0u8; n];
        buffer.data.read_into(c * plane + start, &mut run);
        run
    };
    let (r, g, b, a) = match channels {
        0 | 1 => {
            let v = read(0);
            (v.clone(), v.clone(), v, vec![255; n])
        }
        2 => {
            let v = read(0);
            (v.clone(), v.clone(), v, read(1))
        }
        3 => (read(0), read(1), read(2), vec![255; n]),
        _ => (read(0), read(1), read(2), read(3)),
    };
    for (k, px) in out.iter_mut().enumerate() {
        *px = [r[k], g[k], b[k], a[k]];
    }
}

/// Pixels per run of the RGBA conversions.
const RGBA_RUN: usize = 1 << 16;

/// Convert a planar 8-bit buffer (1 = gray, 2 = gray+alpha, 3 = RGB, 4 = RGBA)
/// to interleaved RGBA8888. Gray replicates across RGB; RGB gets opaque alpha.
pub(super) fn buffer_to_rgba_bytes(buffer: &PixelBuffer) -> Vec<u8> {
    let plane = buffer.pixel_count();
    let mut rgba = vec![0u8; plane * 4];
    for (run, out) in rgba.chunks_mut(RGBA_RUN * 4).enumerate() {
        rgba_run(buffer, run * RGBA_RUN, out.as_chunks_mut::<4>().0);
    }
    rgba
}
pub(super) fn write_job_rgba_bytes(buffer: &PixelBuffer, rgba: &mut [u8]) -> Option<()> {
    let len = buffer.pixel_count().checked_mul(4)?;
    if rgba.len() != len {
        return None;
    }
    let job = pictura_core::job::current();
    const PIXELS_PER_CHUNK: usize = 4096;
    for (run, out) in rgba.chunks_mut(PIXELS_PER_CHUNK * 4).enumerate() {
        if job.as_ref().is_some_and(|job| job.cancelled()) {
            return None;
        }
        rgba_run(buffer, run * PIXELS_PER_CHUNK, out.as_chunks_mut::<4>().0);
        if let Some(job) = &job {
            pictura_core::job::profile::checkpoint(job, "vp-layer-source", (run + 1) as u64);
        }
    }
    Some(())
}

/// Convert a planar 8-bit buffer to an `RGBA8888` `QImage`.
pub(super) fn buffer_to_image(buffer: &PixelBuffer) -> QImage {
    let width = buffer.width as i32;
    let height = buffer.height as i32;
    let rgba = buffer_to_rgba_bytes(buffer);

    // SAFETY: `rgba` is exactly width*height RGBA8888 bytes, tightly packed.
    unsafe { QImage::from_raw_bytes(rgba, width, height, QImageFormat::Format_RGBA8888) }
}
/// Wrap packed RGBA8888 bytes as a `QImage`.
pub(super) fn rgba_image(rgba: Vec<u8>, width: i32, height: i32) -> QImage {
    // SAFETY: `rgba` is exactly width*height RGBA8888 bytes.
    unsafe { QImage::from_raw_bytes(rgba, width, height, QImageFormat::Format_RGBA8888) }
}
/// Premultiply one straight-alpha sample: `round(c * a / 255)`.
fn premul(c: u8, a: u8) -> u8 {
    ((c as u32 * a as u32 + 127) / 255) as u8
}
/// Convert a planar 8-bit buffer to interleaved premultiplied RGBA8888 for
/// display. Qt then paints it without a per-frame conversion and averages
/// transparent edges correctly. [`buffer_to_rgba_bytes`] stays straight alpha
/// for the export encoder.
pub(super) fn display_rgba_bytes(buffer: &PixelBuffer) -> Vec<u8> {
    use rayon::prelude::*;
    let plane = buffer.pixel_count();
    let mut rgba = vec![0u8; plane * 4];
    // A full-document frame is hundreds of megabytes on a large image; spread
    // it over every core in runs of pixels.
    rgba.par_chunks_mut(RGBA_RUN * 4)
        .enumerate()
        .for_each(|(run, out)| {
            let px = out.as_chunks_mut::<4>().0;
            rgba_run(buffer, run * RGBA_RUN, px);
            for p in px.iter_mut() {
                let [r, g, b, a] = *p;
                *p = [premul(r, a), premul(g, a), premul(b, a), a];
            }
        });
    rgba
}
/// Convert a planar 8-bit buffer to a premultiplied `RGBA8888` `QImage`.
pub(super) fn premultiplied_display_image(buffer: &PixelBuffer) -> QImage {
    let width = buffer.width as i32;
    let height = buffer.height as i32;
    let rgba = display_rgba_bytes(buffer);
    // SAFETY: `rgba` is exactly width*height premultiplied RGBA8888 bytes.
    unsafe {
        QImage::from_raw_bytes(
            rgba,
            width,
            height,
            QImageFormat::Format_RGBA8888_Premultiplied,
        )
    }
}
/// Wrap premultiplied interleaved RGBA bytes as a `QImage`.
pub(super) fn level_display_image_data(data: Vec<u8>, width: i32, height: i32) -> QImage {
    // SAFETY: the caller supplies exactly width*height premultiplied RGBA8888 bytes.
    unsafe {
        QImage::from_raw_bytes(
            data,
            width,
            height,
            QImageFormat::Format_RGBA8888_Premultiplied,
        )
    }
}
/// Wrap an already-premultiplied interleaved RGBA pyramid level as a `QImage`.
pub(super) fn level_display_image(level: &PyramidLevel) -> QImage {
    level_display_image_data(
        level.data().to_vec(),
        level.width() as i32,
        level.height() as i32,
    )
}
/// A borrowed 4-plane view of `buffer`, or `None` unless it is exactly RGBA:
/// the whole-rebuild reference the display tests compare tiles with.
#[cfg(test)]
pub(super) fn planes_of(buffer: &PixelBuffer) -> Option<pictura_render::Planes<'_>> {
    if buffer.channels != 4 {
        return None;
    }
    pictura_render::Planes::planar(buffer.width, buffer.height, &buffer.data)
}
/// Expand an owned rendered buffer to a 4-plane RGBA frame, taking it over
/// without a copy when it is already RGBA.
pub(super) fn into_rgba_frame(rendered: PixelBuffer) -> PixelBuffer {
    if rendered.channels == 4 {
        rendered
    } else {
        pictura_render::rgba_frame(&rendered)
    }
}
/// Deterministic gradient so the window always has something to show.
pub(super) fn test_image() -> QImage {
    let (width, height) = (512i32, 512i32);
    let mut rgba = vec![0u8; (width * height * 4) as usize];
    for y in 0..height {
        for x in 0..width {
            let o = ((y * width + x) * 4) as usize;
            rgba[o] = (x * 255 / width) as u8;
            rgba[o + 1] = (y * 255 / height) as u8;
            rgba[o + 2] = ((x ^ y) & 0xff) as u8;
            rgba[o + 3] = 255;
        }
    }

    rgba_image(rgba, width, height)
}

#[cfg(test)]
mod tests {
    use super::crop_selection;
    use pictura_core::PsdRect;

    #[test]
    fn crop_selection_maps_an_offset_rect() {
        let data = [0u8, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11];
        let rect = PsdRect {
            top: 1,
            left: 1,
            bottom: 3,
            right: 3,
        };
        assert_eq!(crop_selection(&data, 4, 3, rect), vec![5, 6, 9, 10]);
    }

    #[test]
    fn crop_selection_zeroes_pixels_outside_the_document() {
        let data = [0u8, 1, 2, 3, 4, 5, 6, 7, 8];
        let rect = PsdRect {
            top: 2,
            left: 2,
            bottom: 4,
            right: 5,
        };
        assert_eq!(crop_selection(&data, 3, 3, rect), vec![8, 0, 0, 0, 0, 0]);
    }
}

#[cfg(test)]
mod bundle_tests {
    use super::super::helpers_masks::mask_thumbnail_positioned;
    use super::*;

    #[test]
    fn white_default_mask_has_a_thumbnail() {
        let doc = Document::new(
            16,
            16,
            pictura_core::ColorMode::Rgb,
            pictura_core::BitDepth::Eight,
        );
        let mask = default_layer_mask(&doc, None);
        assert_eq!(mask.rect.width(), 16);
        assert_eq!(mask.data.as_ref().map(|d| d.len()), Some(256));
        assert!(mask_thumbnail_positioned(&mask, doc.width, doc.height, 24).is_some());
    }

    #[test]
    fn default_masks_are_linked() {
        let doc = Document::new(
            16,
            16,
            pictura_core::ColorMode::Rgb,
            pictura_core::BitDepth::Eight,
        );
        let reveal_all = default_layer_mask(&doc, None);
        assert_eq!(
            reveal_all.flags & pictura_render::MASK_FLAG_UNLINKED,
            0,
            "the reveal-all default is linked"
        );

        let coverage = pictura_core::Coverage::for_canvas(
            &pictura_core::Plane::from(vec![255u8; 16 * 16]),
            16,
            16,
        )
        .expect("canvas coverage");
        let from_selection = default_layer_mask(&doc, Some(coverage));
        assert_eq!(
            from_selection.flags & pictura_render::MASK_FLAG_UNLINKED,
            0,
            "the selection default is linked"
        );
    }

    fn rect(size: i32) -> PsdRect {
        PsdRect {
            top: 0,
            left: 0,
            bottom: size,
            right: size,
        }
    }

    /// A 300×300 RGBA layer and mask whose tiles have diverged, the state an
    /// in-place undo leaves in the live document.
    fn diverged_layer() -> Layer {
        let size = 300usize;
        let channel = |id: i16, seed: u8| {
            let mut data: pictura_core::Plane<u8> = (0..size * size)
                .map(|i| (i as u8).wrapping_mul(seed))
                .collect::<Vec<u8>>()
                .into();
            data.tile(size, size);
            let shared = data.clone();
            data.write_rect_from(0..1, 0..1, size, &[seed]);
            drop(shared);
            pictura_core::Channel { id, data }
        };
        let mut mask = channel(0, 3).data;
        mask.tile(size, size);
        pictura_codec::layer_from_parts(pictura_core::LayerParts {
            rect: rect(size as i32),
            channels: vec![channel(0, 3), channel(1, 5), channel(2, 7), channel(-1, 11)],
            mask: Some(LayerMask {
                rect: rect(size as i32),
                data: Some(mask),
                ..Default::default()
            }),
            ..Default::default()
        })
    }

    fn flattened(layer: &Layer) -> Layer {
        let mut flat = layer.clone();
        for channel in flat.channels_mut() {
            channel.data = channel.data.as_slice().to_vec().into();
        }
        if let Some(data) = flat.mask.as_mut().and_then(|m| m.data.as_mut()) {
            *data = data.as_slice().to_vec().into();
        }
        flat
    }

    #[test]
    fn thumbnails_of_a_diverged_layer_materialize_no_plane() {
        let layer = diverged_layer();
        let mask = layer.mask.as_ref().expect("mask");
        pictura_core::reset_materializations();
        assert!(layer_thumbnail_image(&layer, 24).is_some());
        assert!(layer_thumbnail_positioned(&layer, 256, 256, 24).is_some());
        assert!(mask_thumbnail_positioned(mask, 256, 256, 24).is_some());
        assert_eq!(pictura_core::materializations(), 0);
    }

    #[test]
    fn thumbnails_of_a_diverged_layer_match_its_flat_copy() {
        let layer = diverged_layer();
        let flat = flattened(&layer);
        for (x, y) in [(0, 0), (1, 0), (127, 63), (64, 64), (127, 127)] {
            assert_eq!(layer_pixel(&layer, x, y), layer_pixel(&flat, x, y));
        }
        let mut gray = layer.clone();
        gray.channels_mut().retain(|c| c.id == 0);
        let gray_flat = flattened(&gray);
        for (a, b) in [(&layer, &flat), (&gray, &gray_flat)] {
            assert_eq!(layer_thumbnail_image(a, 32), layer_thumbnail_image(b, 32));
            assert_eq!(
                layer_thumbnail_positioned(a, 256, 256, 32),
                layer_thumbnail_positioned(b, 256, 256, 32)
            );
        }
        assert_eq!(
            mask_thumbnail_positioned(layer.mask.as_ref().expect("mask"), 256, 256, 32),
            mask_thumbnail_positioned(flat.mask.as_ref().expect("mask"), 256, 256, 32)
        );
    }
}
