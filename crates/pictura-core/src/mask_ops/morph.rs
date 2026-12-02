//! Square- and disk-footprint dilation and erosion.
//!
//! The square kernel is separable: each axis is a monotonic-deque sliding
//! window, so a line costs `O(n)` and the plane costs `O(1)` per sample per axis
//! regardless of the radius. The disk kernel decomposes into one horizontal
//! segment per row, so it costs `O(radius)` passes over the plane.

use std::collections::VecDeque;

use rayon::prelude::*;

/// What a window reads past the plane edge.
#[derive(Clone, Copy, Debug)]
pub enum Border<T> {
    /// Out-of-plane taps read this sample.
    Zero(T),
    /// Out-of-plane taps read the nearest edge sample.
    Clamp,
}

/// Dilate over a `(2 * radius + 1)²` square footprint.
pub fn dilate<T: Copy + PartialOrd + Send + Sync>(
    src: &[T],
    w: usize,
    h: usize,
    radius: usize,
    border: Border<T>,
) -> Vec<T> {
    morph_cancellable(src, w, h, radius, border, true, false, &|_| false)
        .expect("uncancellable morphology")
}

/// Erode over a `(2 * radius + 1)²` square footprint.
pub fn erode<T: Copy + PartialOrd + Send + Sync>(
    src: &[T],
    w: usize,
    h: usize,
    radius: usize,
    border: Border<T>,
) -> Vec<T> {
    morph_cancellable(src, w, h, radius, border, false, false, &|_| false)
        .expect("uncancellable morphology")
}

/// Dilate over a disk of `radius`: the offsets `(dx, dy)` with
/// `dx² + dy² <= radius²`.
pub fn disk_dilate<T: Copy + PartialOrd + Send + Sync>(
    src: &[T],
    w: usize,
    h: usize,
    radius: usize,
    border: Border<T>,
) -> Vec<T> {
    morph_cancellable(src, w, h, radius, border, true, true, &|_| false)
        .expect("uncancellable morphology")
}

/// Erode over a disk of `radius`: the offsets `(dx, dy)` with
/// `dx² + dy² <= radius²`.
pub fn disk_erode<T: Copy + PartialOrd + Send + Sync>(
    src: &[T],
    w: usize,
    h: usize,
    radius: usize,
    border: Border<T>,
) -> Vec<T> {
    morph_cancellable(src, w, h, radius, border, false, true, &|_| false)
        .expect("uncancellable morphology")
}

/// Morphology with cooperative cancellation and no partial result.
/// Once the callback returns true it must continue to return true.
#[allow(clippy::too_many_arguments)]
pub fn morph_cancellable<T, F>(
    src: &[T],
    w: usize,
    h: usize,
    radius: usize,
    border: Border<T>,
    want_max: bool,
    disk: bool,
    cancel: &F,
) -> Option<Vec<T>>
where
    T: Copy + PartialOrd + Send + Sync,
    F: Fn(bool) -> bool + Sync,
{
    if cancel(false) {
        return None;
    }
    if disk {
        return disk_morph(src, w, h, radius, border, want_max, cancel);
    }
    let n = w.saturating_mul(h);
    if radius == 0 || n == 0 || src.len() != n {
        return Some(src.to_vec());
    }
    let zero = match border {
        Border::Zero(value) => Some(value),
        Border::Clamp => None,
    };
    let mut tmp = copy_cancellable(src, cancel)?;
    tmp.par_chunks_mut(w).enumerate().for_each(|(y, out)| {
        let _ = slide_with(
            &src[y * w..(y + 1) * w],
            radius,
            zero,
            want_max,
            out,
            &mut VecDeque::new(),
            cancel,
        );
    });
    if cancel(false) {
        return None;
    }
    let parts: Vec<_> = (0..w)
        .step_by(COLUMN_BLOCK)
        .collect::<Vec<_>>()
        .into_par_iter()
        .map(|x0| {
            let x1 = (x0 + COLUMN_BLOCK).min(w);
            vertical(&tmp, w, h, x0, x1, radius, zero, want_max, cancel).map(|p| (x0, x1, p))
        })
        .collect();
    drop(tmp);
    let mut out = copy_cancellable(src, cancel)?;
    for part in parts {
        let (x0, x1, part) = part?;
        let bw = x1 - x0;
        for y in 0..h {
            if cancel(false) {
                return None;
            }
            out[y * w + x0..y * w + x1].copy_from_slice(&part[y * bw..(y + 1) * bw]);
        }
    }
    Some(out)
}

fn copy_cancellable<T: Copy, F: Fn(bool) -> bool>(src: &[T], cancel: &F) -> Option<Vec<T>> {
    let mut result = Vec::with_capacity(src.len());
    for chunk in src.chunks(4096) {
        if cancel(false) {
            return None;
        }
        result.extend_from_slice(chunk);
    }
    Some(result)
}

/// Columns per parallel block. One cache line of `u8` samples; wide enough for
/// row-contiguous reads and writes, narrow enough for small planes.
const COLUMN_BLOCK: usize = 64;

/// Dilate or erode over the union of one horizontal segment per row: at
/// vertical offset `dy` the segment half-width is `floor(sqrt(r² - dy²))`.
/// Each pass is the same sliding window as the square kernel, so the disk costs
/// `2r+1` passes and needs no radius-sized allocation.
fn disk_morph<T: Copy + PartialOrd + Send + Sync, F: Fn(bool) -> bool + Sync>(
    src: &[T],
    w: usize,
    h: usize,
    radius: usize,
    border: Border<T>,
    want_max: bool,
    cancel: &F,
) -> Option<Vec<T>> {
    let n = w.saturating_mul(h);
    if radius == 0 || n == 0 || src.len() != n {
        return Some(src.to_vec());
    }
    let zero = match border {
        Border::Zero(value) => Some(value),
        Border::Clamp => None,
    };
    // Past the diagonal reach the disk already covers every pixel, so a larger
    // radius cannot change the result. The diagonal, not the larger side, is
    // the bound: a disk of radius max(w, h) misses a far corner.
    let reach = ((w.max(h)) as f64 * std::f64::consts::SQRT_2).ceil() as usize;
    let radius = radius.min(reach);
    let r = radius as i64;
    let mut out = copy_cancellable(src, cancel)?;
    let mut tmp = copy_cancellable(src, cancel)?;
    for dy in -r..=r {
        if cancel(false) {
            return None;
        }
        let hw = (((r * r - dy * dy) as f64).sqrt()) as usize;
        tmp.par_chunks_mut(w)
            .enumerate()
            .for_each_init(VecDeque::new, |deque, (y, tmp_row)| {
                let _ = slide_with(
                    &src[y * w..(y + 1) * w],
                    hw,
                    zero,
                    want_max,
                    tmp_row,
                    deque,
                    cancel,
                );
            });
        if cancel(false) {
            return None;
        }
        out.par_chunks_mut(w).enumerate().for_each(|(y, out_row)| {
            if cancel(false) {
                return;
            }
            let sy = y as i64 + dy;
            if sy < 0 || sy >= h as i64 {
                if let Some(z) = zero {
                    for (x, o) in out_row.iter_mut().enumerate() {
                        if x.is_multiple_of(256) && cancel(false) {
                            return;
                        }
                        if (want_max && z > *o) || (!want_max && z < *o) {
                            *o = z;
                        }
                    }
                    return;
                }
            }
            let sy = sy.clamp(0, h as i64 - 1) as usize;
            let tmp_row = &tmp[sy * w..(sy + 1) * w];
            for (x, (o, &t)) in out_row.iter_mut().zip(tmp_row).enumerate() {
                if x.is_multiple_of(256) && cancel(false) {
                    return;
                }
                if (want_max && t > *o) || (!want_max && t < *o) {
                    *o = t;
                }
            }
            let _ = cancel(true);
        });
    }
    if cancel(false) {
        None
    } else {
        Some(out)
    }
}

fn slide_with<T: Copy + PartialOrd + Send + Sync, F: Fn(bool) -> bool + Sync>(
    line: &[T],
    radius: usize,
    zero: Option<T>,
    want_max: bool,
    out: &mut [T],
    deque: &mut VecDeque<(usize, T)>,
    cancel: &F,
) -> Option<()> {
    let n = line.len();
    // Cap at the line length so the padded walk stays O(n) when the radius
    // exceeds the line; duplicate and zero taps cannot change a max or min.
    let radius = radius.min(n);
    let window = 2 * radius + 1;
    let padded = n + 2 * radius;
    deque.clear();
    for p in 0..padded {
        if p.is_multiple_of(256) && cancel(false) {
            return None;
        }
        let value = sample(line, p as isize - radius as isize, zero);
        while let Some(&(_, back)) = deque.back() {
            if (want_max && back <= value) || (!want_max && back >= value) {
                deque.pop_back();
            } else {
                break;
            }
        }
        deque.push_back((p, value));
        while let Some(&(front, _)) = deque.front() {
            if front + window <= p {
                deque.pop_front();
            } else {
                break;
            }
        }
        if p + 1 >= window {
            out[p + 1 - window] = deque.front().expect("non-empty window").1;
        }
    }
    if cancel(true) {
        None
    } else {
        Some(())
    }
}

#[allow(clippy::too_many_arguments)]
fn vertical<T: Copy + PartialOrd + Send + Sync, F: Fn(bool) -> bool + Sync>(
    src: &[T],
    w: usize,
    h: usize,
    x0: usize,
    x1: usize,
    radius: usize,
    zero: Option<T>,
    want_max: bool,
    cancel: &F,
) -> Option<Vec<T>> {
    let bw = x1 - x0;
    // Cap at the column height so the padded walk stays O(h) when the radius
    // exceeds it; duplicate and zero taps cannot change a max or min.
    let radius = radius.min(h);
    let window = 2 * radius + 1;
    let padded = h + 2 * radius;
    let mut deque: Vec<VecDeque<(usize, T)>> = (0..bw).map(|_| VecDeque::new()).collect();
    let mut out = vec![src[0]; h * bw];
    for p in 0..padded {
        if cancel(false) {
            return None;
        }
        for (j, deque) in deque.iter_mut().enumerate() {
            let x = x0 + j;
            let value = sample_column(src, w, x, h, p as isize - radius as isize, zero);
            while let Some(&(_, back)) = deque.back() {
                if (want_max && back <= value) || (!want_max && back >= value) {
                    deque.pop_back();
                } else {
                    break;
                }
            }
            deque.push_back((p, value));
            while let Some(&(front, _)) = deque.front() {
                if front + window <= p {
                    deque.pop_front();
                } else {
                    break;
                }
            }
            if p + 1 >= window {
                out[(p + 1 - window) * bw + j] = deque.front().expect("non-empty window").1;
            }
        }
    }
    if cancel(true) {
        None
    } else {
        Some(out)
    }
}

#[inline]
fn sample<T: Copy>(line: &[T], index: isize, zero: Option<T>) -> T {
    let n = line.len() as isize;
    if index >= 0 && index < n {
        line[index as usize]
    } else {
        match zero {
            Some(value) => value,
            None => line[index.clamp(0, n - 1) as usize],
        }
    }
}

#[inline]
fn sample_column<T: Copy>(
    src: &[T],
    w: usize,
    x: usize,
    h: usize,
    index: isize,
    zero: Option<T>,
) -> T {
    let n = h as isize;
    if index >= 0 && index < n {
        src[index as usize * w + x]
    } else {
        match zero {
            Some(value) => value,
            None => src[index.clamp(0, n - 1) as usize * w + x],
        }
    }
}

#[cfg(test)]
mod cancellation_tests {
    use super::*;
    use std::sync::atomic::{AtomicBool, Ordering};

    #[test]
    fn morphology_cancellation_discards_partial_output() {
        let source = vec![128u8; 256 * 256];
        for disk in [false, true] {
            let stopped = AtomicBool::new(false);
            let result =
                morph_cancellable(&source, 256, 256, 4, Border::Clamp, true, disk, &|done| {
                    if done {
                        stopped.store(true, Ordering::Relaxed);
                    }
                    stopped.load(Ordering::Relaxed)
                });
            assert!(result.is_none());
            assert!(source.iter().all(|&x| x == 128));
        }
    }
}
