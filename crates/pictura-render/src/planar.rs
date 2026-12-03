//! Planar reads and packed RGBA conversion for image views and exports.
use pictura_core::{Layer, PixelBuffer, PsdRect};

/// The `w × h` region of planar `buffer` at `(x0, y0)`, every channel kept.
/// The caller clamps the region to the buffer.
pub fn crop_planar(buffer: &PixelBuffer, x0: i32, y0: i32, w: u32, h: u32) -> PixelBuffer {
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
/// A pixel layer's planar channels as a gray+alpha (2) or RGBA (4) buffer, with
/// the image view's refusals.
pub fn layer_buffer(layer: &Layer) -> Option<PixelBuffer> {
    layer_buffer_within(layer, layer.rect)
}
/// [`layer_buffer`] of the part of the layer inside `rect`. The planes are read
/// row by row: reading a banded plane whole would materialize and keep a copy
/// of it until its next write (#1207).
pub fn layer_buffer_within(layer: &Layer, rect: PsdRect) -> Option<PixelBuffer> {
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
/// The `0xAARRGGBB` value of a planar buffer pixel, or 0 out of bounds.
///
/// Mirrors the image view's plane rules: 1 plane is opaque grey, 2 is grey
/// plus alpha, 3 is opaque RGB, 4 is RGBA.
pub fn sample_planar_argb(buffer: &PixelBuffer, x: i32, y: i32) -> u32 {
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
pub fn buffer_to_rgba_bytes(buffer: &PixelBuffer) -> Vec<u8> {
    let plane = buffer.pixel_count();
    let mut rgba = vec![0u8; plane * 4];
    for (run, out) in rgba.chunks_mut(RGBA_RUN * 4).enumerate() {
        rgba_run(buffer, run * RGBA_RUN, out.as_chunks_mut::<4>().0);
    }
    rgba
}
/// Write packed RGBA into an exact-size slice, stopping if the current job is cancelled.
pub fn write_job_rgba_bytes(buffer: &PixelBuffer, rgba: &mut [u8]) -> Option<()> {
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

/// Premultiply one straight-alpha sample: `round(c * a / 255)`.
fn premul(c: u8, a: u8) -> u8 {
    ((c as u32 * a as u32 + 127) / 255) as u8
}
/// Convert a planar 8-bit buffer to interleaved premultiplied RGBA8888 for
/// display. Qt then paints it without a per-frame conversion and averages
/// transparent edges correctly. [`buffer_to_rgba_bytes`] stays straight alpha
/// for the export encoder.
pub fn display_rgba_bytes(buffer: &PixelBuffer) -> Vec<u8> {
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
/// Expand an owned rendered buffer to a 4-plane RGBA frame, taking it over
/// without a copy when it is already RGBA.
pub fn into_rgba_frame(rendered: PixelBuffer) -> PixelBuffer {
    if rendered.channels == 4 {
        rendered
    } else {
        crate::rgba_frame(&rendered)
    }
}

#[cfg(test)]
mod tests {
    use super::{buffer_to_rgba_bytes, display_rgba_bytes, sample_planar_argb};
    use pictura_core::PixelBuffer;

    #[test]
    fn planar_alpha_conversions_preserve_sampling() {
        let buffer = PixelBuffer {
            width: 2,
            height: 1,
            channels: 4,
            data: vec![200, 1, 100, 2, 50, 3, 128, 0].into(),
        };
        assert_eq!(
            buffer_to_rgba_bytes(&buffer),
            [200, 100, 50, 128, 1, 2, 3, 0]
        );
        assert_eq!(display_rgba_bytes(&buffer), [100, 50, 25, 128, 0, 0, 0, 0]);
        assert_eq!(sample_planar_argb(&buffer, 0, 0), 0x80c86432);
        assert_eq!(sample_planar_argb(&buffer, 2, 0), 0);
    }
}
