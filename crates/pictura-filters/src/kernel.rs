//! Shared 1-D kernel helpers for the filter family.
//!
//! The UI radius maps to a Gaussian with the 3σ support convention from
//! `FILT-010`; every spatial filter builds its weights here.

use pictura_core::PixelBuffer;
use rand_chacha::{rand_core::RngCore, ChaCha8Rng};
use rayon::prelude::*;

mod rows;

/// One uniform `f64` in `[0, 1)` from 53 random bits.
pub(crate) fn unit_f64(rng: &mut ChaCha8Rng) -> f64 {
    (rng.next_u64() >> 11) as f64 * (1.0 / (1u64 << 53) as f64)
}

/// UI radius is the 3σ support per `FILT-010`; floor σ at 0.1.
pub fn sigma_from_radius(radius: f64) -> f64 {
    (radius / 3.0).max(0.1)
}

/// Normalized 1-D FIR kernel, support `⌈3σ⌉` each side.
pub fn gaussian_kernel(sigma: f64) -> Vec<f64> {
    if sigma <= 0.0 {
        return vec![1.0];
    }
    let support = (3.0 * sigma).ceil() as isize;
    let size = (2 * support + 1) as usize;
    let two_sigma_sq = 2.0 * sigma * sigma;
    let mut weights = Vec::with_capacity(size);
    let mut sum = 0.0;
    for i in -support..=support {
        let x = i as f64;
        let w = (-(x * x) / two_sigma_sq).exp();
        sum += w;
        weights.push(w);
    }
    for w in &mut weights {
        *w /= sum;
    }
    weights
}

/// Clamp-to-edge index access (border policy per `FILT-010`).
pub fn clamp_index(i: isize, n: usize) -> usize {
    if n == 0 {
        return 0;
    }
    i.clamp(0, n as isize - 1) as usize
}

pub(crate) fn to_u8(v: f64) -> u8 {
    v.round().clamp(0.0, 255.0) as u8
}

/// Row-parallel separable Gaussian blur of a finite `w`×`h` field, clamp-to-edge.
/// `src` must contain exactly `w * h` samples. Weights and ordered sums use
/// `f64`; each pass narrows to `f32`, preserving bevel's former serial result.
/// The caller maps a UI radius with [`sigma_from_radius`].
pub fn gaussian_blur_f32(src: &[f32], w: usize, h: usize, sigma: f64) -> Vec<f32> {
    if w == 0 || h == 0 {
        return Vec::new();
    }
    let job = crate::cancel::current();
    let kernel = gaussian_kernel(sigma);
    let support = kernel.len() / 2;
    let mut across = vec![0.0f32; src.len()];
    // SIMD runs across independent pixels, never across a pixel's ordered sum.
    across.par_chunks_mut(w).enumerate().for_each_init(
        || (vec![0.0f64; w + 2 * support], vec![0.0f64; w]),
        |(padded, acc), (y, row)| {
            if crate::cancel::cancelled(job.as_ref()) {
                return;
            }
            let line = &src[y * w..(y + 1) * w];
            for (i, p) in padded.iter_mut().enumerate() {
                if i.is_multiple_of(256) && crate::cancel::cancelled(job.as_ref()) {
                    return;
                }
                *p = f64::from(line[clamp_index(i as isize - support as isize, w)]);
            }
            acc.fill(0.0);
            for (k, &weight) in kernel.iter().enumerate() {
                for (offset, out) in acc.chunks_mut(256).enumerate() {
                    if crate::cancel::cancelled(job.as_ref()) {
                        return;
                    }
                    let start = k + offset * 256;
                    rows::add_f64(out, &padded[start..start + out.len()], weight);
                }
            }
            for (out, &value) in row.iter_mut().zip(acc.iter()) {
                *out = value as f32;
            }
        },
    );
    let mut out = vec![0.0f32; src.len()];
    out.par_chunks_mut(w).enumerate().for_each_init(
        || vec![0.0f64; w],
        |acc, (y, row)| {
            if crate::cancel::cancelled(job.as_ref()) {
                return;
            }
            acc.fill(0.0);
            for (k, &weight) in kernel.iter().enumerate() {
                let sy = clamp_index((y + k) as isize - support as isize, h);
                for (offset, out) in acc.chunks_mut(256).enumerate() {
                    if crate::cancel::cancelled(job.as_ref()) {
                        return;
                    }
                    let start = sy * w + offset * 256;
                    rows::add_f32_to_f64(out, &across[start..start + out.len()], weight);
                }
            }
            for (out, &value) in row.iter_mut().zip(acc.iter()) {
                *out = value as f32;
            }
        },
    );
    out
}

/// Separable Gaussian blur of one `w`×`h` plane, clamp-to-edge.
pub(crate) fn blur_plane(src: &[f32], w: usize, h: usize, sigma: f32) -> Option<Vec<f32>> {
    if w == 0 || h == 0 {
        return Some(Vec::new());
    }
    let job = crate::cancel::current();
    let completed = std::sync::atomic::AtomicU64::new(0);
    let kernel: Vec<f32> = gaussian_kernel(f64::from(sigma))
        .into_iter()
        .map(|k| k as f32)
        .collect();
    let support = (kernel.len() / 2) as isize;
    let mut across = plane_blur_scratch(w * h, job.as_ref(), "plane-blur-allocate-horizontal")?;
    across
        .par_chunks_mut(w)
        .enumerate()
        .try_for_each(|(y, row)| {
            let done = completed.load(std::sync::atomic::Ordering::Relaxed);
            if (done > 0 && crate::cancel::checkpoint(job.as_ref(), "filter-work", done))
                || crate::cancel::checkpoint(job.as_ref(), "plane-blur-horizontal", done)
            {
                return Err(());
            }
            let line = &src[y * w..y * w + w];
            for (x, out) in row.iter_mut().enumerate() {
                if x.is_multiple_of(32) && crate::cancel::cancelled(job.as_ref()) {
                    return Err(());
                }
                *out = kernel
                    .iter()
                    .enumerate()
                    .map(|(k, &kw)| kw * line[clamp_index(x as isize + k as isize - support, w)])
                    .sum();
            }
            completed.fetch_add(1, std::sync::atomic::Ordering::Relaxed);
            Ok(())
        })
        .ok()?;
    let mut out = plane_blur_scratch(w * h, job.as_ref(), "plane-blur-allocate-vertical")?;
    out.par_chunks_mut(w)
        .enumerate()
        .try_for_each(|(y, row)| {
            let done = completed.load(std::sync::atomic::Ordering::Relaxed);
            if crate::cancel::checkpoint(job.as_ref(), "plane-blur-vertical", done) {
                return Err(());
            }
            for (x, o) in row.iter_mut().enumerate() {
                if x.is_multiple_of(32) && crate::cancel::cancelled(job.as_ref()) {
                    return Err(());
                }
                *o = kernel
                    .iter()
                    .enumerate()
                    .map(|(k, &kw)| {
                        kw * across[clamp_index(y as isize + k as isize - support, h) * w + x]
                    })
                    .sum();
            }
            completed.fetch_add(1, std::sync::atomic::Ordering::Relaxed);
            Ok(())
        })
        .ok()?;
    Some(out)
}

fn plane_blur_scratch(
    len: usize,
    job: Option<&std::sync::Arc<pictura_core::job::JobProgress>>,
    stage: &'static str,
) -> Option<Vec<f32>> {
    if job.is_none() {
        return Some(vec![0.0; len]);
    }
    if crate::cancel::cancelled(job) {
        return None;
    }
    let mut data = Vec::with_capacity(len);
    while data.len() < len {
        if crate::cancel::cancelled(job)
            || (!data.is_empty() && crate::cancel::checkpoint(job, stage, data.len() as u64))
        {
            return None;
        }
        data.resize((data.len() + 1024).min(len), 0.0);
    }
    Some(data)
}

/// Separable Gaussian blur of every plane of a 3/4-channel planar buffer,
/// clamp-to-edge. Shared by Gaussian Blur and Unsharp Mask; a fourth plane is
/// a moving kernel's alpha and is blurred with the colour.
pub fn gaussian_blur_planes(buf: &mut PixelBuffer, sigma: f64) {
    let w = buf.width as usize;
    let h = buf.height as usize;
    let n = w * h;
    if sigma <= 0.0 || n == 0 {
        return;
    }
    let kernel: Vec<f32> = gaussian_kernel(sigma).iter().map(|&kw| kw as f32).collect();
    let support = kernel.len() / 2;
    let planes = buf.channels as usize;
    let job = crate::cancel::current();
    let completed = std::sync::atomic::AtomicU64::new(0);
    const TILE_ROWS: usize = 16;
    const TILE_COLS: usize = 128;
    if let Some(job) = &job {
        let units = planes.saturating_mul(
            h.saturating_add(h.div_ceil(TILE_ROWS).saturating_mul(w.div_ceil(TILE_COLS))),
        );
        job.begin_stage(units as u64);
    }
    // Each pass accumulates a whole row one tap at a time, so it vectorizes;
    // every pixel still sums its taps in kernel order from zero, so the result
    // is byte-identical to a per-pixel serial loop (`blur_matches_the_per_pixel_sum`).
    for c in 0..planes {
        if crate::cancel::cancelled(job.as_ref()) {
            return;
        }
        let base = c * n;
        let mut across = Vec::with_capacity(n);
        while across.len() < n {
            if (!across.is_empty()
                && crate::cancel::checkpoint(
                    job.as_ref(),
                    "gaussian-allocate",
                    across.len() as u64,
                ))
                || crate::cancel::cancelled(job.as_ref())
            {
                return;
            }
            across.resize(across.len().saturating_add(4096).min(n), 0f32);
        }
        let src = &buf.data[base..base + n];
        across.par_chunks_mut(w).enumerate().for_each_init(
            || vec![0f32; w + 2 * support],
            |padded, (y, row)| {
                let done = completed.load(std::sync::atomic::Ordering::Relaxed);
                if (done > 0 && crate::cancel::checkpoint(job.as_ref(), "filter-work", done))
                    || crate::cancel::checkpoint(job.as_ref(), "gaussian-horizontal", done)
                {
                    return;
                }
                let _active = crate::cancel::profiling::enter(job.as_ref(), "gaussian-horizontal");
                let line = &src[y * w..y * w + w];
                for (i, p) in padded.iter_mut().enumerate() {
                    if i.is_multiple_of(1024) && crate::cancel::cancelled(job.as_ref()) {
                        return;
                    }
                    *p = f32::from(line[clamp_index(i as isize - support as isize, w)]);
                }
                for x0 in (0..w).step_by(TILE_COLS) {
                    let x1 = (x0 + TILE_COLS).min(w);
                    for (k, &kw) in kernel.iter().enumerate() {
                        if crate::cancel::cancelled(job.as_ref()) {
                            return;
                        }
                        rows::add_f32(&mut row[x0..x1], &padded[k + x0..k + x1], kw);
                    }
                }
                if let Some(job) = &job {
                    completed.fetch_add(1, std::sync::atomic::Ordering::Relaxed);
                    job.advance(1);
                }
            },
        );
        // Keep adjacent rows' tap working set in private cache. Pixels still
        // accumulate every tap in order; tiling only changes the pixel schedule.
        if crate::cancel::cancelled(job.as_ref()) {
            return;
        }
        buf.data.as_mut_slice()[base..base + n]
            .par_chunks_mut(w * TILE_ROWS)
            .enumerate()
            .for_each_init(
                || vec![0f32; TILE_ROWS * TILE_COLS],
                |acc, (band, output)| {
                    let height = output.len() / w;
                    for x0 in (0..w).step_by(TILE_COLS) {
                        let done = completed.load(std::sync::atomic::Ordering::Relaxed);
                        if (done > 0
                            && crate::cancel::checkpoint(job.as_ref(), "filter-work", done))
                            || crate::cancel::checkpoint(job.as_ref(), "gaussian-vertical", done)
                        {
                            return;
                        }
                        let _active =
                            crate::cancel::profiling::enter(job.as_ref(), "gaussian-vertical");
                        let width = TILE_COLS.min(w - x0);
                        let acc = &mut acc[..height * width];
                        acc.fill(0.0);
                        for (k, &kw) in kernel.iter().enumerate() {
                            if crate::cancel::cancelled(job.as_ref()) {
                                return;
                            }
                            for (row, sums) in acc.chunks_mut(width).enumerate() {
                                let sy = clamp_index(
                                    (band * TILE_ROWS + row + k) as isize - support as isize,
                                    h,
                                );
                                rows::add_f32(sums, &across[sy * w + x0..sy * w + x0 + width], kw);
                            }
                        }
                        for (row, sums) in output.chunks_mut(w).zip(acc.chunks(width)) {
                            for (out, &a) in row[x0..x0 + width].iter_mut().zip(sums) {
                                *out = a.round().clamp(0.0, 255.0) as u8;
                            }
                        }
                        if let Some(job) = &job {
                            completed.fetch_add(1, std::sync::atomic::Ordering::Relaxed);
                            job.advance(1);
                        }
                    }
                },
            );
    }
}

#[cfg(test)]
#[path = "kernel/f32_tests.rs"]
mod f32_tests;

#[cfg(test)]
mod tests {
    use super::*;

    /// The per-pixel serial blur the row-wise passes replaced.
    fn per_pixel_blur(buf: &mut PixelBuffer, sigma: f64) {
        let (w, h) = (buf.width as usize, buf.height as usize);
        let n = w * h;
        let kernel: Vec<f32> = gaussian_kernel(sigma).iter().map(|&k| k as f32).collect();
        let support = (kernel.len() / 2) as isize;
        for c in 0..buf.channels as usize {
            let src = buf.data[c * n..c * n + n].to_vec();
            let mut tmp = vec![0f32; n];
            for y in 0..h {
                for x in 0..w {
                    let mut acc = 0f32;
                    for (k, &kw) in kernel.iter().enumerate() {
                        let sx = clamp_index(x as isize + k as isize - support, w);
                        acc += kw * src[y * w + sx] as f32;
                    }
                    tmp[y * w + x] = acc;
                }
            }
            for y in 0..h {
                for x in 0..w {
                    let mut acc = 0f32;
                    for (k, &kw) in kernel.iter().enumerate() {
                        let sy = clamp_index(y as isize + k as isize - support, h);
                        acc += kw * tmp[sy * w + x];
                    }
                    buf.data[c * n + y * w + x] = acc.round().clamp(0.0, 255.0) as u8;
                }
            }
        }
    }

    #[test]
    fn gaussian_tiles_match_scalar_at_block_edges() {
        for (w, h) in [(127, 15), (128, 16), (129, 17), (257, 35), (1, 33), (33, 1)] {
            let mut original = PixelBuffer::new(w, h, 4);
            for (i, value) in original.data.as_mut_slice().iter_mut().enumerate() {
                *value = ((i * 7919) ^ (i >> 3)) as u8;
            }
            for sigma in [0.1, 1.3, 11.0, 250.0 / 9.0] {
                let mut expected = original.clone();
                per_pixel_blur(&mut expected, sigma);
                let mut got = original.clone();
                gaussian_blur_planes(&mut got, sigma);
                assert_eq!(got.data, expected.data, "{w}x{h} sigma={sigma}");
            }
        }
    }

    #[test]
    fn blur_matches_the_per_pixel_sum() {
        for (w, h) in [(37u32, 23u32), (3, 41), (1, 1), (64, 2)] {
            let mut buf = PixelBuffer::new(w, h, 4);
            for (i, v) in buf.data.as_mut_slice().iter_mut().enumerate() {
                *v = ((i * 7919) ^ (i >> 3)) as u8;
            }
            for sigma in [0.1, 0.4, 1.3, 4.0, 11.0] {
                let mut fast = buf.clone();
                let mut slow = buf.clone();
                gaussian_blur_planes(&mut fast, sigma);
                per_pixel_blur(&mut slow, sigma);
                assert_eq!(fast.data, slow.data, "{w}x{h} sigma {sigma}");
            }
        }
    }

    #[test]
    fn sigma_floor() {
        assert_eq!(sigma_from_radius(0.0), 0.1);
        assert_eq!(sigma_from_radius(0.3), 0.1);
        assert!((sigma_from_radius(3.0) - 1.0).abs() < 1e-12);
    }

    #[test]
    fn kernel_is_normalized_and_symmetric() {
        let k = gaussian_kernel(1.0);
        assert_eq!(k.len(), 7);
        let sum: f64 = k.iter().sum();
        assert!((sum - 1.0).abs() < 1e-12);
        assert!((k[0] - k[6]).abs() < 1e-12);
    }

    #[test]
    fn non_positive_sigma_is_single_sample() {
        assert_eq!(gaussian_kernel(0.0), vec![1.0]);
    }

    #[test]
    fn clamp_index_clamps_to_edges() {
        assert_eq!(clamp_index(-5, 4), 0);
        assert_eq!(clamp_index(2, 4), 2);
        assert_eq!(clamp_index(99, 4), 3);
        assert_eq!(clamp_index(0, 0), 0);
    }

    #[test]
    fn gaussian_blur_planes_is_noop_on_uniform_and_runs_over_alpha() {
        let mut buf = PixelBuffer {
            width: 3,
            height: 1,
            channels: 4,
            data: vec![50, 50, 50, 100, 100, 100, 150, 150, 150, 10, 20, 30].into(),
        };
        gaussian_blur_planes(&mut buf, 1.0);
        assert_eq!(&buf.data[0..3], &[50, 50, 50]);
        assert_eq!(&buf.data[3..6], &[100, 100, 100]);
        assert_eq!(&buf.data[6..9], &[150, 150, 150]);
        assert_ne!(
            &buf.data[9..12],
            &[10, 20, 30],
            "alpha plane is blurred too"
        );

        let mut flat = PixelBuffer {
            width: 3,
            height: 1,
            channels: 4,
            data: vec![50, 50, 50, 100, 100, 100, 150, 150, 150, 96, 96, 96].into(),
        };
        gaussian_blur_planes(&mut flat, 1.0);
        assert_eq!(&flat.data[9..12], &[96, 96, 96], "a flat plane stays flat");
    }
}
