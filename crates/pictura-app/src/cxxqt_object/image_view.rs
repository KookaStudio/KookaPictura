pub(super) mod masks;
use super::helpers::paint_timing;
use super::hit_testing::layer_pixel;
use cxx_qt_lib::{QImage, QImageFormat};
use pictura_codec::buffer_to_srgb;
use pictura_core::{Document, Layer, LayerMask, PixelBuffer, PsdRect};
use pictura_render::planar::{
    buffer_to_rgba_bytes, display_rgba_bytes, layer_buffer_within, sample_planar_argb,
};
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
    use super::masks::mask_thumbnail_positioned;
    use super::{
        default_layer_mask, layer_pixel, layer_thumbnail_image, layer_thumbnail_positioned,
        Document, Layer, LayerMask, PsdRect,
    };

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
