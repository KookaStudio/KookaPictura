//! Render embedded smart-object sources for compositing.
//!
//! Split from `composite.rs` for the file-size cap.

use pictura_core::{Document, Layer, PixelBuffer, PsdRect, SmartObject};

use crate::composite::{blend_into_ctx, Canvas};
use crate::composite_blend::{BlendCtx, BlendOverride};

/// Render an embedded smart object's source over `region` (document
/// coordinates, within `rect`), scaling with the renderer's integer ratio. The
/// source shows as the host `doc` shows it: mapped through a CMYK document's
/// profile (#1964).
///
/// The returned straight-alpha RGBA buffer has `region`'s dimensions, so a
/// caller that only needs the canvas-clipped part allocates only that much.
/// Source sampling still maps through the full `rect`: a pixel's source is
/// chosen from its offset within `rect`, not within `region`.
///
/// `None` when the object is not embedded, its payload is empty or cannot be
/// decoded, the decoded source is empty, or either rectangle has no positive
/// area. Shared by compositing and by rasterizing a channel-less smart-object
/// layer.
pub(crate) fn render_smart_source(
    so: &SmartObject,
    doc: &Document,
    rect: PsdRect,
    region: PsdRect,
) -> Option<PixelBuffer> {
    let src = crate::layer_source::ready_edited_placement(so, doc, rect)
        .or_else(|| crate::layer_source::embedded_source(so, doc))?;
    scale_smart_source(&src, rect, region)
}

/// Place the already-decoded embedded `src` into `region` (document
/// coordinates, within `rect`), scaling with the renderer's integer ratio.
pub(crate) fn scale_smart_source(
    src: &PixelBuffer,
    rect: PsdRect,
    region: PsdRect,
) -> Option<PixelBuffer> {
    let job = pictura_core::job::current();
    if job.as_ref().is_some_and(|job| job.cancelled()) {
        return None;
    }
    let src_w = src.width as usize;
    let src_h = src.height as usize;
    let ch = src.channels as usize;
    if src_w == 0 || src_h == 0 || ch == 0 {
        return None;
    }
    let plane = src_w * src_h;
    if src.data.len() < plane * ch {
        return None;
    }

    let lw = rect.width();
    let lh = rect.height();
    if lw <= 0 || lh <= 0 {
        return None;
    }
    let lw = lw as usize;
    let lh = lh as usize;

    let rw = region.width();
    let rh = region.height();
    if rw <= 0 || rh <= 0 {
        return None;
    }
    let rw = rw as usize;
    let rh = rh as usize;
    let out_plane = rw * rh;
    let mut out = if job.is_some() {
        let mut data = Vec::with_capacity(out_plane * 4);
        while data.len() < out_plane * 4 {
            if job.as_ref().is_some_and(|job| job.cancelled()) {
                return None;
            }
            data.resize(data.len().saturating_add(4096).min(out_plane * 4), 0u8);
        }
        PixelBuffer {
            width: rw as u32,
            height: rh as u32,
            channels: 4,
            data: data.into(),
        }
    } else {
        PixelBuffer::new(rw as u32, rh as u32, 4)
    };
    let read = |index| {
        if job.is_some() {
            src.data.sample(index).unwrap_or(0)
        } else {
            src.data[index]
        }
    };
    for y in region.top..region.bottom {
        #[cfg(test)]
        if let Some(job) = &job {
            if y > region.top
                && crate::filter::cancel_test_support::checkpoint(
                    job,
                    "smart-source-row",
                    (y - region.top) as u64,
                )
            {
                return None;
            }
        }
        if job.as_ref().is_some_and(|job| job.cancelled()) {
            return None;
        }
        let ly = (y - rect.top) as u64;
        for x in region.left..region.right {
            if (x - region.left) % 128 == 0 && job.as_ref().is_some_and(|job| job.cancelled()) {
                return None;
            }
            let lx = (x - rect.left) as u64;
            let sx = lx * src_w as u64 / lw as u64;
            let sy = ly * src_h as u64 / lh as u64;
            let si = sy as usize * src_w + sx as usize;
            if si >= plane {
                continue;
            }
            let (r, g, b) = if ch < 3 {
                let v = read(si);
                (v, v, v)
            } else {
                (read(si), read(plane + si), read(2 * plane + si))
            };
            let a = if ch >= 4 {
                read(3 * plane + si)
            } else if ch == 2 {
                read(plane + si)
            } else {
                255
            };
            let i = (y - region.top) as usize * rw + (x - region.left) as usize;
            out.data[i] = r;
            out.data[out_plane + i] = g;
            out.data[2 * out_plane + i] = b;
            out.data[3 * out_plane + i] = a;
        }
    }
    Some(out)
}

/// Render a layer from its embedded smart-object source when it has no raster
/// proxy, scaling the decoded source into the layer rect. Returns `true` when
/// it produced pixels, so the caller skips the (empty) channel path.
/// `External`/`Alias`/`Unresolved`, an empty payload, or a decode failure
/// returns `false`; the caller then tries the normal path, which draws nothing
/// for a channel-less layer.
pub(crate) fn composite_smart_source(
    canvas: &mut Canvas,
    layer: &Layer,
    doc: &Document,
    source: &PixelBuffer,
    ctx: &BlendCtx<'_>,
    over: Option<&BlendOverride>,
) -> bool {
    let job = pictura_core::job::current();
    let region = PsdRect {
        top: layer.rect.top.max(canvas.y0()),
        left: layer.rect.left.max(canvas.x0()),
        bottom: layer.rect.bottom.min(canvas.y1()),
        right: layer.rect.right.min(canvas.x1()),
    };
    if region.width() <= 0 || region.height() <= 0 {
        return false;
    }
    let Some(src) = scale_smart_source(source, layer.rect, region) else {
        return job.as_ref().is_some_and(|job| job.cancelled());
    };

    let rw = region.width() as usize;
    let rh = region.height() as usize;
    let plane = rw * rh;
    let clip = canvas.clip();
    for by in 0..rh {
        if job.as_ref().is_some_and(|job| job.cancelled()) {
            return true;
        }
        for bx in 0..rw {
            if bx.is_multiple_of(128) && job.as_ref().is_some_and(|job| job.cancelled()) {
                return true;
            }
            let i = by * rw + bx;
            blend_into_ctx(
                canvas,
                ctx,
                layer,
                doc,
                clip,
                over,
                region.left as usize + bx,
                region.top as usize + by,
                [
                    src.data[i] as f32 / 255.0,
                    src.data[plane + i] as f32 / 255.0,
                    src.data[2 * plane + i] as f32 / 255.0,
                ],
                src.data[3 * plane + i] as f32 / 255.0,
            );
        }
    }
    true
}

#[cfg(test)]
mod cancellation_tests {
    use super::*;

    #[test]
    fn smart_source_scaling_is_cancellable_and_preserves_output() {
        let mut source = PixelBuffer::new(16, 16, 4);
        for (i, sample) in source.data.iter_mut().enumerate() {
            *sample = (i % 251) as u8;
        }
        let rect = PsdRect {
            top: 0,
            left: 0,
            bottom: 256,
            right: 256,
        };
        let expected = scale_smart_source(&source, rect, rect).unwrap();
        let token = pictura_core::job::JobProgress::new();
        let same =
            pictura_core::job::scope(&token, || scale_smart_source(&source, rect, rect)).unwrap();
        assert_eq!(same, expected);
        let pause = crate::filter::cancel_test_support::pause_once(&token, "smart-source-row");
        let worker_token = token.clone();
        let worker = std::thread::spawn(move || {
            pictura_core::job::scope(&worker_token, || scale_smart_source(&source, rect, rect))
        });
        let reached = pause.wait();
        token.cancel();
        pause.release();
        assert!(worker
            .join()
            .expect("smart source worker panicked")
            .is_none());
        assert!(reached && pause.completed_units() > 0);
        assert!(!pause.did_work());
    }
}
