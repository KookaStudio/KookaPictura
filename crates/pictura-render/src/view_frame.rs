//! Qt-free canvas state. A rebuild starts a new tile generation. Only requested
//! levels are materialized, including when a mask is soloed.
use crate::planar::{crop_planar, into_rgba_frame};
use crate::{
    build_keys, mask_coverage_layer, patch_buffer_region, CanvasDamage, DocumentComposite,
    FrameTileSample, PyramidLevel, TilePyramid, TileSource,
};
use pictura_core::{Document, LayerMask, PixelBuffer, PsdRect};
use std::cell::RefCell;
use std::sync::Arc;

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum StrokeKind {
    #[default]
    Idle,
    Layer,
    Mask,
}

#[derive(Clone, Copy, Default)]
pub struct LiveDisplay {
    pub stroke: StrokeKind,
    pub preview: bool,
    pub gpu_stroke: bool,
    pub pending_present: Option<PsdRect>,
}

#[derive(Debug, Default, PartialEq, Eq)]
pub struct RebuildOutcome {
    pub preview: bool,
    pub gpu_stroke: bool,
    pub pending_present: Option<PsdRect>,
    /// A solo source was superseded. Only a missing target ends solo mode.
    pub solo: bool,
    pub missing_solo: bool,
}

pub struct ViewFrame {
    pub cache: RefCell<TilePyramid>,
    pub damage: CanvasDamage,
    pub canvas_revision: u64,
    pub frame_revision: u64,
    stroke: StrokeKind,
    solo: Option<String>,
}

impl Default for ViewFrame {
    fn default() -> Self {
        Self {
            cache: RefCell::new(TilePyramid::new(0, 0, 0)),
            damage: CanvasDamage::default(),
            canvas_revision: 0,
            frame_revision: 0,
            stroke: StrokeKind::Idle,
            solo: None,
        }
    }
}

impl ViewFrame {
    /// Returns true if queued requests now refer to the wrong canvas.
    pub fn fit(&self, doc: Option<&Document>) -> bool {
        let (w, h) = doc.map_or((0, 0), |doc| (doc.width, doc.height));
        let mut cache = self.cache.borrow_mut();
        if cache.fits(w, h) {
            return false;
        }
        *cache = TilePyramid::new(w, h, pictura_core::memory::governor().display_budget());
        true
    }

    pub fn rebuild(
        &mut self,
        doc: Option<&Document>,
        live: LiveDisplay,
        solo: Option<&str>,
    ) -> RebuildOutcome {
        self.fit(doc);
        self.cache.get_mut().invalidate();
        self.damage = CanvasDamage::default();
        self.canvas_changed();
        self.source_changed();
        self.stroke = live.stroke;
        self.solo = solo
            .filter(|path| doc.and_then(|doc| mask_coverage_layer(doc, path)).is_some())
            .map(str::to_owned);
        RebuildOutcome {
            preview: live.preview,
            gpu_stroke: live.gpu_stroke,
            pending_present: live.pending_present,
            solo: solo.is_some(),
            missing_solo: solo.is_some() && self.solo.is_none(),
        }
    }

    /// Synchronously request a whole level from the last rebuild's source.
    /// Interactive views request only the visible subset through the tile queue.
    pub fn level(&mut self, doc: &Document, level: usize) -> Option<PyramidLevel> {
        let cache = self.cache.get_mut();
        if !cache.fits(doc.width, doc.height) || level >= cache.level_count() {
            return None;
        }
        let (w, h) = cache.level_size(level);
        let rect = PsdRect {
            right: w as i32,
            bottom: h as i32,
            ..Default::default()
        };
        let source = if let Some(path) = &self.solo {
            let mask = mask_coverage_layer(doc, path)?;
            let keys = cache.keys_in(TileSource::Mask, level, rect);
            build_keys(cache, &keys, &|r| mask_region_plane(&mask, r));
            TileSource::Mask
        } else {
            let keys = cache.keys_in(TileSource::Composite, level, rect);
            let painting = self.stroke != StrokeKind::Idle;
            build_keys(cache, &keys, &|r| display_region(doc, r, painting));
            TileSource::Composite
        };
        let (pixels, missing) = cache.crop(source, level, rect);
        missing.is_empty().then_some(pixels)
    }

    pub fn take_damage(&mut self, canvas: PsdRect) -> PsdRect {
        self.damage.take(canvas)
    }

    pub fn canvas_changed(&mut self) {
        self.canvas_revision = self.canvas_revision.wrapping_add(1);
    }

    pub fn source_changed(&mut self) {
        self.frame_revision = self.frame_revision.wrapping_add(1);
    }

    pub fn mark_changed(&mut self, rect: PsdRect) {
        self.damage.mark(rect);
        self.canvas_changed();
    }

    /// Return the aligned region the session must composite. For a layered
    /// document without a stored picture we can instead invalidate cold or
    /// oversized tiles and let the next visible request rebuild them.
    pub fn refresh_bounds(
        &mut self,
        clipped: PsdRect,
        authoritative: bool,
        max_pixels: u64,
    ) -> Option<PsdRect> {
        let cache = self.cache.get_mut();
        let aligned = cache.repair_rect(clipped);
        let area = aligned.width() as u64 * aligned.height() as u64;
        if authoritative
            || (area <= max_pixels && cache.any_current_under(TileSource::Composite, aligned))
        {
            return Some(aligned);
        }
        cache.damage_hdr(clipped);
        cache.damage(TileSource::Composite, aligned);
        self.mark_changed(clipped);
        None
    }

    /// The refreshed buffer occupies `bounds`. It can include extra pixels
    /// requested for folding, which must never enlarge the reported change.
    pub fn apply_refreshed_region(
        &mut self,
        doc: &Document,
        stroke: StrokeKind,
        changed: PsdRect,
        bounds: PsdRect,
        region: PixelBuffer,
        sample: Option<&Arc<FrameTileSample>>,
    ) {
        let Some(changed) = changed.intersect(bounds) else {
            return;
        };
        if region.width == 0 || region.height == 0 {
            return;
        }
        self.fit(Some(doc));
        self.stroke = stroke;
        self.mark_changed(changed);
        let cache = self.cache.get_mut();
        cache.damage_hdr(bounds);
        if !cache.any_current_under(TileSource::Composite, bounds) {
            cache.damage(TileSource::Composite, bounds);
            return;
        }
        let aligned = cache.repair_rect(bounds);
        let buffer = if aligned != bounds {
            widen(doc, stroke != StrokeKind::Idle, bounds, region, aligned)
        } else {
            region
        };
        cache.repair_with_sample(TileSource::Composite, aligned, &buffer, sample);
    }

    pub fn invalidate_mask(&mut self, path: Option<&str>) {
        self.solo = path.map(str::to_owned);
        let cache = self.cache.get_mut();
        let (w, h) = cache.size();
        cache.damage(
            TileSource::Mask,
            PsdRect {
                right: w as i32,
                bottom: h as i32,
                ..Default::default()
            },
        );
    }

    pub fn drop_mask(&mut self) {
        self.solo = None;
        self.cache.get_mut().drop_source(TileSource::Mask);
    }

    pub fn repair_mask(&mut self, mask: &LayerMask, clipped: PsdRect, max_pixels: u64) {
        let cache = self.cache.get_mut();
        let aligned = cache.repair_rect(clipped);
        let area = aligned.width().max(0) as u64 * aligned.height().max(0) as u64;
        if !cache.any_current_under(TileSource::Mask, aligned) || area > max_pixels {
            cache.damage(TileSource::Mask, aligned);
            return;
        }
        cache.repair(TileSource::Mask, aligned, &mask_region_plane(mask, aligned));
    }
}

/// Straight-alpha sRGB RGBA, planar, for `rect` of `doc` as the canvas shows
/// it. A document whose stored composite is authoritative crops it (unless a
/// stroke is writing the layers, which the stored composite lags); any other
/// document composites the region.
pub fn display_region(doc: &Document, rect: PsdRect, painting: bool) -> PixelBuffer {
    let stored = !painting && doc.composite_is_authoritative() && DocumentComposite::is_stored(doc);
    let raw = if stored {
        crop_planar(
            doc.composite.buffer(),
            rect.left,
            rect.top,
            rect.width().max(0) as u32,
            rect.height().max(0) as u32,
        )
    } else {
        crate::composite_region(doc, rect)
    };
    into_rgba_frame(pictura_codec::display_to_srgb(doc, &raw).into_owned())
}

/// Fill the border strips required to fold complete reduction blocks.
fn widen(
    doc: &Document,
    painting: bool,
    clipped: PsdRect,
    region: PixelBuffer,
    aligned: PsdRect,
) -> PixelBuffer {
    let mut out = PixelBuffer::new(aligned.width() as u32, aligned.height() as u32, 4);
    patch_buffer_region(
        &mut out,
        &region,
        clipped.left - aligned.left,
        clipped.top - aligned.top,
    );
    let strips = [
        PsdRect {
            bottom: clipped.top,
            ..aligned
        },
        PsdRect {
            top: clipped.bottom,
            ..aligned
        },
        PsdRect {
            top: clipped.top,
            bottom: clipped.bottom,
            right: clipped.left,
            ..aligned
        },
        PsdRect {
            top: clipped.top,
            bottom: clipped.bottom,
            left: clipped.right,
            ..aligned
        },
    ];
    for strip in strips {
        if strip.width() > 0 && strip.height() > 0 {
            let pixels = display_region(doc, strip, painting);
            patch_buffer_region(
                &mut out,
                &pixels,
                strip.left - aligned.left,
                strip.top - aligned.top,
            );
        }
    }
    out
}

/// The mask's stored coverage at a document pixel, for display: `data` in-rect,
/// `default_color` off-rect and for an empty rectangle, `255` for a data-less
/// mask. The enabled/disabled bit is deliberately ignored so the solo plane and
/// the Channels mask thumbnail keep showing the mask's raster even while the mask
/// is switched off (the compositor instead reveals where a disabled mask sits).
pub fn mask_sample(mask: &LayerMask, x: i32, y: i32) -> u8 {
    let Some(data) = mask.data.as_ref() else {
        return 255;
    };
    let mw = i64::from(mask.rect.right) - i64::from(mask.rect.left);
    let mh = i64::from(mask.rect.bottom) - i64::from(mask.rect.top);
    if mw <= 0 || mh <= 0 {
        return mask.default_color;
    }
    let mx = i64::from(x) - i64::from(mask.rect.left);
    let my = i64::from(y) - i64::from(mask.rect.top);
    if mx < 0 || my < 0 || mx >= mw || my >= mh {
        return mask.default_color;
    }
    data.sample(my as usize * mw as usize + mx as usize)
        .unwrap_or(mask.default_color)
}

/// The document-sized grayscale mask plane: each sample replicated across RGB,
/// opaque. The grayscale value is the stored channel, not density/feather
/// (composite-time parameters). A whole-document restore rebuilds this, so it
/// fills one plane per core and touches only the pages it writes.
pub fn mask_display_plane(mask: &LayerMask, width: u32, height: u32) -> PixelBuffer {
    use rayon::prelude::*;
    let mut buffer = PixelBuffer::zeroed(width, height, 4);
    let plane = buffer.pixel_count();
    if plane == 0 {
        return buffer;
    }
    let stride = width as usize;
    buffer
        .data
        .as_mut_slice()
        .par_chunks_mut(plane)
        .enumerate()
        .for_each(|(channel, out)| {
            if channel == 3 {
                out.fill(255);
                return;
            }
            out.par_chunks_mut(stride).enumerate().for_each(|(y, row)| {
                for (x, sample) in row.iter_mut().enumerate() {
                    *sample = mask_sample(mask, x as i32, y as i32);
                }
            });
        });
    buffer
}

/// The opaque grayscale plane over `clipped` only, sized and originated at the
/// rectangle: the level-0 source of the solo mask's display tiles, filled one
/// row per task so a large tile footprint is cheap.
pub fn mask_region_plane(mask: &LayerMask, clipped: PsdRect) -> PixelBuffer {
    use rayon::prelude::*;
    let rw = clipped.width().max(0) as u32;
    let rh = clipped.height().max(0) as u32;
    let mut buffer = PixelBuffer::zeroed(rw, rh, 4);
    let plane = buffer.pixel_count();
    if plane == 0 {
        return buffer;
    }
    let data = buffer.data.as_mut_slice();
    let (gray, rest) = data.split_at_mut(plane);
    gray.par_chunks_mut(rw as usize)
        .enumerate()
        .for_each(|(oy, row)| {
            let y = clipped.top + oy as i32;
            for (ox, sample) in row.iter_mut().enumerate() {
                *sample = mask_sample(mask, clipped.left + ox as i32, y);
            }
        });
    let (green_blue, alpha) = rest.split_at_mut(2 * plane);
    green_blue[..plane].copy_from_slice(gray);
    green_blue[plane..].copy_from_slice(gray);
    alpha.fill(255);
    buffer
}

#[cfg(test)]
#[path = "tests/view_frame.rs"]
mod tests;
