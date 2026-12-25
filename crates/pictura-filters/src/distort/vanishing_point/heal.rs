//! Heal: how dropped selections and strokes blend into the layer. Off
//! copies; On solves `Δf = Δsrc` inside the footprint with the destination
//! fixed around it (a Poisson blend: the source's texture, the destination's
//! colour and lighting, no seam); Luminance runs the same solve on
//! luminance only and keeps the source's chroma. *(approximation of CS6's
//! closed blend)*

use std::sync::Arc;

use pictura_core::job::JobProgress;

use super::canvas::{Canvas, Rect};

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum HealMode {
    #[default]
    Off,
    Luminance,
    On,
}

impl HealMode {
    pub fn from_i32(v: i32) -> HealMode {
        match v {
            1 => HealMode::Luminance,
            2 => HealMode::On,
            _ => HealMode::Off,
        }
    }
}

/// ponytail: a fixed Gauss-Seidel budget, started from the source shifted to
/// the border's mean, so very large footprints converge only near the border.
const SWEEPS: usize = 300;

fn luma(c: [f32; 3]) -> f32 {
    pictura_color::rec601::luma_f32(c[0], c[1], c[2])
}

/// Blend `src` (straight colour `0..=255`, alpha `0..=1`, one per pixel of
/// `rect`) into `canvas` by `mask` (`0..=1`, same layout).
pub fn blend(canvas: &mut Canvas, rect: Rect, src: &[[f32; 4]], mask: &[f32], mode: HealMode) {
    let _ = blend_impl(canvas, rect, src, mask, mode, None);
}

pub(super) fn blend_cancellable(
    canvas: &mut Canvas,
    rect: Rect,
    src: &[[f32; 4]],
    mask: &[f32],
    mode: HealMode,
) -> Option<()> {
    let job = crate::cancel::current();
    blend_impl(canvas, rect, src, mask, mode, job.as_ref())
}

fn preparation<T: Send>(
    job: Option<&Arc<JobProgress>>,
    len: usize,
    stage: &'static str,
    sample: impl Fn(usize) -> T + Sync,
) -> Option<Vec<T>> {
    if job.is_some() {
        crate::cancel::collect_indexed(len, stage, sample)
    } else {
        Some((0..len).map(sample).collect())
    }
}

fn blend_impl(
    canvas: &mut Canvas,
    rect: Rect,
    src: &[[f32; 4]],
    mask: &[f32],
    mode: HealMode,
    job: Option<&Arc<JobProgress>>,
) -> Option<()> {
    if crate::cancel::cancelled(job) {
        return None;
    }
    let (w, h) = (rect.width(), rect.height());
    let len = w.checked_mul(h)?;
    if len == 0 || src.len() != len || mask.len() != len {
        return Some(());
    }
    let cover = preparation(job, len, "vp-heal-cover", |i| {
        (mask[i] * src[i][3]).clamp(0.0, 1.0)
    })?;
    let dest = preparation(job, len, "vp-heal-dest", |i| {
        let px = canvas.get(rect.x0 + (i % w) as i32, rect.y0 + (i / w) as i32);
        [
            px[0] as f32,
            px[1] as f32,
            px[2] as f32,
            px[3] as f32 / 255.0,
        ]
    })?;
    let colour = match mode {
        HealMode::Off => preparation(job, len, "vp-heal-colour", |i| {
            [src[i][0], src[i][1], src[i][2]]
        })?,
        HealMode::On => {
            let mut out = preparation(job, len, "vp-heal-colour", |_| [0f32; 3])?;
            for channel in 0..3 {
                let s = preparation(job, len, "vp-heal-source-channel", |i| src[i][channel])?;
                let d = preparation(job, len, "vp-heal-dest-channel", |i| dest[i][channel])?;
                let f = poisson(&s, &d, &cover, w, h, job)?;
                for i in 0..len {
                    if i.is_multiple_of(1024) && crate::cancel::cancelled(job) {
                        return None;
                    }
                    out[i][channel] = f[i];
                }
            }
            out
        }
        HealMode::Luminance => {
            let s = preparation(job, len, "vp-heal-source-channel", |i| {
                luma([src[i][0], src[i][1], src[i][2]])
            })?;
            let d = preparation(job, len, "vp-heal-dest-channel", |i| {
                luma([dest[i][0], dest[i][1], dest[i][2]])
            })?;
            let f = poisson(&s, &d, &cover, w, h, job)?;
            preparation(job, len, "vp-heal-colour", |i| {
                let shift = f[i] - s[i];
                [src[i][0] + shift, src[i][1] + shift, src[i][2] + shift]
            })?
        }
    };
    for i in 0..len {
        if i.is_multiple_of(1024)
            && (crate::cancel::cancelled(job)
                || (i > 0 && crate::cancel::checkpoint(job, "vp-heal-writeback", i as u64)))
        {
            return None;
        }
        let m = cover[i];
        if m <= 0.0 {
            continue;
        }
        let d = dest[i];
        let a = d[3] + m * (1.0 - d[3]);
        let mut px = [0u8; 4];
        for c in 0..3 {
            let v = if a > 0.0 {
                (d[c] * d[3] * (1.0 - m) + colour[i][c] * m) / a
            } else {
                colour[i][c]
            };
            px[c] = v.round().clamp(0.0, 255.0) as u8;
        }
        px[3] = (a * 255.0).round().clamp(0.0, 255.0) as u8;
        canvas.set(rect.x0 + (i % w) as i32, rect.y0 + (i / w) as i32, px);
    }
    (!crate::cancel::cancelled(job)).then_some(())
}

/// Solve `Δf = Δs` where `cover > 0`, with `f = d` elsewhere and beyond the
/// rect's edge.
fn poisson(
    s: &[f32],
    d: &[f32],
    cover: &[f32],
    w: usize,
    h: usize,
    job: Option<&Arc<JobProgress>>,
) -> Option<Vec<f32>> {
    let unknown = preparation(job, cover.len(), "vp-heal-unknown", |i| cover[i] > 0.0)?;
    // Start from the source moved to the border's mean level.
    let (mut sum, mut n) = (0f64, 0usize);
    for y in 0..h {
        for x in 0..w {
            let i = y * w + x;
            if i.is_multiple_of(1024)
                && (crate::cancel::cancelled(job)
                    || (i > 0 && crate::cancel::checkpoint(job, "vp-heal-border", i as u64)))
            {
                return None;
            }
            if !unknown[i] {
                continue;
            }
            let border = x == 0
                || y == 0
                || x + 1 == w
                || y + 1 == h
                || !unknown[i - 1]
                || !unknown[i + 1]
                || !unknown[i - w]
                || !unknown[i + w];
            if border {
                sum += (d[i] - s[i]) as f64;
                n += 1;
            }
        }
    }
    let shift = if n > 0 { (sum / n as f64) as f32 } else { 0.0 };
    let mut f = preparation(job, w * h, "vp-heal-start", |i| {
        if unknown[i] {
            s[i] + shift
        } else {
            d[i]
        }
    })?;
    for sweep in 0..SWEEPS {
        if sweep > 0 && crate::cancel::checkpoint(job, "vp-heal-sweep", sweep as u64) {
            return None;
        }
        for y in 0..h {
            for x in 0..w {
                let i = y * w + x;
                if i.is_multiple_of(1024) && crate::cancel::cancelled(job) {
                    return None;
                }
                if !unknown[i] {
                    continue;
                }
                let mut acc = 0f32;
                for (nx, ny) in [
                    (x as isize - 1, y as isize),
                    (x as isize + 1, y as isize),
                    (x as isize, y as isize - 1),
                    (x as isize, y as isize + 1),
                ] {
                    // The source only guides between unknowns; a fixed
                    // neighbour (or the rect's edge) is pure boundary.
                    acc += if nx < 0 || ny < 0 || nx as usize >= w || ny as usize >= h {
                        d[i]
                    } else {
                        let j = ny as usize * w + nx as usize;
                        if unknown[j] {
                            f[j] + s[i] - s[j]
                        } else {
                            d[j]
                        }
                    };
                }
                f[i] = acc / 4.0;
            }
        }
    }
    (!crate::cancel::cancelled(job)).then_some(f)
}

#[cfg(test)]
mod tests {
    use super::*;
    use pictura_core::job;

    fn patch() -> (Canvas, Rect, Vec<[f32; 4]>, Vec<f32>) {
        const SIDE: usize = 45;
        let pixels: Vec<u8> = (0..SIDE * SIDE * 4).map(|p| (p % 196) as u8 + 30).collect();
        let canvas = Canvas::new(SIDE, SIDE, 10, 5, pixels).unwrap();
        let rect = canvas.bounds();
        let src = (0..SIDE * SIDE)
            .map(|p| [(p % 147) as f32, 63.0, 90.0, 0.75])
            .collect();
        let mask = (0..SIDE * SIDE)
            .map(|p| if p % 53 > 7 { 0.8 } else { 0.0 })
            .collect();
        (canvas, rect, src, mask)
    }

    #[test]
    fn vp_float_heal_keeps_blend_and_stops_before_publication() {
        let (canvas, rect, source, mask) = patch();
        for mode in [HealMode::Off, HealMode::On, HealMode::Luminance] {
            let mut reference = canvas.clone();
            blend(&mut reference, rect, &source, &mask, mode);
            assert_ne!(reference, canvas);
            let mut scoped = canvas.clone();
            let job = JobProgress::new();
            job::scope(&job, || {
                blend_cancellable(&mut scoped, rect, &source, &mask, mode)
            })
            .unwrap();
            assert_eq!(scoped, reference);
        }

        for (stage, mode) in [
            ("vp-heal-border", HealMode::On),
            ("vp-heal-sweep", HealMode::Luminance),
            ("vp-heal-writeback", HealMode::Off),
        ] {
            let cancelled = JobProgress::new();
            let pause = crate::cancel::test_support::pause_once(&cancelled, stage);
            let worker_job = cancelled.clone();
            let worker = std::thread::spawn(move || {
                let (mut staged, rect, source, mask) = patch();
                job::scope(&worker_job, || {
                    blend_cancellable(&mut staged, rect, &source, &mask, mode)
                })
                .map(|()| staged)
            });
            let reached = pause.wait();
            cancelled.cancel();
            pause.release();
            assert!(reached && pause.completed_units() > 0, "{stage}");
            assert!(worker.join().unwrap().is_none());
        }
    }
}
