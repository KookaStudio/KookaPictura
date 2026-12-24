//! Filter ▸ Adaptive Wide Angle (#346, `FILT-094`). Adobe's projection and
//! solver are closed; this follows the published method the filter is known
//! to build on (Carroll, Agrawala, Agarwala, "Optimizing Content-Preserving
//! Projections for Wide-Angle Images", SIGGRAPH 2009). The layer is mapped to
//! the viewing sphere by a lens model, projected stereographically, and a
//! coarse mesh is solved so each constraint's great circle comes out
//! straight. *(approximation: behavioural parity only)*
//!
//! Auto is Perspective with a lens profile's radial distortion undone first
//! (`AwaParams::distortion`).
//!
//! ponytail: no Panorama correction (it needs Photomerge's metadata), and no
//! GPU path.

mod constraints_file;
mod render;
mod solve;
#[cfg(test)]
mod tests;

use std::f64::consts::{FRAC_PI_2, PI};
use std::sync::Arc;

use pictura_core::PixelBuffer;

use crate::{validate, FilterError};

pub use constraints_file::{awa_constraints_from_text, awa_constraints_to_text};
pub use render::AwaSource;

/// The 35 mm full-frame diagonal, in millimetres.
const FULL_FRAME_DIAGONAL: f64 = 43.27;
/// Coarse (solved) cells across the layer's longer side.
const COARSE_CELLS: f64 = 48.0;
/// The largest fine (rendered) cell, in layer pixels.
const FINE_CELL: f64 = 16.0;
/// How far past its 90° rim a fisheye's mesh is extrapolated; pixels that
/// land past the rim are discarded, so the rim itself stays sharp.
const FISHEYE_LIMIT: f64 = 0.9 * PI;

/// The projection the source layer was shot with.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum AwaCorrection {
    /// Equidistant fisheye: the off-axis angle grows linearly with radius.
    Fisheye,
    /// Rectilinear: straight scene lines are straight in the source.
    Perspective,
    /// A 2:1 equirectangular 360° panorama.
    FullSpherical,
}

/// What a constraint's output line must do besides being straight.
#[derive(Debug, Clone, Copy, PartialEq)]
pub enum AwaOrientation {
    Unfixed,
    Horizontal,
    Vertical,
    /// At this angle in radians, `atan2(dy, dx)` in output pixels (y down).
    Fixed(f64),
}

/// A user-drawn constraint: two points for a line, three or more corners for
/// a polygon, each as a fraction of the layer's width and height.
#[derive(Debug, Clone, PartialEq)]
pub struct AwaConstraint {
    pub points: Vec<[f64; 2]>,
    pub polygon: bool,
    pub orientation: AwaOrientation,
}

impl AwaConstraint {
    /// The constraint as one list of doubles, the Smart Filter record's
    /// layout: `[polygon, orientation, angle, x0, y0, x1, y1, …]` with
    /// orientation 0 Unfixed, 1 Horizontal, 2 Vertical, 3 Fixed (`angle` in
    /// radians, 0 otherwise).
    pub fn to_record(&self) -> Vec<f64> {
        let (code, angle) = match self.orientation {
            AwaOrientation::Unfixed => (0.0, 0.0),
            AwaOrientation::Horizontal => (1.0, 0.0),
            AwaOrientation::Vertical => (2.0, 0.0),
            AwaOrientation::Fixed(a) => (3.0, a),
        };
        let mut out = vec![f64::from(u8::from(self.polygon)), code, angle];
        out.extend(self.points.iter().flatten());
        out
    }

    /// A constraint from [`Self::to_record`]'s layout; `None` for an unknown
    /// code, an odd coordinate count, a line without exactly two points, a
    /// polygon with fewer than three, or a polygon with an orientation.
    pub fn from_record(record: &[f64]) -> Option<Self> {
        let [polygon, code, angle, coords @ ..] = record else {
            return None;
        };
        if coords.len() % 2 != 0 || coords.iter().any(|v| !v.is_finite()) {
            return None;
        }
        let polygon = match *polygon {
            0.0 => false,
            1.0 => true,
            _ => return None,
        };
        let orientation = match *code {
            0.0 => AwaOrientation::Unfixed,
            1.0 => AwaOrientation::Horizontal,
            2.0 => AwaOrientation::Vertical,
            3.0 if angle.is_finite() => AwaOrientation::Fixed(*angle),
            _ => return None,
        };
        let points: Vec<[f64; 2]> = coords.as_chunks::<2>().0.to_vec();
        let valid = if polygon {
            points.len() >= 3 && orientation == AwaOrientation::Unfixed
        } else {
            points.len() == 2
        };
        valid.then_some(Self {
            points,
            polygon,
            orientation,
        })
    }
}

/// Everything the commit needs. `scale` is a fraction (1.0 = 100 %),
/// `offset` a fraction of the layer size. `distortion` is Auto's lens
/// profile polynomial on the layer's half-diagonal, `LensModel::distortion`'s
/// convention: an undistorted point at radius `r` shows source radius
/// `r · (1 + c1 r + … + c6 r⁶)`. Only Perspective applies it.
#[derive(Debug, Clone, PartialEq)]
pub struct AwaParams {
    pub correction: AwaCorrection,
    pub scale: f64,
    pub focal_length: f64,
    pub crop_factor: f64,
    pub offset: [f64; 2],
    pub constraints: Arc<Vec<AwaConstraint>>,
    pub distortion: [f64; 6],
}

impl Default for AwaParams {
    fn default() -> Self {
        Self {
            correction: AwaCorrection::Fisheye,
            scale: 1.0,
            // A normal lens (43.27 mm equivalent) at CS6's opening crop.
            focal_length: 75.91,
            crop_factor: 0.57,
            offset: [0.0; 2],
            constraints: Arc::default(),
            distortion: [0.0; 6],
        }
    }
}

/// The lens model: source pixels to directions on the viewing sphere and
/// back, and the base (stereographic) projection.
#[derive(Debug, Clone, Copy)]
struct Lens {
    correction: AwaCorrection,
    /// Focal length in pixels.
    f: f64,
    w: f64,
    h: f64,
    /// Perspective only; all zero is no distortion.
    distortion: [f64; 6],
}

impl Lens {
    fn new(params: &AwaParams, w: f64, h: f64) -> Self {
        let mm = params.focal_length * params.crop_factor;
        let distortion = if params.correction == AwaCorrection::Perspective {
            params.distortion
        } else {
            [0.0; 6]
        };
        Self {
            correction: params.correction,
            f: (mm / FULL_FRAME_DIAGONAL * w.hypot(h)).max(1e-6),
            w,
            h,
            distortion,
        }
    }

    fn centre(&self) -> [f64; 2] {
        [self.w / 2.0, self.h / 2.0]
    }

    /// The source radius (pixels) an undistorted radius `r` shows.
    fn distort(&self, r: f64) -> f64 {
        let half = self.w.hypot(self.h) / 2.0;
        let u = r / half;
        let poly = self
            .distortion
            .iter()
            .rev()
            .fold(0.0, |acc, c| (acc + c) * u);
        r * (1.0 + poly)
    }

    /// The undistorted radius source radius `r` shows: Newton's method on
    /// [`Self::distort`], from `r`.
    fn undistort(&self, r: f64) -> f64 {
        if self.distortion == [0.0; 6] || r <= 0.0 {
            return r;
        }
        let mut x = r;
        for _ in 0..32 {
            let fx = self.distort(x) - r;
            let h = (x * 1e-6).max(1e-9);
            let slope = (self.distort(x + h) - self.distort(x - h)) / (2.0 * h);
            if slope.abs() < 1e-12 {
                break;
            }
            let next = (x - fx / slope).max(0.0);
            if (next - x).abs() < 1e-10 * r.max(1.0) {
                return next;
            }
            x = next;
        }
        x
    }

    /// Source point `p` moved to where an undistorted lens would show it.
    fn undistorted(&self, p: [f64; 2]) -> [f64; 2] {
        self.radial(p, |r| self.undistort(r))
    }

    fn radial(&self, p: [f64; 2], f: impl Fn(f64) -> f64) -> [f64; 2] {
        let c = self.centre();
        let (dx, dy) = (p[0] - c[0], p[1] - c[1]);
        let r = dx.hypot(dy);
        if r < 1e-12 || self.distortion == [0.0; 6] {
            return p;
        }
        let k = f(r) / r;
        [c[0] + dx * k, c[1] + dy * k]
    }

    /// The direction source point `p` sees; `None` past a fisheye's 90°.
    fn dir(&self, p: [f64; 2]) -> Option<[f64; 3]> {
        let c = self.centre();
        let (dx, dy) = (p[0] - c[0], p[1] - c[1]);
        match self.correction {
            AwaCorrection::Perspective => {
                let u = self.undistorted(p);
                Some(normalize([u[0] - c[0], u[1] - c[1], self.f]))
            }
            AwaCorrection::Fisheye => {
                let r = dx.hypot(dy);
                let theta = r / self.f;
                if theta > FRAC_PI_2 + 1e-9 {
                    return None;
                }
                if r < 1e-12 {
                    return Some([0.0, 0.0, 1.0]);
                }
                let s = theta.sin() / r;
                Some([dx * s, dy * s, theta.cos()])
            }
            AwaCorrection::FullSpherical => {
                let lon = (p[0] / self.w - 0.5) * 2.0 * PI;
                let lat = (0.5 - p[1] / self.h) * PI;
                Some([lat.cos() * lon.sin(), -lat.sin(), lat.cos() * lon.cos()])
            }
        }
    }

    /// The source point that sees direction `v`, if the lens covers it.
    fn source(&self, v: [f64; 3]) -> Option<[f64; 2]> {
        let c = self.centre();
        match self.correction {
            AwaCorrection::Perspective => (v[2] > 1e-9).then(|| {
                let u = [c[0] + self.f * v[0] / v[2], c[1] + self.f * v[1] / v[2]];
                self.radial(u, |r| self.distort(r))
            }),
            AwaCorrection::Fisheye => {
                let theta = v[2].clamp(-1.0, 1.0).acos();
                if theta > FRAC_PI_2 + 1e-9 {
                    return None;
                }
                let s = v[0].hypot(v[1]);
                if s < 1e-15 {
                    return Some(c);
                }
                let r = self.f * theta / s;
                Some([c[0] + v[0] * r, c[1] + v[1] * r])
            }
            AwaCorrection::FullSpherical => {
                let lon = v[0].atan2(v[2]);
                let lat = (-v[1]).clamp(-1.0, 1.0).asin();
                Some([(lon / (2.0 * PI) + 0.5) * self.w, (0.5 - lat / PI) * self.h])
            }
        }
    }

    /// Whether a fisheye source point lies past 90°, outside the picture.
    fn clipped(&self, p: [f64; 2]) -> bool {
        let c = self.centre();
        self.correction == AwaCorrection::Fisheye
            && (p[0] - c[0]).hypot(p[1] - c[1]) / self.f > FRAC_PI_2 + 1e-9
    }

    /// The base projection of source point `p`: stereographic with unit
    /// magnification at the centre (a fisheye extrapolated past its rim up to
    /// `FISHEYE_LIMIT`), or the equirectangular picture itself for Full
    /// Spherical.
    fn base(&self, p: [f64; 2]) -> [f64; 2] {
        let c = self.centre();
        let p = self.undistorted(p);
        let (dx, dy) = (p[0] - c[0], p[1] - c[1]);
        let r = dx.hypot(dy);
        let theta = match self.correction {
            AwaCorrection::FullSpherical => return p,
            AwaCorrection::Fisheye => (r / self.f).min(FISHEYE_LIMIT),
            AwaCorrection::Perspective => (r / self.f).atan(),
        };
        if r < 1e-12 {
            return c;
        }
        let k = 2.0 * self.f * (theta / 2.0).tan() / r;
        [c[0] + dx * k, c[1] + dy * k]
    }
}

fn normalize(v: [f64; 3]) -> [f64; 3] {
    let n = (v[0] * v[0] + v[1] * v[1] + v[2] * v[2]).sqrt();
    [v[0] / n, v[1] / n, v[2] / n]
}

fn dot(a: [f64; 3], b: [f64; 3]) -> f64 {
    a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
}

/// The great circle from source point `a` to `b`, sampled about every `step`
/// source pixels; `None` when it cannot be computed.
fn trace_arc(
    lens: &Lens,
    a: [f64; 2],
    b: [f64; 2],
    step: f64,
    job: Option<&std::sync::Arc<pictura_core::job::JobProgress>>,
) -> Option<Vec<[f64; 2]>> {
    if (a[0] - b[0]).hypot(a[1] - b[1]) < 0.5 {
        return None;
    }
    let (va, vb) = (lens.dir(a)?, lens.dir(b)?);
    let omega = dot(va, vb).clamp(-1.0, 1.0).acos();
    if !(1e-9..PI - 1e-3).contains(&omega) {
        return None;
    }
    let reach = (a[0] - b[0]).hypot(a[1] - b[1]).max(omega * lens.f);
    let n = ((reach / step).ceil() as usize).clamp(8, 512);
    let sin = omega.sin();
    let mut out: Vec<[f64; 2]> = Vec::with_capacity(n + 1);
    for k in 0..=n {
        if k.is_multiple_of(32) && crate::cancel::cancelled(job) {
            return None;
        }
        let t = k as f64 / n as f64;
        let (ka, kb) = (((1.0 - t) * omega).sin() / sin, (t * omega).sin() / sin);
        let v = [
            ka * va[0] + kb * vb[0],
            ka * va[1] + kb * vb[1],
            ka * va[2] + kb * vb[2],
        ];
        let Some(p) = lens.source(v) else {
            continue;
        };
        if !(-1e-6..=lens.w + 1e-6).contains(&p[0]) || !(-1e-6..=lens.h + 1e-6).contains(&p[1]) {
            continue;
        }
        if lens.correction == AwaCorrection::FullSpherical {
            if let Some(last) = out.last() {
                if (p[0] - last[0]).abs() > lens.w / 2.0 {
                    return None; // across the panorama's seam
                }
            }
        }
        out.push(p);
    }
    (out.len() >= 2).then_some(out)
}

/// A constraint's traced edges in source pixels, or `None` when invalid.
fn trace_constraint(
    lens: &Lens,
    c: &AwaConstraint,
    step: f64,
    job: Option<&std::sync::Arc<pictura_core::job::JobProgress>>,
) -> Option<Vec<Vec<[f64; 2]>>> {
    let mut pts = Vec::with_capacity(c.points.len());
    for (i, p) in c.points.iter().enumerate() {
        if (i > 0
            && i.is_multiple_of(256)
            && crate::cancel::checkpoint(job, "awa-trace-points", i as u64))
            || crate::cancel::cancelled(job)
        {
            return None;
        }
        pts.push([p[0] * lens.w, p[1] * lens.h]);
    }
    if !c.polygon {
        return match pts.as_slice() {
            [a, b] => Some(vec![trace_arc(lens, *a, *b, step, job)?]),
            _ => None,
        };
    }
    if pts.len() < 3 {
        return None;
    }
    let mut area = 0.0f64;
    for i in 0..pts.len() {
        if i.is_multiple_of(256) && crate::cancel::cancelled(job) {
            return None;
        }
        let (p, q) = (pts[i], pts[(i + 1) % pts.len()]);
        area += p[0] * q[1] - q[0] * p[1];
    }
    let area = area / 2.0;
    if area.abs() < 1.0 {
        return None;
    }
    let mut edges = Vec::with_capacity(pts.len());
    for i in 0..pts.len() {
        if (i > 0 && crate::cancel::checkpoint(job, "awa-trace-edge", i as u64))
            || crate::cancel::cancelled(job)
        {
            return None;
        }
        edges.push(trace_arc(
            lens,
            pts[i],
            pts[(i + 1) % pts.len()],
            step,
            job,
        )?);
    }
    Some(edges)
}

/// A regular grid of `cx`×`cy` cells over the layer.
#[derive(Debug, Clone, Copy)]
struct Grid {
    cx: usize,
    cy: usize,
    sx: f64,
    sy: f64,
}

impl Grid {
    fn new(cx: usize, cy: usize, w: f64, h: f64) -> Self {
        Self {
            cx,
            cy,
            sx: w / cx as f64,
            sy: h / cy as f64,
        }
    }

    fn coarse(w: f64, h: f64) -> Self {
        let cell = (w.max(h) / COARSE_CELLS).max(1.0);
        Self::new(
            ((w / cell).ceil() as usize).max(1),
            ((h / cell).ceil() as usize).max(1),
            w,
            h,
        )
    }

    fn nx(&self) -> usize {
        self.cx + 1
    }

    fn vertices(&self) -> usize {
        self.nx() * (self.cy + 1)
    }

    fn at(&self, i: usize, j: usize) -> [f64; 2] {
        [i as f64 * self.sx, j as f64 * self.sy]
    }

    /// The four vertices around source point `p` and their bilinear weights.
    fn weights(&self, p: [f64; 2]) -> [(usize, f64); 4] {
        let gx = (p[0] / self.sx).clamp(0.0, self.cx as f64);
        let gy = (p[1] / self.sy).clamp(0.0, self.cy as f64);
        let i = (gx.floor() as usize).min(self.cx - 1);
        let j = (gy.floor() as usize).min(self.cy - 1);
        let (fx, fy) = (gx - i as f64, gy - j as f64);
        let k = j * self.nx() + i;
        [
            (k, (1.0 - fx) * (1.0 - fy)),
            (k + 1, fx * (1.0 - fy)),
            (k + self.nx(), (1.0 - fx) * fy),
            (k + self.nx() + 1, fx * fy),
        ]
    }
}

/// A solved correction for one layer size: where every source point lands
/// in the output.
#[derive(Debug, Clone)]
pub struct AwaWarp {
    lens: Lens,
    scale: f64,
    offset: [f64; 2],
    coarse: Grid,
    /// Solved coarse positions minus their base projection.
    delta: Vec<[f64; 2]>,
    fine: Grid,
    /// Fine vertices' output positions.
    fine_out: Vec<[f64; 2]>,
    fine_clipped: Vec<bool>,
    subdivision: usize,
    /// Per constraint: its traced edges in source pixels, `None` if invalid.
    traces: Vec<Option<Vec<Vec<[f64; 2]>>>>,
    orientations: Vec<AwaOrientation>,
}

impl AwaWarp {
    /// Solve `params` for a `w`×`h` layer.
    pub fn solve(params: &AwaParams, w: u32, h: u32) -> Self {
        Self::solve_inner(params, w, h, None).expect("uncancelled Adaptive Wide Angle solve")
    }

    /// Solve in the current job scope, returning `None` when cancelled.
    pub fn solve_cancellable(params: &AwaParams, w: u32, h: u32) -> Option<Self> {
        let job = crate::cancel::current();
        Self::solve_inner(params, w, h, job.as_ref())
    }

    fn solve_inner(
        params: &AwaParams,
        w: u32,
        h: u32,
        job: Option<&std::sync::Arc<pictura_core::job::JobProgress>>,
    ) -> Option<Self> {
        if crate::cancel::cancelled(job) {
            return None;
        }
        let (w, h) = (f64::from(w.max(1)), f64::from(h.max(1)));
        let lens = Lens::new(params, w, h);
        let coarse = Grid::coarse(w, h);
        let base: Vec<[f64; 2]> = (0..=coarse.cy)
            .flat_map(|j| (0..=coarse.cx).map(move |i| (i, j)))
            .map(|(i, j)| lens.base(coarse.at(i, j)))
            .collect();
        let step = coarse.sx.min(coarse.sy) / 2.0;
        let mut traces = Vec::with_capacity(params.constraints.len());
        for constraint in params.constraints.iter() {
            if crate::cancel::cancelled(job) {
                return None;
            }
            traces.push(trace_constraint(&lens, constraint, step, job));
            if crate::cancel::cancelled(job) {
                return None;
            }
        }
        let solved = solve::solve(&lens, &coarse, &base, &params.constraints, &traces, job)?;
        let delta: Vec<[f64; 2]> = solved
            .iter()
            .zip(&base)
            .map(|(v, b)| [v[0] - b[0], v[1] - b[1]])
            .collect();
        let subdivision = ((coarse.sx.max(coarse.sy) / FINE_CELL).ceil() as usize).max(1);
        let fine = Grid::new(coarse.cx * subdivision, coarse.cy * subdivision, w, h);
        let mut warp = Self {
            lens,
            scale: params.scale,
            offset: [params.offset[0] * w, params.offset[1] * h],
            coarse,
            delta,
            fine,
            fine_out: Vec::new(),
            fine_clipped: Vec::new(),
            subdivision,
            traces,
            orientations: params.constraints.iter().map(|c| c.orientation).collect(),
        };
        for j in 0..=fine.cy {
            for i in 0..=fine.cx {
                let done = j * (fine.cx + 1) + i;
                if (done > 0
                    && done.is_multiple_of(256)
                    && crate::cancel::checkpoint(job, "awa-fine", done as u64))
                    || crate::cancel::cancelled(job)
                {
                    return None;
                }
                let point = fine.at(i, j);
                let clipped = lens.clipped(point);
                let output = warp.forward(point);
                warp.fine_clipped.push(clipped);
                warp.fine_out.push(output);
            }
        }
        Some(warp)
    }

    /// The layer size the warp was solved for.
    pub fn size(&self) -> [f64; 2] {
        [self.lens.w, self.lens.h]
    }

    fn place(&self, q: [f64; 2]) -> [f64; 2] {
        let c = self.lens.centre();
        [
            c[0] + self.scale * (q[0] - c[0]) + self.offset[0],
            c[1] + self.scale * (q[1] - c[1]) + self.offset[1],
        ]
    }

    /// Where source point `p` lands in the output.
    pub fn forward(&self, p: [f64; 2]) -> [f64; 2] {
        let b = self.lens.base(p);
        let mut d = [0.0; 2];
        for (k, wt) in self.coarse.weights(p) {
            d[0] += wt * self.delta[k][0];
            d[1] += wt * self.delta[k][1];
        }
        self.place([b[0] + d[0], b[1] + d[1]])
    }

    /// The source point output point `q` shows, if any.
    pub fn inverse(&self, q: [f64; 2]) -> Option<[f64; 2]> {
        self.triangles()
            .find_map(|[a, b, c]| {
                let (oa, ob, oc) = (self.fine_out[a], self.fine_out[b], self.fine_out[c]);
                let area = edge(oa, ob, oc);
                if area.abs() < 1e-12 {
                    return None;
                }
                let la = edge(ob, oc, q) / area;
                let lb = edge(oc, oa, q) / area;
                let lc = 1.0 - la - lb;
                (la >= -1e-9 && lb >= -1e-9 && lc >= -1e-9).then_some([(a, la), (b, lb), (c, lc)])
            })
            .map(|bary| {
                let mut s = [0.0; 2];
                for (k, l) in bary {
                    let p = self.fine_point(k);
                    s[0] += l * p[0];
                    s[1] += l * p[1];
                }
                s
            })
            .filter(|&s| !self.lens.clipped(s))
    }

    /// Resolve a workspace hit without publishing a partial answer on cancellation.
    pub fn inverse_cancellable(&self, q: [f64; 2]) -> Option<Option<[f64; 2]>> {
        let job = crate::cancel::current();
        let nx = self.fine.nx();
        let triangles = (0..self.fine.cy)
            .flat_map(|j| (0..self.fine.cx).map(move |i| j * nx + i))
            .flat_map(|k| [[k, k + 1, k + nx + 1], [k, k + nx + 1, k + nx]]);
        for (i, [a, b, c]) in triangles.enumerate() {
            if (i > 0
                && i.is_multiple_of(256)
                && crate::cancel::checkpoint(job.as_ref(), "awa-inverse", i as u64))
                || crate::cancel::cancelled(job.as_ref())
            {
                return None;
            }
            if [a, b, c].iter().all(|&k| self.fine_clipped[k]) {
                continue;
            }
            let (oa, ob, oc) = (self.fine_out[a], self.fine_out[b], self.fine_out[c]);
            let area = edge(oa, ob, oc);
            if area.abs() < 1e-12 {
                continue;
            }
            let la = edge(ob, oc, q) / area;
            let lb = edge(oc, oa, q) / area;
            let lc = 1.0 - la - lb;
            if la >= -1e-9 && lb >= -1e-9 && lc >= -1e-9 {
                let mut source = [0.0; 2];
                for (k, weight) in [(a, la), (b, lb), (c, lc)] {
                    let point = self.fine_point(k);
                    source[0] += weight * point[0];
                    source[1] += weight * point[1];
                }
                return Some((!self.lens.clipped(source)).then_some(source));
            }
        }
        if crate::cancel::cancelled(job.as_ref()) {
            None
        } else {
            Some(None)
        }
    }

    fn fine_point(&self, k: usize) -> [f64; 2] {
        self.fine.at(k % self.fine.nx(), k / self.fine.nx())
    }

    /// The fine mesh's drawable triangles, in grid order. Triangles wholly
    /// past a fisheye's rim are dropped; the rest are clipped per pixel.
    fn triangles(&self) -> impl Iterator<Item = [usize; 3]> + '_ {
        let nx = self.fine.nx();
        (0..self.fine.cy)
            .flat_map(move |j| (0..self.fine.cx).map(move |i| j * nx + i))
            .flat_map(move |k| [[k, k + 1, k + nx + 1], [k, k + nx + 1, k + nx]])
            .filter(|t| !t.iter().all(|&k| self.fine_clipped[k]))
    }

    /// The number of constraints the warp was solved with.
    pub fn constraint_count(&self) -> usize {
        self.traces.len()
    }

    /// Constraint `i`'s orientation, or `None` when it is invalid.
    pub fn constraint_state(&self, i: usize) -> Option<AwaOrientation> {
        self.traces
            .get(i)?
            .as_ref()
            .and(self.orientations.get(i).copied())
    }

    /// Constraint `i`'s traced edges, in output pixels (`output`) or source
    /// pixels.
    pub fn constraint_paths(&self, i: usize, output: bool) -> Vec<Vec<[f64; 2]>> {
        let Some(Some(edges)) = self.traces.get(i) else {
            return Vec::new();
        };
        edges.iter().map(|e| self.map_path(e, output)).collect()
    }

    /// The great circle from source point `a` to `b`, in output or source
    /// pixels; empty when it cannot be computed.
    pub fn arc(&self, a: [f64; 2], b: [f64; 2], output: bool) -> Vec<[f64; 2]> {
        let step = self.coarse.sx.min(self.coarse.sy) / 2.0;
        let job = crate::cancel::current();
        trace_arc(&self.lens, a, b, step, job.as_ref())
            .map(|path| self.map_path(&path, output))
            .unwrap_or_default()
    }

    fn map_path(&self, path: &[[f64; 2]], output: bool) -> Vec<[f64; 2]> {
        if output {
            path.iter().map(|&p| self.forward(p)).collect()
        } else {
            path.to_vec()
        }
    }

    /// Find a workspace handle or constraint in displayed coordinates.
    /// A handle is `(constraint, point)`; a path uses point index `-1`.
    #[allow(clippy::too_many_arguments)]
    pub fn workspace_selection_cancellable(
        &self,
        params: &AwaParams,
        point: [f64; 2],
        preview: bool,
        selected: Option<usize>,
        show_constraints: bool,
        path_tolerance: f64,
        handle_tolerance: f64,
    ) -> Option<Option<(usize, i32)>> {
        let job = crate::cancel::current();
        let mut completed = 0u64;
        let mapped = |p: [f64; 2]| if preview { self.forward(p) } else { p };
        if let Some((index, constraint)) =
            selected.and_then(|i| params.constraints.get(i).map(|c| (i, c)))
        {
            for (k, p) in constraint.points.iter().enumerate() {
                if (completed > 0
                    && completed.is_multiple_of(128)
                    && crate::cancel::checkpoint(job.as_ref(), "awa-selection", completed))
                    || crate::cancel::cancelled(job.as_ref())
                {
                    return None;
                }
                let q = mapped([p[0] * self.lens.w, p[1] * self.lens.h]);
                if (point[0] - q[0]).hypot(point[1] - q[1]) <= handle_tolerance {
                    return Some(Some((index, k as i32)));
                }
                completed += 1;
            }
        }
        if show_constraints {
            for index in (0..params.constraints.len()).rev() {
                if (completed > 0
                    && crate::cancel::checkpoint(job.as_ref(), "awa-selection", completed))
                    || crate::cancel::cancelled(job.as_ref())
                {
                    return None;
                }
                if let Some(Some(paths)) = self.traces.get(index) {
                    for path in paths {
                        let mut points = path.iter().copied();
                        let Some(first) = points.next() else {
                            continue;
                        };
                        let mut a = mapped(first);
                        for source in points {
                            if (completed > 0
                                && completed.is_multiple_of(128)
                                && crate::cancel::checkpoint(
                                    job.as_ref(),
                                    "awa-selection",
                                    completed,
                                ))
                                || crate::cancel::cancelled(job.as_ref())
                            {
                                return None;
                            }
                            let b = mapped(source);
                            let d = [b[0] - a[0], b[1] - a[1]];
                            let len2 = d[0] * d[0] + d[1] * d[1];
                            let t = if len2 > 0.0 {
                                (((point[0] - a[0]) * d[0] + (point[1] - a[1]) * d[1]) / len2)
                                    .clamp(0.0, 1.0)
                            } else {
                                0.0
                            };
                            if (a[0] + t * d[0] - point[0]).hypot(a[1] + t * d[1] - point[1])
                                <= path_tolerance
                            {
                                return Some(Some((index, -1)));
                            }
                            a = b;
                            completed += 1;
                        }
                    }
                }
                completed += 1;
            }
        }
        if crate::cancel::cancelled(job.as_ref()) {
            None
        } else {
            Some(None)
        }
    }

    /// Packed constraint paths and handles for a workspace viewport.
    /// Each constraint contains state, polygon flag, path count and handle count,
    /// followed by each path's point count and coordinates, then handle coordinates.
    pub fn workspace_constraints_cancellable(
        &self,
        params: &AwaParams,
        preview: bool,
    ) -> Option<Vec<f64>> {
        let job = crate::cancel::current();
        let mut out = Vec::new();
        let mut completed = 0u64;
        for (i, constraint) in params.constraints.iter().enumerate() {
            if (completed > 0 && crate::cancel::checkpoint(job.as_ref(), "awa-geometry", completed))
                || crate::cancel::cancelled(job.as_ref())
            {
                return None;
            }
            let state = match self.constraint_state(i) {
                None => 4,
                Some(AwaOrientation::Unfixed) => 0,
                Some(AwaOrientation::Horizontal) => 1,
                Some(AwaOrientation::Vertical) => 2,
                Some(AwaOrientation::Fixed(_)) => 3,
            };
            let paths = self.traces.get(i).and_then(Option::as_ref);
            out.extend([
                state as f64,
                u8::from(constraint.polygon) as f64,
                paths.map_or(0, Vec::len) as f64,
                constraint.points.len() as f64,
            ]);
            if let Some(paths) = paths {
                for path in paths {
                    out.push(path.len() as f64);
                    for &p in path {
                        if (completed > 0
                            && completed.is_multiple_of(128)
                            && crate::cancel::checkpoint(job.as_ref(), "awa-geometry", completed))
                            || crate::cancel::cancelled(job.as_ref())
                        {
                            return None;
                        }
                        let point = if preview { self.forward(p) } else { p };
                        out.extend(point);
                        completed += 1;
                    }
                }
            }
            for point in &constraint.points {
                if (completed > 0
                    && completed.is_multiple_of(128)
                    && crate::cancel::checkpoint(job.as_ref(), "awa-geometry", completed))
                    || crate::cancel::cancelled(job.as_ref())
                {
                    return None;
                }
                let p = [point[0] * self.lens.w, point[1] * self.lens.h];
                out.extend(if preview { self.forward(p) } else { p });
                completed += 1;
            }
            completed += 1;
        }
        if crate::cancel::cancelled(job.as_ref()) {
            None
        } else {
            Some(out)
        }
    }

    /// The corresponding uncorrected grid in source coordinates.
    pub fn source_mesh_lines(&self) -> Vec<Vec<[f64; 2]>> {
        let s = self.subdivision;
        let rows = (0..=self.fine.cy)
            .step_by(s)
            .map(|j| (0..=self.fine.cx).map(|i| self.fine.at(i, j)).collect());
        let cols = (0..=self.fine.cx)
            .step_by(s)
            .map(|i| (0..=self.fine.cy).map(|j| self.fine.at(i, j)).collect());
        rows.chain(cols).collect()
    }

    /// Build the workspace grid while observing the current job's token.
    pub fn workspace_mesh_cancellable(&self, preview: bool) -> Option<Vec<Vec<[f64; 2]>>> {
        let job = crate::cancel::current();
        let nx = self.fine.nx();
        let mut lines = Vec::new();
        let mut done = 0u64;
        let mut push = |indices: &mut dyn Iterator<Item = (usize, usize)>| -> Option<()> {
            let mut line = Vec::new();
            for (i, j) in indices {
                if (done > 0
                    && done.is_multiple_of(256)
                    && crate::cancel::checkpoint(job.as_ref(), "awa-mesh", done))
                    || crate::cancel::cancelled(job.as_ref())
                {
                    return None;
                }
                line.push(if preview {
                    self.fine_out[j * nx + i]
                } else {
                    self.fine.at(i, j)
                });
                done += 1;
            }
            lines.push(line);
            Some(())
        };
        for j in (0..=self.fine.cy).step_by(self.subdivision) {
            push(&mut (0..=self.fine.cx).map(|i| (i, j)))?;
        }
        for i in (0..=self.fine.cx).step_by(self.subdivision) {
            push(&mut (0..=self.fine.cy).map(|j| (i, j)))?;
        }
        Some(lines)
    }

    /// The solved (coarse) grid's lines in output pixels, traced through the
    /// fine mesh.
    pub fn mesh_lines(&self) -> Vec<Vec<[f64; 2]>> {
        let nx = self.fine.nx();
        let s = self.subdivision;
        let rows = (0..=self.fine.cy).step_by(s).map(|j| {
            (0..=self.fine.cx)
                .map(|i| self.fine_out[j * nx + i])
                .collect()
        });
        let cols = (0..=self.fine.cx).step_by(s).map(|i| {
            (0..=self.fine.cy)
                .map(|j| self.fine_out[j * nx + i])
                .collect()
        });
        rows.chain(cols).collect()
    }
}

/// Twice the signed area of `a b p`.
fn edge(a: [f64; 2], b: [f64; 2], p: [f64; 2]) -> f64 {
    (b[0] - a[0]) * (p[1] - a[1]) - (b[1] - a[1]) * (p[0] - a[0])
}

/// Whether a `w`×`h` layer is the 2:1 panorama Full Spherical needs (within
/// a pixel).
pub fn awa_two_to_one(w: u32, h: u32) -> bool {
    (i64::from(w) - 2 * i64::from(h)).abs() <= 1
}

/// Apply `params` to `buf` (three or four planes). Pixels no source covers
/// turn transparent, or white when there is no alpha plane. Full Spherical
/// on a layer that is not 2:1 is refused, whichever path asks for it.
pub fn adaptive_wide_angle(buf: &mut PixelBuffer, params: &AwaParams) -> Result<(), FilterError> {
    validate(buf)?;
    if params.correction == AwaCorrection::FullSpherical && !awa_two_to_one(buf.width, buf.height) {
        return Err(FilterError::InvalidParams(
            "Full Spherical needs a 2:1 panorama".into(),
        ));
    }
    let job = crate::cancel::current();
    let warp = AwaWarp::solve_inner(params, buf.width, buf.height, job.as_ref())
        .ok_or(FilterError::Cancelled)?;
    if crate::cancel::cancelled(job.as_ref()) {
        return Err(FilterError::Cancelled);
    }
    let source = AwaSource::from_buffer(buf).ok_or(FilterError::Cancelled)?;
    render::commit(&warp, &source, buf).ok_or(FilterError::Cancelled)?;
    Ok(())
}
