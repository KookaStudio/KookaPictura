//! Gaussian blur of an 8-bit coverage plane for `Selection::feather`.

use rayon::prelude::*;

/// Sigma at or above which the direct convolution is replaced by the
/// variance-matched box stack.
const BOX_STACK_SIGMA: f64 = 2.0;

/// Gaussian blur of an 8-bit plane with clamp-to-edge sampling.
///
/// The direct convolution is exact and cheap for a narrow kernel; a wide one
/// (feather radius >= 4 px) would dominate a large document's commit time, so
/// it switches to [`box_stack`].
pub(crate) fn blur(src: &[u8], w: usize, h: usize, sigma: f64) -> Vec<u8> {
    blur_impl(src, w, h, sigma, None)
}

pub(crate) fn blur_cancellable(
    src: &[u8],
    w: usize,
    h: usize,
    sigma: f64,
    job: &std::sync::Arc<pictura_core::job::JobProgress>,
) -> Vec<u8> {
    blur_impl(src, w, h, sigma, Some(job))
}

fn blur_impl(
    src: &[u8],
    w: usize,
    h: usize,
    sigma: f64,
    job: Option<&std::sync::Arc<pictura_core::job::JobProgress>>,
) -> Vec<u8> {
    if sigma < BOX_STACK_SIGMA {
        gaussian_blur(src, w, h, sigma, job)
    } else {
        box_stack(src, w, h, sigma, job)
    }
}

#[cfg(test)]
fn checkpoint(
    job: Option<&std::sync::Arc<pictura_core::job::JobProgress>>,
    stage: &'static str,
    completed: u64,
) -> bool {
    let paused = job.and_then(|job| test_support::hit(job, stage, completed));
    let stopped = job.is_some_and(|job| job.cancelled());
    if let Some(paused) = paused {
        paused.record_work(!stopped);
    }
    stopped
}

fn zeroed<T: Copy + Default>(
    len: usize,
    job: Option<&std::sync::Arc<pictura_core::job::JobProgress>>,
) -> Option<Vec<T>> {
    if job.is_none() {
        return Some(vec![T::default(); len]);
    }
    let mut out = Vec::with_capacity(len);
    while out.len() < len {
        if job.is_some_and(|job| job.cancelled()) {
            return None;
        }
        out.resize(out.len().saturating_add(4096).min(len), T::default());
    }
    Some(out)
}

/// How far, in pixels along each axis, [`blur`] reads from an output pixel:
/// past it a zero source cannot change the result.
pub(crate) fn reach(sigma: f64) -> usize {
    if sigma < BOX_STACK_SIGMA {
        (sigma * 3.0).ceil().max(1.0) as usize
    } else {
        box_widths(sigma).iter().map(|w| w / 2).sum()
    }
}

/// Direct separable truncated Gaussian, `O(radius)` per pixel.
fn gaussian_blur(
    src: &[u8],
    w: usize,
    h: usize,
    sigma: f64,
    job: Option<&std::sync::Arc<pictura_core::job::JobProgress>>,
) -> Vec<u8> {
    let radius = (sigma * 3.0).ceil().max(1.0) as isize;
    let mut kernel = Vec::with_capacity((2 * radius + 1) as usize);
    let mut sum = 0.0f64;
    for i in -radius..=radius {
        let v = (-(i * i) as f64 / (2.0 * sigma * sigma)).exp();
        kernel.push(v);
        sum += v;
    }
    for k in &mut kernel {
        *k /= sum;
    }
    // Rows are independent in each pass, so both run on every core; each
    // pixel sums the same taps in the same order either way.
    let Some(mut tmp) = zeroed::<f64>(w * h, job) else {
        return Vec::new();
    };
    tmp.par_chunks_mut(w).enumerate().for_each(|(y, row)| {
        if job.as_ref().is_some_and(|job| job.cancelled()) {
            return;
        }
        for (x, t) in row.iter_mut().enumerate() {
            #[cfg(test)]
            if x == 128 && checkpoint(job, "feather-gaussian-h", x as u64) {
                return;
            }
            if x.is_multiple_of(128) && job.as_ref().is_some_and(|job| job.cancelled()) {
                return;
            }
            let mut acc = 0.0f64;
            for (ki, i) in (-radius..=radius).enumerate() {
                let xx = (x as isize + i).clamp(0, w as isize - 1) as usize;
                acc += src[y * w + xx] as f64 * kernel[ki];
            }
            *t = acc;
        }
    });
    if job.as_ref().is_some_and(|job| job.cancelled()) {
        return Vec::new();
    }
    let Some(mut out) = zeroed::<u8>(w * h, job) else {
        return Vec::new();
    };
    out.par_chunks_mut(w).enumerate().for_each(|(y, row)| {
        if job.as_ref().is_some_and(|job| job.cancelled()) {
            return;
        }
        for (x, o) in row.iter_mut().enumerate() {
            #[cfg(test)]
            if x == 128 && checkpoint(job, "feather-gaussian-v", x as u64) {
                return;
            }
            if x.is_multiple_of(128) && job.as_ref().is_some_and(|job| job.cancelled()) {
                return;
            }
            let mut acc = 0.0f64;
            for (ki, i) in (-radius..=radius).enumerate() {
                let yy = (y as isize + i).clamp(0, h as isize - 1) as usize;
                acc += tmp[yy * w + x] * kernel[ki];
            }
            *o = acc.round().clamp(0.0, 255.0) as u8;
        }
    });
    out
}

/// Variance-matched three-box approximation of the Gaussian.
///
/// Each axis runs three moving averages whose widths `w_i` satisfy
/// `sum (w_i^2 - 1) / 12 = sigma^2`, so the ramp keeps the Gaussian's width
/// and 50 % crossing while a pixel costs `O(1)` instead of `O(sigma)`. The
/// stacked boxes stay within a few coverage levels of the truncated Gaussian
/// on a hard edge (`box_stack_tracks_the_gaussian_on_a_hard_edge`); the
/// deviation can grow for high-frequency masks. Inferred approximation.
// ponytail: three boxes; a recursive Gaussian would track the tails closer.
fn box_stack(
    src: &[u8],
    w: usize,
    h: usize,
    sigma: f64,
    job: Option<&std::sync::Arc<pictura_core::job::JobProgress>>,
) -> Vec<u8> {
    let widths = box_widths(sigma);
    let mut a = Vec::with_capacity(src.len());
    for chunk in src.chunks(4096) {
        if job.as_ref().is_some_and(|job| job.cancelled()) {
            return Vec::new();
        }
        a.extend_from_slice(chunk);
    }
    let Some(mut b) = zeroed::<u8>(a.len(), job) else {
        return Vec::new();
    };
    for &width in &widths {
        box_horizontal(&a, &mut b, w, h, width, job);
        if job.as_ref().is_some_and(|job| job.cancelled()) {
            return Vec::new();
        }
        box_vertical(&b, &mut a, w, h, width, job);
        if job.as_ref().is_some_and(|job| job.cancelled()) {
            return Vec::new();
        }
    }
    a
}

/// Three odd box widths -- the first `m` narrow, the rest two wider -- whose
/// combined variance is closest to `sigma^2`.
fn box_widths(sigma: f64) -> [usize; 3] {
    const N: f64 = 3.0;
    let ideal = (12.0 * sigma * sigma / N + 1.0).sqrt();
    let mut narrow = ideal.floor() as i64;
    if narrow % 2 == 0 {
        narrow -= 1;
    }
    let narrow = narrow.max(1);
    let wide = narrow + 2;
    let m =
        ((12.0 * sigma * sigma - N * (narrow * narrow) as f64 - 4.0 * N * narrow as f64 - 3.0 * N)
            / (-4.0 * narrow as f64 - 4.0))
            .round()
            .clamp(0.0, N) as usize;
    [0, 1, 2].map(|i| {
        if i < m {
            narrow as usize
        } else {
            wide as usize
        }
    })
}

/// One horizontal moving average of `width` taps, clamp-to-edge.
fn box_horizontal(
    src: &[u8],
    dst: &mut [u8],
    w: usize,
    h: usize,
    width: usize,
    job: Option<&std::sync::Arc<pictura_core::job::JobProgress>>,
) {
    let r = (width / 2) as isize;
    let inv = 1.0 / width as f32;
    dst[..w * h]
        .par_chunks_mut(w)
        .enumerate()
        .for_each(|(y, out)| {
            if job.as_ref().is_some_and(|job| job.cancelled()) {
                return;
            }
            let row = &src[y * w..(y + 1) * w];
            let mut sum = 0.0f32;
            for i in -r..=r {
                if (i + r) % 256 == 0 && job.as_ref().is_some_and(|job| job.cancelled()) {
                    return;
                }
                sum += f32::from(row[i.clamp(0, w as isize - 1) as usize]);
            }
            out[0] = (sum * inv).round() as u8;
            for (x, o) in out.iter_mut().enumerate().skip(1) {
                #[cfg(test)]
                if x == 128 && checkpoint(job, "feather-box-h", x as u64) {
                    return;
                }
                if x.is_multiple_of(128) && job.as_ref().is_some_and(|job| job.cancelled()) {
                    return;
                }
                let add = (x as isize + r).min(w as isize - 1) as usize;
                let sub = (x as isize - r - 1).max(0) as usize;
                sum += f32::from(row[add]) - f32::from(row[sub]);
                *o = (sum * inv).round() as u8;
            }
        });
}

/// Rows per band of [`box_vertical`]'s parallel pass.
const BAND: usize = 64;

/// One vertical moving average of `width` taps, clamp-to-edge. The running sum
/// is kept per column so rows are read sequentially; bands of rows run on
/// every core, each seeding its sums at its first row. The sums are of whole
/// numbers well inside `f32`'s exact range, so a seeded sum equals the running
/// one.
fn box_vertical(
    src: &[u8],
    dst: &mut [u8],
    w: usize,
    h: usize,
    width: usize,
    job: Option<&std::sync::Arc<pictura_core::job::JobProgress>>,
) {
    let r = (width / 2) as isize;
    let inv = 1.0 / width as f32;
    dst[..w * h]
        .par_chunks_mut(BAND * w)
        .enumerate()
        .for_each(|(band, out)| {
            if job.as_ref().is_some_and(|job| job.cancelled()) {
                return;
            }
            let top = band * BAND;
            let Some(mut sum) = zeroed::<f32>(w, job) else {
                return;
            };
            for i in -r..=r {
                if job.as_ref().is_some_and(|job| job.cancelled()) {
                    return;
                }
                let y = (top as isize + i).clamp(0, h as isize - 1) as usize;
                for (x, (s, &v)) in sum.iter_mut().zip(&src[y * w..y * w + w]).enumerate() {
                    if x.is_multiple_of(256) && job.as_ref().is_some_and(|job| job.cancelled()) {
                        return;
                    }
                    *s += f32::from(v);
                }
            }
            for (k, row) in out.chunks_exact_mut(w).enumerate() {
                #[cfg(test)]
                if k == 1 && checkpoint(job, "feather-box-v", 1) {
                    return;
                }
                if job.as_ref().is_some_and(|job| job.cancelled()) {
                    return;
                }
                let y = top + k;
                if k > 0 {
                    let add = (y as isize + r).min(h as isize - 1) as usize;
                    let sub = (y as isize - r - 1).max(0) as usize;
                    let arow = &src[add * w..add * w + w];
                    let srow = &src[sub * w..sub * w + w];
                    for (x, (s, (&a, &b))) in sum.iter_mut().zip(arow.iter().zip(srow)).enumerate()
                    {
                        if x.is_multiple_of(256) && job.as_ref().is_some_and(|job| job.cancelled())
                        {
                            return;
                        }
                        *s += f32::from(a) - f32::from(b);
                    }
                }
                for (x, (o, &s)) in row.iter_mut().zip(&sum).enumerate() {
                    if x.is_multiple_of(256) && job.as_ref().is_some_and(|job| job.cancelled()) {
                        return;
                    }
                    *o = (s * inv).round() as u8;
                }
            }
        });
}

#[cfg(test)]
pub(super) mod test_support {
    use pictura_core::job::JobProgress;
    use std::sync::Arc;
    use std::sync::{Condvar, Mutex, OnceLock, Weak};
    use std::time::Duration;

    #[derive(Default)]
    struct State {
        reached: bool,
        released: bool,
        did_work: bool,
        completed: u64,
    }

    struct Entry {
        token: usize,
        stage: &'static str,
        state: Mutex<State>,
        wake: Condvar,
    }

    fn entries() -> &'static Mutex<Vec<Weak<Entry>>> {
        static ENTRIES: OnceLock<Mutex<Vec<Weak<Entry>>>> = OnceLock::new();
        ENTRIES.get_or_init(|| Mutex::new(Vec::new()))
    }

    pub(super) struct Pause {
        entry: Arc<Entry>,
    }

    pub(super) fn pause_once(job: &Arc<JobProgress>, stage: &'static str) -> Pause {
        let entry = Arc::new(Entry {
            token: Arc::as_ptr(job) as usize,
            stage,
            state: Mutex::new(State::default()),
            wake: Condvar::new(),
        });
        let mut list = entries().lock().unwrap_or_else(|e| e.into_inner());
        list.retain(|entry| entry.strong_count() > 0);
        list.push(Arc::downgrade(&entry));
        Pause { entry }
    }

    impl Pause {
        pub(super) fn wait(&self) -> bool {
            let state = self.entry.state.lock().unwrap_or_else(|e| e.into_inner());
            let (state, _) = self
                .entry
                .wake
                .wait_timeout_while(state, Duration::from_secs(5), |s| !s.reached)
                .unwrap_or_else(|e| e.into_inner());
            state.reached
        }

        pub(super) fn release(&self) {
            let mut state = self.entry.state.lock().unwrap_or_else(|e| e.into_inner());
            state.released = true;
            self.entry.wake.notify_all();
        }

        pub(super) fn did_work(&self) -> bool {
            self.entry
                .state
                .lock()
                .unwrap_or_else(|e| e.into_inner())
                .did_work
        }

        pub(super) fn completed_units(&self) -> u64 {
            self.entry
                .state
                .lock()
                .unwrap_or_else(|e| e.into_inner())
                .completed
        }
    }

    impl Drop for Pause {
        fn drop(&mut self) {
            self.release();
        }
    }

    pub(super) struct Paused(Arc<Entry>);

    impl Paused {
        pub(super) fn record_work(self, did_work: bool) {
            self.0
                .state
                .lock()
                .unwrap_or_else(|e| e.into_inner())
                .did_work = did_work;
        }
    }

    pub(super) fn hit(
        job: &Arc<JobProgress>,
        stage: &'static str,
        completed: u64,
    ) -> Option<Paused> {
        let entry = {
            let list = entries().lock().unwrap_or_else(|e| e.into_inner());
            list.iter().filter_map(Weak::upgrade).find(|entry| {
                entry.token == Arc::as_ptr(job) as usize
                    && entry.stage == stage
                    && !entry
                        .state
                        .lock()
                        .unwrap_or_else(|e| e.into_inner())
                        .reached
            })
        }?;
        let mut state = entry.state.lock().unwrap_or_else(|e| e.into_inner());
        if state.reached {
            return None;
        }
        state.reached = true;
        state.completed = completed;
        entry.wake.notify_all();
        while !state.released {
            state = entry.wake.wait(state).unwrap_or_else(|e| e.into_inner());
        }
        drop(state);
        Some(Paused(entry))
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn feather_kernels_stop_after_started_work() {
        for (stage, sigma) in [
            ("feather-gaussian-h", 0.5),
            ("feather-gaussian-v", 0.5),
            ("feather-box-h", 4.0),
            ("feather-box-v", 4.0),
        ] {
            let token = pictura_core::job::JobProgress::new();
            let pause = test_support::pause_once(&token, stage);
            let worker_token = token.clone();
            let worker = std::thread::spawn(move || {
                let source = vec![127u8; 256 * 256];
                blur_cancellable(&source, 256, 256, sigma, &worker_token)
            });
            let reached = pause.wait();
            token.cancel();
            pause.release();
            worker.join().expect("feather worker panicked");
            assert!(reached && pause.completed_units() > 0, "{stage}");
            assert!(!pause.did_work(), "{stage}");
        }
    }

    #[test]
    fn banded_vertical_box_equals_the_window_sum() {
        let (w, h) = (37usize, 3 * BAND + 11);
        let mut state = 0x1234_5678_9abc_def1u64;
        let src: Vec<u8> = (0..w * h)
            .map(|_| {
                state ^= state << 13;
                state ^= state >> 7;
                state ^= state << 17;
                (state >> 56) as u8
            })
            .collect();
        for width in [1usize, 3, 9, 41, 301] {
            let mut fast = vec![0u8; w * h];
            box_vertical(&src, &mut fast, w, h, width, None);
            let r = (width / 2) as isize;
            for y in 0..h {
                for x in 0..w {
                    let sum: f32 = (-r..=r)
                        .map(|i| {
                            f32::from(
                                src[(y as isize + i).clamp(0, h as isize - 1) as usize * w + x],
                            )
                        })
                        .sum();
                    let want = (sum * (1.0 / width as f32)).round() as u8;
                    assert_eq!(fast[y * w + x], want, "width {width} at ({x}, {y})");
                }
            }
        }
    }
    use crate::Selection;

    #[test]
    fn box_stack_tracks_the_gaussian_on_a_hard_edge() {
        let (w, h) = (1024u32, 8u32);
        let mut step = Selection::none(w, h);
        for y in 0..h {
            for x in 0..w / 2 {
                step.data[(y * w + x) as usize] = 255;
            }
        }
        let (dw, dh) = (256u32, 256u32);
        let (cx, cy, dr) = (128.0f64, 128.0, 60.0);
        let mut disk = Selection::none(dw, dh);
        for y in 0..dh {
            for x in 0..dw {
                let (dx, dy) = (f64::from(x) - cx, f64::from(y) - cy);
                if dx * dx + dy * dy <= dr * dr {
                    disk.data[(y * dw + x) as usize] = 255;
                }
            }
        }
        let exact_of = |shape: &Selection, radius: f64| {
            gaussian_blur(
                &shape.data,
                shape.width as usize,
                shape.height as usize,
                radius / 2.0,
                None,
            )
        };
        for radius in [4.0, 8.0, 20.0, 100.0, 250.0] {
            let exact = exact_of(&step, radius);
            let fast = step.feather(radius);
            let max = max_delta(&exact, &fast.data);
            assert!(max <= 4, "step radius {radius}: max delta {max}");
            let moved = (crossing(&exact, w as usize) - crossing(&fast.data, w as usize)).abs();
            assert!(moved < 1.0, "step radius {radius}: crossing moved {moved}");
        }
        for radius in [4.0, 8.0, 20.0] {
            let exact = exact_of(&disk, radius);
            let fast = disk.feather(radius);
            let max = max_delta(&exact, &fast.data);
            assert!(max <= 6, "disk radius {radius}: max delta {max}");
        }
    }

    fn max_delta(exact: &[u8], fast: &[u8]) -> u8 {
        exact
            .iter()
            .zip(fast)
            .map(|(a, b)| a.abs_diff(*b))
            .max()
            .unwrap_or(0)
    }

    /// The x where the first row's coverage crosses 50 %, the line the marching
    /// ants trace.
    fn crossing(data: &[u8], w: usize) -> f64 {
        let row = &data[..w];
        (0..w - 1)
            .find_map(|x| {
                let (a, b) = (f64::from(row[x]), f64::from(row[x + 1]));
                ((a >= 127.5) != (b >= 127.5)).then(|| x as f64 + (127.5 - a) / (b - a))
            })
            .expect("step has a 50 % crossing")
    }

    #[test]
    fn box_stack_keeps_solid_and_empty_planes() {
        for radius in [4.0, 50.0, 250.0] {
            assert_eq!(
                Selection::all(37, 21).feather(radius),
                Selection::all(37, 21)
            );
            assert_eq!(
                Selection::none(37, 21).feather(radius),
                Selection::none(37, 21)
            );
        }
    }
}
