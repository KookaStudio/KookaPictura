use pictura_core::mask_ops::{self, Border};
use pictura_core::PixelBuffer;
use rayon::prelude::*;

use super::blur_support;

pub(super) fn job_cancelled() -> bool {
    pictura_core::job::current().is_some_and(|job| job.cancelled())
}

pub(super) fn matte_empty(matte: &[f32]) -> bool {
    for chunk in matte.chunks(4096) {
        if job_cancelled() {
            return true;
        }
        if !chunk.iter().all(|&value| value <= 0.0) {
            return false;
        }
    }
    true
}

pub(super) fn invert_matte(matte: &[f32]) -> Vec<f32> {
    let mut out = Vec::with_capacity(matte.len());
    for chunk in matte.chunks(4096) {
        if job_cancelled() {
            return Vec::new();
        }
        out.extend(chunk.iter().map(|&value| 1.0 - value));
    }
    out
}

/// Grayscale dilation (max filter) of radius `r`, clamp-to-edge.
/// Spread expands the matte before the blur, up to a hard edge at 100 %.
pub(super) fn dilate_matte(src: &[f32], w: usize, h: usize, r: i64) -> Vec<f32> {
    match pictura_core::job::current() {
        Some(job) => mask_ops::morph_cancellable(
            src,
            w,
            h,
            r.max(0) as usize,
            Border::Clamp,
            true,
            false,
            &|_| job.cancelled(),
        )
        .unwrap_or_default(),
        None => mask_ops::dilate(src, w, h, r.max(0) as usize, Border::Clamp),
    }
}

/// Grayscale erosion (min filter) of radius `r`, clamp-to-edge.
/// Choke shrinks the inverted matte before the blur, narrowing the shadow.
pub(super) fn erode_matte(src: &[f32], w: usize, h: usize, r: i64) -> Vec<f32> {
    match pictura_core::job::current() {
        Some(job) => mask_ops::morph_cancellable(
            src,
            w,
            h,
            r.max(0) as usize,
            Border::Clamp,
            false,
            false,
            &|_| job.cancelled(),
        )
        .unwrap_or_default(),
        None => mask_ops::erode(src, w, h, r.max(0) as usize, Border::Clamp),
    }
}

/// Gaussian-blur the matte with the crate blur, quantized to 8 bits. The matte
/// is one plane, so the blur does one plane of work. `size <= 0` is a no-op.
pub(super) fn blur_matte(src: &[f32], w: usize, h: usize, size: f64) -> Vec<f32> {
    let job = pictura_core::job::current();
    if job.as_ref().is_some_and(|job| job.cancelled()) {
        return Vec::new();
    }
    if !size.is_finite() || size <= 0.0 {
        return src.to_vec();
    }
    let mut buf = PixelBuffer::new(w as u32, h as u32, 1);
    buf.data
        .as_mut_slice()
        .par_chunks_mut(1024)
        .zip(src.par_chunks(1024))
        .for_each(|(out, src)| {
            if job.as_ref().is_some_and(|job| job.cancelled()) {
                return;
            }
            for (out, &v) in out.iter_mut().zip(src) {
                *out = (v.clamp(0.0, 1.0) * 255.0).round() as u8;
            }
        });
    if job.as_ref().is_some_and(|job| job.cancelled()) {
        return Vec::new();
    }
    pictura_filters::kernel::gaussian_blur_planes(
        &mut buf,
        pictura_filters::kernel::sigma_from_radius(size),
    );
    if job.as_ref().is_some_and(|job| job.cancelled()) {
        return Vec::new();
    }
    let mut result = vec![0f32; src.len()];
    result
        .par_chunks_mut(1024)
        .zip(buf.data.par_chunks(1024))
        .for_each(|(out, src)| {
            if job.as_ref().is_some_and(|job| job.cancelled()) {
                return;
            }
            for (out, &v) in out.iter_mut().zip(src) {
                *out = v as f32 / 255.0;
            }
        });
    result
}
