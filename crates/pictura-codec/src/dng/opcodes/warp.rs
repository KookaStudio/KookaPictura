//! The lens corrections: `WarpRectilinear`, `WarpFisheye` and
//! `FixVignetteRadial`. Positions are pixel centres, normalized by the
//! largest distance from the optical centre to a corner of the bounds.
//! `ponytail:` warps sample bilinearly; Adobe's kernels are not published.

use rayon::prelude::*;

use super::{Image, Reader, Rect, Sample};
use crate::dng::invalid;
use crate::error::PsdError;

/// The most planes a warp may carry parameters for.
const MAX_WARP_PLANES: usize = 4;

/// The optical centre in pixels and the normalizing distance.
fn centre(bounds: Rect, cx: f64, cy: f64) -> (f64, f64, f64) {
    let (l, t) = (bounds.left as f64, bounds.top as f64);
    let (r, b) = (bounds.right as f64, bounds.bottom as f64);
    let (x, y) = (l + cx * (r - l), t + cy * (b - t));
    let m = [(l, t), (r, t), (l, b), (r, b)]
        .iter()
        .map(|&(px, py)| (px - x).hypot(py - y))
        .fold(0.0, f64::max);
    (x, y, m)
}

pub(super) struct Vignette {
    k: [f64; 5],
    cx: f64,
    cy: f64,
}

impl Vignette {
    pub(super) fn read(p: &mut Reader) -> Result<Vignette, PsdError> {
        let mut k = [0.0; 5];
        for v in &mut k {
            *v = p.f64()?;
        }
        Ok(Vignette {
            k,
            cx: p.f64()?,
            cy: p.f64()?,
        })
    }

    pub(super) fn apply<T: Sample>(&self, samples: &mut [T], image: Image, bounds: Rect) {
        let b = bounds.intersect(Rect::full(image.width, image.height));
        let (cx, cy, m) = centre(b, self.cx, self.cy);
        if b.is_empty() || m <= 0.0 || m.is_nan() {
            return;
        }
        let spp = image.spp;
        samples
            .par_chunks_mut(image.width * spp)
            .enumerate()
            .skip(b.top)
            .take(b.height())
            .for_each(|(y, row)| {
                let dy = (y as f64 + 0.5 - cy) / m;
                for x in b.left..b.right {
                    let dx = (x as f64 + 0.5 - cx) / m;
                    let r2 = dx * dx + dy * dy;
                    let g = 1.0 + self.k.iter().rev().fold(0.0, |acc, &k| (acc + k) * r2);
                    for s in &mut row[x * spp..][..spp] {
                        *s = T::from_unit(s.unit() * g);
                    }
                }
            });
    }
}

pub(super) struct Warp {
    fisheye: bool,
    /// Per plane: `kr0..kr3, kt0, kt1` (rectilinear) or `kr0..kr3` (fisheye).
    planes: Vec<[f64; 6]>,
    cx: f64,
    cy: f64,
}

impl Warp {
    pub(super) fn read(p: &mut Reader, fisheye: bool) -> Result<Warp, PsdError> {
        let n = p.usize()?;
        if n == 0 || n > MAX_WARP_PLANES {
            return Err(invalid("warp plane count"));
        }
        let terms = if fisheye { 4 } else { 6 };
        let mut planes = vec![[0.0; 6]; n];
        for plane in &mut planes {
            for v in &mut plane[..terms] {
                *v = p.f64()?;
            }
        }
        Ok(Warp {
            fisheye,
            planes,
            cx: p.f64()?,
            cy: p.f64()?,
        })
    }

    /// Where the output pixel at normalized offset `(dx, dy)` samples from,
    /// as a normalized offset.
    fn source(&self, k: &[f64; 6], dx: f64, dy: f64) -> (f64, f64) {
        let r2 = dx * dx + dy * dy;
        if self.fisheye {
            let r = r2.sqrt();
            if r == 0.0 {
                return (0.0, 0.0);
            }
            let t = r.atan();
            let t2 = t * t;
            let rs = t * (k[0] + t2 * (k[1] + t2 * (k[2] + t2 * k[3])));
            return (rs / r * dx, rs / r * dy);
        }
        let f = k[0] + r2 * (k[1] + r2 * (k[2] + r2 * k[3]));
        let (kt0, kt1) = (k[4], k[5]);
        (
            f * dx + 2.0 * kt0 * dx * dy + kt1 * (r2 + 2.0 * dx * dx),
            f * dy + 2.0 * kt1 * dx * dy + kt0 * (r2 + 2.0 * dy * dy),
        )
    }

    /// The warped copy of `samples`; pixels outside the bounds are kept.
    pub(super) fn apply<T: Sample>(
        &self,
        samples: &[T],
        image: Image,
        bounds: Rect,
    ) -> Result<Vec<T>, PsdError> {
        let spp = image.spp;
        if self.planes.len() != 1 && self.planes.len() != spp {
            return Err(invalid("warp planes do not match the image"));
        }
        let mut out = samples.to_vec();
        let b = bounds.intersect(Rect::full(image.width, image.height));
        let (cx, cy, m) = centre(b, self.cx, self.cy);
        if b.is_empty() || m <= 0.0 || m.is_nan() {
            return Ok(out);
        }
        let sample = |sx: f64, sy: f64, p: usize| {
            let fx = (sx - 0.5).clamp(b.left as f64, (b.right - 1) as f64);
            let fy = (sy - 0.5).clamp(b.top as f64, (b.bottom - 1) as f64);
            let (x0, y0) = (fx.floor() as usize, fy.floor() as usize);
            let (x1, y1) = ((x0 + 1).min(b.right - 1), (y0 + 1).min(b.bottom - 1));
            let (tx, ty) = (fx - x0 as f64, fy - y0 as f64);
            let at = |x: usize, y: usize| samples[(y * image.width + x) * spp + p].unit();
            let top = at(x0, y0) * (1.0 - tx) + at(x1, y0) * tx;
            let bottom = at(x0, y1) * (1.0 - tx) + at(x1, y1) * tx;
            T::from_unit(top * (1.0 - ty) + bottom * ty)
        };
        out.par_chunks_mut(image.width * spp)
            .enumerate()
            .skip(b.top)
            .take(b.height())
            .for_each(|(y, row)| {
                let dy = (y as f64 + 0.5 - cy) / m;
                for x in b.left..b.right {
                    let dx = (x as f64 + 0.5 - cx) / m;
                    for p in 0..spp {
                        let k = &self.planes[p.min(self.planes.len() - 1)];
                        let (sx, sy) = self.source(k, dx, dy);
                        row[x * spp + p] = sample(cx + m * sx, cy + m * sy, p);
                    }
                }
            });
        Ok(out)
    }
}
