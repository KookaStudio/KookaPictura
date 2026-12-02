//! Floating selections and the marquee, both living in a family's flat
//! space. A float is a texture placed by centre, per-axis scale (flat units
//! per texel), angle and Flip / Flop; it draws through the perspective of
//! whichever plane of its family lies under each pixel.

use std::sync::Arc;

use super::canvas::{bilinear, Canvas, Rect};
use super::geometry::P2;
use super::space::FamilyMap;

/// Straight RGBA texels.
#[derive(Clone, Debug, PartialEq)]
pub struct Texture {
    pub width: usize,
    pub height: usize,
    pub rgba: Arc<Vec<u8>>,
}

impl Texture {
    pub fn new(width: usize, height: usize, rgba: Vec<u8>) -> Option<Self> {
        (width > 0 && height > 0 && rgba.len() == width * height * 4).then(|| Texture {
            width,
            height,
            rgba: Arc::new(rgba),
        })
    }

    /// Bilinear sample at texel point `t` (texel centres at `+0.5`), alpha
    /// `0..=1`; clear outside.
    fn sample(&self, t: P2) -> [f32; 4] {
        bilinear(t, |x, y| {
            if x < 0 || y < 0 || x as usize >= self.width || y as usize >= self.height {
                return [0; 4];
            }
            let i = (y as usize * self.width + x as usize) * 4;
            [
                self.rgba[i],
                self.rgba[i + 1],
                self.rgba[i + 2],
                self.rgba[i + 3],
            ]
        })
    }
}

#[derive(Clone, Debug, PartialEq)]
pub struct Floating {
    pub tex: Texture,
    /// The family's root plane, and the plane the float was placed in.
    pub family: usize,
    pub home: usize,
    pub centre: P2,
    pub scale: P2,
    pub angle: f64,
    pub flip: bool,
    pub flop: bool,
}

impl Floating {
    fn half(&self) -> P2 {
        (self.tex.width as f64 / 2.0, self.tex.height as f64 / 2.0)
    }

    /// Texel point → flat point.
    pub fn to_flat(&self, t: P2) -> P2 {
        let (hx, hy) = self.half();
        let mut d = (t.0 - hx, t.1 - hy);
        if self.flip {
            d.0 = -d.0;
        }
        if self.flop {
            d.1 = -d.1;
        }
        let d = (d.0 * self.scale.0, d.1 * self.scale.1);
        let (s, c) = self.angle.sin_cos();
        (
            self.centre.0 + d.0 * c - d.1 * s,
            self.centre.1 + d.0 * s + d.1 * c,
        )
    }

    /// Flat point → texel point.
    pub fn to_texel(&self, f: P2) -> Option<P2> {
        if self.scale.0.abs() < 1e-9 || self.scale.1.abs() < 1e-9 {
            return None;
        }
        let (s, c) = self.angle.sin_cos();
        let (dx, dy) = (f.0 - self.centre.0, f.1 - self.centre.1);
        let mut d = (
            (dx * c + dy * s) / self.scale.0,
            (-dx * s + dy * c) / self.scale.1,
        );
        if self.flip {
            d.0 = -d.0;
        }
        if self.flop {
            d.1 = -d.1;
        }
        let (hx, hy) = self.half();
        Some((d.0 + hx, d.1 + hy))
    }

    /// The texture's corners in flat space, texel order (0,0) (w,0) (w,h) (0,h).
    pub fn flat_corners(&self) -> [P2; 4] {
        let (w, h) = (self.tex.width as f64, self.tex.height as f64);
        [(0.0, 0.0), (w, 0.0), (w, h), (0.0, h)].map(|t| self.to_flat(t))
    }
}

/// A marquee: an axis-aligned rect `a`–`b` in a family's flat space.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Marquee {
    pub family: usize,
    pub home: usize,
    pub a: P2,
    pub b: P2,
}

impl Marquee {
    pub fn min(&self) -> P2 {
        (self.a.0.min(self.b.0), self.a.1.min(self.b.1))
    }

    pub fn max(&self) -> P2 {
        (self.a.0.max(self.b.0), self.a.1.max(self.b.1))
    }

    pub fn contains(&self, f: P2) -> bool {
        let (lo, hi) = (self.min(), self.max());
        f.0 >= lo.0 && f.0 <= hi.0 && f.1 >= lo.1 && f.1 <= hi.1
    }

    pub fn corners(&self) -> [P2; 4] {
        let (lo, hi) = (self.min(), self.max());
        [lo, (hi.0, lo.1), hi, (lo.0, hi.1)]
    }
}

/// A flat polygon's outline in the image, its edges sampled so they bend
/// across hinges.
pub fn outline(map: &FamilyMap, corners: &[P2; 4], prefer: Option<usize>) -> Vec<P2> {
    outline_impl(map, corners, prefer, false).unwrap_or_default()
}

fn outline_impl(
    map: &FamilyMap,
    corners: &[P2; 4],
    prefer: Option<usize>,
    scoped: bool,
) -> Option<Vec<P2>> {
    const STEPS: usize = 24;
    let mut out = Vec::with_capacity(4 * STEPS + 1);
    for k in 0..4 {
        let (a, b) = (corners[k], corners[(k + 1) % 4]);
        for i in 0..STEPS {
            let t = i as f64 / STEPS as f64;
            let flat = (a.0 + (b.0 - a.0) * t, a.1 + (b.1 - a.1) * t);
            let projected = if scoped {
                map.to_image_cancellable(flat, prefer)?
            } else {
                map.to_image(flat, prefer)
            };
            if let Some(p) = projected {
                out.push(p);
            }
        }
    }
    if let Some(&first) = out.first() {
        out.push(first);
    }
    Some(out)
}

/// The pixels a flat polygon may cover: its outline's bounding box, padded.
pub fn footprint(map: &FamilyMap, corners: &[P2; 4], prefer: Option<usize>) -> Rect {
    bounded_outline(outline(map, corners, prefer), map.image_bounds())
}

pub(super) fn footprint_cancellable(
    map: &FamilyMap,
    corners: &[P2; 4],
    prefer: Option<usize>,
) -> Option<Rect> {
    let points = outline_impl(map, corners, prefer, true)?;
    Some(bounded_outline(points, map.image_bounds_cancellable()?))
}

fn bounded_outline(points: Vec<P2>, planes: [f64; 4]) -> Rect {
    let mut b = [
        f64::INFINITY,
        f64::INFINITY,
        f64::NEG_INFINITY,
        f64::NEG_INFINITY,
    ];
    for p in points {
        b = [b[0].min(p.0), b[1].min(p.1), b[2].max(p.0), b[3].max(p.1)];
    }
    // The polygon may bulge past its sampled outline where it wraps.
    let b = [
        b[0].max(planes[0]),
        b[1].max(planes[1]),
        b[2].min(planes[2]),
        b[3].min(planes[3]),
    ];
    Rect::around(b, 2)
}

/// What the float puts down over `rect`: the colour per pixel and its cover
/// (texel alpha folded in, times Opacity and the Feather ramp).
pub fn render(
    map: &FamilyMap,
    f: &Floating,
    feather: f64,
    opacity: f64,
    rect: Rect,
) -> (Vec<[f32; 4]>, Vec<f32>) {
    render_impl(map, f, feather, opacity, rect, None).unwrap_or_default()
}

pub(super) fn render_cancellable(
    map: &FamilyMap,
    f: &Floating,
    feather: f64,
    opacity: f64,
    rect: Rect,
) -> Option<(Vec<[f32; 4]>, Vec<f32>)> {
    let job = crate::cancel::current();
    render_impl(map, f, feather, opacity, rect, job.as_ref())
}

fn render_impl(
    map: &FamilyMap,
    f: &Floating,
    feather: f64,
    opacity: f64,
    rect: Rect,
    job: Option<&std::sync::Arc<pictura_core::job::JobProgress>>,
) -> Option<(Vec<[f32; 4]>, Vec<f32>)> {
    if crate::cancel::cancelled(job) {
        return None;
    }
    let (w, h) = (rect.width(), rect.height());
    let len = w.checked_mul(h)?;
    let (mut src, mut mask) = if job.is_some() {
        (
            crate::cancel::collect_indexed(len, "vp-float-allocate", |_| [0f32; 4])?,
            crate::cancel::collect_indexed(len, "vp-float-mask-allocate", |_| 0f32)?,
        )
    } else {
        (vec![[0f32; 4]; len], vec![0f32; len])
    };
    let (tw, th) = (f.tex.width as f64, f.tex.height as f64);
    let unit = f.scale.0.abs().min(f.scale.1.abs()).max(1e-9);
    for y in 0..h {
        for x in 0..w {
            let i = y * w + x;
            if i.is_multiple_of(256)
                && (crate::cancel::cancelled(job)
                    || (i > 0 && crate::cancel::checkpoint(job, "vp-float-raster", i as u64)))
            {
                return None;
            }
            let p = (
                (rect.x0 + x as i32) as f64 + 0.5,
                (rect.y0 + y as i32) as f64 + 0.5,
            );
            let located = if job.is_some() {
                map.locate_cancellable(p, Some(f.home))?
            } else {
                map.locate(p, Some(f.home))
            };
            let Some((_, flat)) = located else {
                continue;
            };
            let Some(t) = f.to_texel(flat) else {
                continue;
            };
            if t.0 < 0.0 || t.1 < 0.0 || t.0 > tw || t.1 > th {
                continue;
            }
            let texel = f.tex.sample(t);
            let edge = t.0.min(tw - t.0).min(t.1).min(th - t.1) * unit;
            let ramp = if feather > 0.0 {
                (edge / feather).clamp(0.0, 1.0)
            } else {
                1.0
            };
            src[i] = texel;
            mask[i] = (ramp * opacity) as f32;
        }
    }
    (!crate::cancel::cancelled(job)).then_some((src, mask))
}

pub(super) fn pad_cancellable(
    rect: Rect,
    src: &[[f32; 4]],
    mask: &[f32],
) -> Option<(Rect, Vec<[f32; 4]>, Vec<f32>)> {
    let job = crate::cancel::current();
    let (width, height) = (rect.width(), rect.height());
    let expanded = Rect {
        x0: rect.x0.checked_sub(1)?,
        y0: rect.y0.checked_sub(1)?,
        x1: rect.x1.checked_add(1)?,
        y1: rect.y1.checked_add(1)?,
    };
    let stride = width.checked_add(2)?;
    let len = stride.checked_mul(height.checked_add(2)?)?;
    let mut pixels = crate::cancel::collect_indexed(len, "vp-float-pad-pixels", |_| [0f32; 4])?;
    let mut coverage = crate::cancel::collect_indexed(len, "vp-float-pad-mask", |_| 0f32)?;
    for y in 0..height {
        let start = y * width;
        let dest = (y + 1) * stride + 1;
        for x in (0..width).step_by(1024) {
            let done = start + x;
            if crate::cancel::cancelled(job.as_ref())
                || (done > 0
                    && crate::cancel::checkpoint(job.as_ref(), "vp-float-pad-copy", done as u64))
            {
                return None;
            }
            let count = (width - x).min(1024);
            pixels[dest + x..dest + x + count].copy_from_slice(&src[start + x..start + x + count]);
            coverage[dest + x..dest + x + count]
                .copy_from_slice(&mask[start + x..start + x + count]);
        }
    }
    (!crate::cancel::cancelled(job.as_ref())).then_some((expanded, pixels, coverage))
}

/// The pixels under a marquee as a texture, one texel per flat unit:
/// `offset` shifts where they are read from (Source fills).
pub fn lift(map: &FamilyMap, m: &Marquee, canvas: &Canvas, offset: P2) -> Option<Texture> {
    let (lo, hi) = (m.min(), m.max());
    let (w, h) = (
        (hi.0 - lo.0).round() as usize,
        (hi.1 - lo.1).round() as usize,
    );
    if w == 0 || h == 0 || w * h > 64 << 20 {
        return None;
    }
    let mut rgba = vec![0u8; w * h * 4];
    for y in 0..h {
        for x in 0..w {
            let f = (
                lo.0 + x as f64 + 0.5 + offset.0,
                lo.1 + y as f64 + 0.5 + offset.1,
            );
            let Some(p) = map.to_image(f, Some(m.home)) else {
                continue;
            };
            // Pixels outside the family read clear.
            if map.locate(p, Some(m.home)).is_none() {
                continue;
            }
            let s = canvas.sample(p);
            let i = (y * w + x) * 4;
            for c in 0..3 {
                rgba[i + c] = s[c].round().clamp(0.0, 255.0) as u8;
            }
            rgba[i + 3] = (s[3] * 255.0).round().clamp(0.0, 255.0) as u8;
        }
    }
    Texture::new(w, h, rgba)
}

#[cfg(test)]
mod tests {
    use super::*;
    use pictura_core::job::{self, JobProgress};

    #[test]
    fn vp_float_render_and_padding_stop_after_work() {
        let mut planes = super::super::planes::VpPlanes::new(120, 100);
        planes.add([(5.0, 5.0), (110.0, 5.0), (110.0, 95.0), (5.0, 95.0)]);
        let map = FamilyMap::new(&planes, 0).unwrap();
        let (_, centre) = map.locate((60.0, 52.0), Some(0)).unwrap();
        let texture = Texture::new(64, 64, [177, 115, 59, 222].repeat(64 * 64)).unwrap();
        let float = Floating {
            tex: texture,
            family: 0,
            home: 0,
            centre,
            scale: (1.0, 1.0),
            angle: 0.27,
            flip: false,
            flop: false,
        };
        let rect = Rect {
            x0: 0,
            y0: 0,
            x1: 120,
            y1: 100,
        };
        let reference = render(&map, &float, 2.0, 0.7, rect);
        assert!(reference.1.iter().any(|&v| v > 0.65));
        let active = JobProgress::new();
        let actual_footprint = job::scope(&active, || {
            footprint_cancellable(&map, &float.flat_corners(), Some(0))
        });
        assert_eq!(
            actual_footprint,
            Some(footprint(&map, &float.flat_corners(), Some(0)))
        );
        let actual =
            job::scope(&active, || render_cancellable(&map, &float, 2.0, 0.7, rect)).unwrap();
        assert_eq!(actual, reference);
        let (expanded, pixels, mask) =
            job::scope(&active, || pad_cancellable(rect, &actual.0, &actual.1)).unwrap();
        assert_eq!(expanded.width(), rect.width() + 2);
        for y in 0..rect.height() {
            let at = (y + 1) * expanded.width() + 1;
            let source = y * rect.width();
            assert_eq!(
                pixels[at..at + rect.width()],
                actual.0[source..source + rect.width()]
            );
            assert_eq!(
                mask[at..at + rect.width()],
                actual.1[source..source + rect.width()]
            );
            assert_eq!(mask[at - 1], 0.0);
            assert_eq!(mask[at + rect.width()], 0.0);
        }

        for stage in ["vp-float-allocate", "vp-float-raster", "vp-float-pad-copy"] {
            let cancelled = JobProgress::new();
            let pause = crate::cancel::test_support::pause_once(&cancelled, stage);
            let worker_job = cancelled.clone();
            let (worker_map, worker_float) = (map.clone(), float.clone());
            let worker = std::thread::spawn(move || {
                job::scope(&worker_job, || {
                    let (pixels, mask) =
                        render_cancellable(&worker_map, &worker_float, 2.0, 0.7, rect)?;
                    pad_cancellable(rect, &pixels, &mask)
                })
            });
            let reached = pause.wait();
            cancelled.cancel();
            pause.release();
            assert!(reached && pause.completed_units() > 0, "{stage}");
            assert!(worker.join().unwrap().is_none());
        }
    }
}
