//! Document-space effect passes: build once, replay into any canvas rectangle.
//!
//! A pass carries the same per-pixel blend inputs the uncached effect loop
//! passed to [`crate::composite_rows::blend_parts_row`], so replaying it through
//! the same arithmetic is byte-identical. Alpha is stored unscaled; the layer's
//! opacity is applied at replay time.

use std::sync::Arc;

use pictura_core::{BlendMode, Document, Layer, PixelBuffer, PsdRect};
use rayon::prelude::*;

#[cfg(test)]
use crate::composite::blend_parts;
use crate::composite::{channel_plane, Canvas};

/// The planes are shared, so a pass served from cached blocks (#1952) is a
/// handle, not a copy.
#[derive(Clone)]
pub(crate) enum EffectColor {
    Constant([f32; 3]),
    /// Three planes (R, G, B) over the pass rect.
    PerPixel(Arc<PixelBuffer>),
}

#[derive(Clone)]
pub(crate) struct EffectPass {
    pub(crate) rect: PsdRect,
    pub(crate) mode: BlendMode,
    pub(crate) color: EffectColor,
    pub(crate) alpha: Arc<Vec<f32>>,
}

impl EffectPass {
    pub(crate) fn size(&self) -> usize {
        let color = match &self.color {
            EffectColor::Constant(_) => 0,
            EffectColor::PerPixel(buffer) => buffer.data.len(),
        };
        color + self.alpha.len() * std::mem::size_of::<f32>()
    }
}

pub(super) type PerPixelRowsMut<'a> = (&'a mut [f32], [&'a mut [u8]; 3], usize);

pub(super) struct PassWriter {
    rect: PsdRect,
    mode: BlendMode,
    constant: [f32; 3],
    per_pixel: Option<PixelBuffer>,
    alpha: Vec<f32>,
}

impl PassWriter {
    pub(super) fn constant(rect: PsdRect, mode: BlendMode, color: [f32; 3]) -> Self {
        Self {
            rect,
            mode,
            constant: color,
            per_pixel: None,
            alpha: vec![0.0; area(rect)],
        }
    }

    pub(super) fn per_pixel(rect: PsdRect, mode: BlendMode) -> Self {
        let width = rect.width().max(0) as u32;
        let height = rect.height().max(0) as u32;
        Self {
            rect,
            mode,
            constant: [0.0; 3],
            per_pixel: Some(PixelBuffer::new(width, height, 3)),
            alpha: vec![0.0; area(rect)],
        }
    }

    pub(super) fn emit(&mut self, x: i32, y: i32, color: [f32; 3], alpha: f32) {
        let i = index(self.rect, x, y);
        if i >= self.alpha.len() {
            return;
        }
        self.alpha[i] = alpha;
        if let Some(buffer) = &mut self.per_pixel {
            let plane = buffer.pixel_count();
            buffer.data[i] = to_u8(color[0]);
            buffer.data[plane + i] = to_u8(color[1]);
            buffer.data[2 * plane + i] = to_u8(color[2]);
        }
    }

    pub(super) fn alpha_mut(&mut self) -> &mut [f32] {
        &mut self.alpha
    }

    /// The alpha row slice and the three colour planes of a per-pixel writer,
    /// so independent rows can be filled in parallel.
    pub(super) fn per_pixel_rows_mut(&mut self) -> Option<PerPixelRowsMut<'_>> {
        let Self {
            alpha,
            per_pixel,
            rect,
            ..
        } = self;
        let buffer = per_pixel.as_mut()?;
        let plane = buffer.pixel_count();
        let data = buffer.data.as_mut_slice();
        let (r, rest) = data.split_at_mut(plane);
        let (g, b) = rest.split_at_mut(plane);
        Some((alpha, [r, g, b], rect.width().max(0) as usize))
    }

    pub(super) fn finish(self) -> EffectPass {
        EffectPass {
            rect: self.rect,
            mode: self.mode,
            color: match self.per_pixel {
                Some(buffer) => EffectColor::PerPixel(Arc::new(buffer)),
                None => EffectColor::Constant(self.constant),
            },
            alpha: Arc::new(self.alpha),
        }
    }
}

/// Replay `passes` into the canvas, clipped to the canvas rectangle.
pub(super) fn apply(canvas: &mut Canvas, passes: &[EffectPass]) {
    for pass in passes {
        match pass.mode {
            BlendMode::Normal => apply_pass::<0>(canvas, pass),
            BlendMode::Multiply => apply_pass::<1>(canvas, pass),
            BlendMode::Screen => apply_pass::<2>(canvas, pass),
            _ => apply_pass::<3>(canvas, pass),
        }
    }
}

fn apply_pass<const MODE: u8>(canvas: &mut Canvas, pass: &EffectPass) {
    let job = pictura_core::job::current();
    let mode = match MODE {
        0 => BlendMode::Normal,
        1 => BlendMode::Multiply,
        2 => BlendMode::Screen,
        _ => pass.mode,
    };
    let left = pass.rect.left.max(canvas.x0());
    let top = pass.rect.top.max(canvas.y0());
    let right = pass.rect.right.min(canvas.x1());
    let bottom = pass.rect.bottom.min(canvas.y1());
    if right <= left || bottom <= top {
        return;
    }
    let width = pass.rect.width().max(0) as usize;
    let plane = width * pass.rect.height().max(0) as usize;
    let ox = canvas.ox;
    let scale = canvas.effect_scale;
    crate::composite_rows::for_each_row(canvas, top, bottom, |y, row, mut coverage| {
        let offset = (y - pass.rect.top) as usize * width + (left - pass.rect.left) as usize;
        let alphas = &pass.alpha[offset..offset + (right - left) as usize];
        match &pass.color {
            EffectColor::Constant(color) => {
                for (dx, &alpha) in alphas.iter().enumerate() {
                    if dx.is_multiple_of(256) && job.as_ref().is_some_and(|job| job.cancelled()) {
                        return;
                    }
                    if alpha <= 0.0 {
                        continue;
                    }
                    crate::composite_rows::blend_parts_row(
                        row,
                        coverage.as_deref_mut(),
                        ox,
                        left + dx as i32,
                        y,
                        *color,
                        alpha * scale,
                        mode,
                    );
                }
            }
            EffectColor::PerPixel(buffer) => {
                for (dx, &alpha) in alphas.iter().enumerate() {
                    if dx.is_multiple_of(256) && job.as_ref().is_some_and(|job| job.cancelled()) {
                        return;
                    }
                    if alpha <= 0.0 {
                        continue;
                    }
                    let i = offset + dx;
                    let color = [
                        buffer.data[i] as f32 / 255.0,
                        buffer.data[plane + i] as f32 / 255.0,
                        buffer.data[2 * plane + i] as f32 / 255.0,
                    ];
                    crate::composite_rows::blend_parts_row(
                        row,
                        coverage.as_deref_mut(),
                        ox,
                        left + dx as i32,
                        y,
                        color,
                        alpha * scale,
                        mode,
                    );
                }
            }
        }
    });
}

fn area(rect: PsdRect) -> usize {
    rect.width().max(0) as usize * rect.height().max(0) as usize
}

fn index(rect: PsdRect, x: i32, y: i32) -> usize {
    (y - rect.top) as usize * rect.width().max(0) as usize + (x - rect.left) as usize
}

fn to_u8(value: f32) -> u8 {
    (value.clamp(0.0, 1.0) * 255.0).round() as u8
}

/// The layer's content alpha over the canvas region `(x0, y0, x1, y1)`: a pixel
/// layer's `-1` alpha, a fill's payload alpha, or `1.0` inside the rect of an
/// embedded smart source.
pub(crate) fn content_matte(
    layer: &Layer,
    doc: &Document,
    region: (i32, i32, i32, i32),
    fill: Option<&pictura_core::FillContent>,
) -> Vec<f32> {
    let job = pictura_core::job::current();
    if job.as_ref().is_some_and(|job| job.cancelled()) {
        return Vec::new();
    }
    let (x0, y0, x1, y1) = region;
    let rw = (x1 - x0) as usize;
    let rh = (y1 - y0) as usize;
    let count = rw * rh;
    let mut matte = Vec::with_capacity(count);
    while matte.len() < count {
        if job.as_ref().is_some_and(|job| job.cancelled()) {
            return Vec::new();
        }
        matte.resize(matte.len().saturating_add(4096).min(count), 0.0f32);
    }
    if rw == 0 || rh == 0 {
        return matte;
    }
    if !layer.transparency_shapes {
        for chunk in matte.chunks_mut(4096) {
            if job.as_ref().is_some_and(|job| job.cancelled()) {
                return Vec::new();
            }
            chunk.fill(1.0);
        }
        return matte;
    }
    let decoded;
    let adjustment = match fill {
        Some(adjustment) => Some(adjustment),
        None => {
            decoded = crate::fill::decode_layer_fill(layer);
            decoded.as_ref()
        }
    };
    if let Some(adjustment) = adjustment {
        if crate::fill::fill_coverage_matte(adjustment, layer, doc, region, &mut matte) {
            return matte;
        }
    }
    // Pixel/smart content exists only inside the layer rect, intersected here.
    let ix0 = layer.rect.left.max(x0);
    let iy0 = layer.rect.top.max(y0);
    let ix1 = layer.rect.right.min(x1);
    let iy1 = layer.rect.bottom.min(y1);
    if ix1 <= ix0 || iy1 <= iy0 {
        return matte;
    }
    match channel_plane(layer, -1) {
        Some(alpha) => {
            let lw = layer.rect.width();
            if lw <= 0 {
                return matte;
            }
            let from = (ix0 - layer.rect.left) as usize;
            let span = from..(ix1 - layer.rect.left) as usize;
            let start = (ix0 - x0) as usize;
            #[cfg(test)]
            let completed = std::sync::atomic::AtomicU64::new(0);
            matte
                .par_chunks_mut(rw)
                .enumerate()
                .for_each(|(row_idx, out)| {
                    let y = y0 + row_idx as i32;
                    if y < iy0 || y >= iy1 {
                        return;
                    }
                    #[cfg(test)]
                    if let Some(job) = &job {
                        let done = completed.load(std::sync::atomic::Ordering::Relaxed);
                        if done > 0
                            && crate::filter::cancel_test_support::checkpoint(
                                job,
                                "effect-matte",
                                done,
                            )
                        {
                            return;
                        }
                    }
                    if job.as_ref().is_some_and(|job| job.cancelled()) {
                        return;
                    }
                    let ly = (y - layer.rect.top) as usize;
                    let row = alpha.row_span(ly, span.clone(), lw as usize);
                    let row = row.as_deref();
                    for (i, x) in (ix0..ix1).enumerate() {
                        if i.is_multiple_of(256) && job.as_ref().is_some_and(|job| job.cancelled())
                        {
                            return;
                        }
                        let lx = (x - layer.rect.left) as usize - from;
                        // A missing alpha sample is opaque, matching the content path.
                        let a = row.and_then(|r| r.get(lx)).copied().unwrap_or(255);
                        out[start + i] = a as f32 / 255.0;
                    }
                    #[cfg(test)]
                    completed.fetch_add(1, std::sync::atomic::Ordering::Relaxed);
                });
        }
        None => {
            if !smart_source_matte(layer, doc, region, &mut matte) {
                if job.as_ref().is_some_and(|job| job.cancelled()) {
                    return Vec::new();
                }
                // No `-1` channel and no readable source: the content path treats
                // the layer as opaque, and so does the matte.
                let start = (ix0 - x0) as usize;
                let end = (ix1 - x0) as usize;
                matte
                    .par_chunks_mut(rw)
                    .enumerate()
                    .for_each(|(row_idx, out)| {
                        let y = y0 + row_idx as i32;
                        if y >= iy0 && y < iy1 {
                            for chunk in out[start..end].chunks_mut(256) {
                                if job.as_ref().is_some_and(|job| job.cancelled()) {
                                    return;
                                }
                                chunk.fill(1.0);
                            }
                        }
                    });
            }
        }
    }
    if job.as_ref().is_some_and(|job| job.cancelled()) {
        return Vec::new();
    }
    matte
}

/// Fill `matte` from an embedded smart object's rendered alpha over `region`.
/// `false` when the layer has no renderable embedded source, so the caller
/// keeps the opaque-rectangle fallback.
fn smart_source_matte(
    layer: &Layer,
    doc: &Document,
    region: (i32, i32, i32, i32),
    matte: &mut [f32],
) -> bool {
    let job = pictura_core::job::current();
    if job.as_ref().is_some_and(|job| job.cancelled()) {
        return false;
    }
    // ponytail: the embedded source is decoded once per effect; cache the
    // rendered alpha if a profile shows it.
    let Some(so) = layer.smart_object() else {
        return false;
    };
    let (x0, y0, x1, y1) = region;
    let rw = (x1 - x0) as usize;
    let ix0 = layer.rect.left.max(x0);
    let iy0 = layer.rect.top.max(y0);
    let ix1 = layer.rect.right.min(x1);
    let iy1 = layer.rect.bottom.min(y1);
    if ix1 <= ix0 || iy1 <= iy0 {
        return false;
    }
    let sub = PsdRect {
        top: iy0,
        left: ix0,
        bottom: iy1,
        right: ix1,
    };
    let Some(source) = crate::composite::render_smart_source(so, doc, layer.rect, sub) else {
        return false;
    };
    let sw = (ix1 - ix0) as usize;
    let sh = (iy1 - iy0) as usize;
    if source.channels != 4 || source.data.len() < sw * sh * 4 {
        return false;
    }
    let mut alpha = [0u8; 256];
    for y in iy0..iy1 {
        for offset in (0..sw).step_by(alpha.len()) {
            if job.as_ref().is_some_and(|job| job.cancelled()) {
                return false;
            }
            let count = (sw - offset).min(alpha.len());
            source.data.read_into(
                3 * sw * sh + (y - iy0) as usize * sw + offset,
                &mut alpha[..count],
            );
            for (i, &value) in alpha[..count].iter().enumerate() {
                let x = ix0 + (offset + i) as i32;
                matte[(y - y0) as usize * rw + (x - x0) as usize] = value as f32 / 255.0;
            }
        }
    }
    true
}

#[cfg(test)]
fn apply_scalar(canvas: &mut Canvas, passes: &[EffectPass]) {
    let (x0, y0) = (canvas.x0(), canvas.y0());
    let (x1, y1) = (canvas.x1(), canvas.y1());
    for pass in passes {
        let left = pass.rect.left.max(x0);
        let top = pass.rect.top.max(y0);
        let right = pass.rect.right.min(x1);
        let bottom = pass.rect.bottom.min(y1);
        if right <= left || bottom <= top {
            continue;
        }
        let width = pass.rect.width().max(0) as usize;
        let plane = pass.rect.width().max(0) as usize * pass.rect.height().max(0) as usize;
        for y in top..bottom {
            for x in left..right {
                let i = (y - pass.rect.top) as usize * width + (x - pass.rect.left) as usize;
                let alpha = pass.alpha[i];
                if alpha <= 0.0 {
                    continue;
                }
                let color = match &pass.color {
                    EffectColor::Constant(color) => *color,
                    EffectColor::PerPixel(buffer) => [
                        buffer.data[i] as f32 / 255.0,
                        buffer.data[plane + i] as f32 / 255.0,
                        buffer.data[2 * plane + i] as f32 / 255.0,
                    ],
                };
                blend_parts(canvas, x as usize, y as usize, color, alpha, pass.mode);
            }
        }
    }
}

#[cfg(test)]
#[path = "replay_tests.rs"]
mod replay_tests;

/// Multiply every built effect pass by the masks whose hide-effects flag is on.
/// A pass covers its own rectangle; the mask is sampled in document space.
pub(super) fn apply_output_masks(
    passes: &mut crate::layer_source::LayerPasses,
    layer: &Layer,
    clip: PsdRect,
) {
    let job = pictura_core::job::current();
    let raster = layer
        .layer_mask_hides_effects
        .then(|| crate::mask_refine::resolve_raster(layer.mask.as_ref(), clip));
    let vector = layer
        .vector_mask_hides_effects
        .then(|| crate::mask_refine::resolve_vector(layer.vector_mask.as_ref(), clip));
    if raster.is_none() && vector.is_none() {
        return;
    }
    for pass in passes
        .below
        .iter_mut()
        .chain(passes.fold.iter_mut())
        .chain(passes.above.iter_mut())
    {
        let w = pass.rect.width().max(0) as usize;
        if w == 0 {
            continue;
        }
        let rect = pass.rect;
        let alpha = Arc::make_mut(&mut pass.alpha);
        for y in rect.top..rect.bottom {
            if job.as_ref().is_some_and(|job| job.cancelled()) {
                return;
            }
            let row = (y - rect.top) as usize * w;
            for x in rect.left..rect.right {
                if (x - rect.left) % 256 == 0 && job.as_ref().is_some_and(|job| job.cancelled()) {
                    return;
                }
                let i = row + (x - rect.left) as usize;
                if i >= alpha.len() {
                    continue;
                }
                let r = raster.as_ref().map_or(255, |gate| gate.u8_at(x, y));
                let v = vector.as_ref().map_or(255, |gate| gate.u8_at(x, y));
                alpha[i] *= ((r as u16 * v as u16 + 127) / 255) as f32 / 255.0;
            }
        }
    }
}
