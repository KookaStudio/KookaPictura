//! Fitting a closed outline with cubic Béziers, for Make Work Path
//! (`docs/02-ui-ux/panels/paths-panel.md`).
//!
//! A closed Douglas-Peucker pass at the tolerance finds the outline's shape;
//! a kept vertex that turns by more than [`CORNER_TURN`] is a corner. Each run
//! between corners is a straight segment when it lies within the tolerance of
//! its chord, and otherwise Schneider's least-squares cubic fit ("An Algorithm
//! for Automatically Fitting Digitized Curves", Graphics Gems I), split at its
//! worst point until every point is within the tolerance. A loop without a
//! corner is one closed run with a centred tangent at its seam.
//!
//! ponytail: approximate. CS6's fitter is not published; the corner angle is
//! Kooka's own choice.

use super::{PathPoint, Subpath};

type P = (f64, f64);

/// A Douglas-Peucker vertex turning by more than this (radians, 75°) is a
/// corner anchor.
const CORNER_TURN: f64 = 75.0 * std::f64::consts::PI / 180.0;

/// Recursion cap for splitting a run; past it the last fit is kept.
const MAX_DEPTH: u32 = 24;

/// Newton reparameterisation passes before a run is split.
const REPARAMETERISE: usize = 4;

/// A handle closer than this to its anchor is dropped.
const HANDLE_EPSILON: f64 = 1e-6;

fn sub(a: P, b: P) -> P {
    (a.0 - b.0, a.1 - b.1)
}
fn add(a: P, b: P) -> P {
    (a.0 + b.0, a.1 + b.1)
}
fn scale(a: P, s: f64) -> P {
    (a.0 * s, a.1 * s)
}
fn dot(a: P, b: P) -> f64 {
    a.0 * b.0 + a.1 * b.1
}
fn len(a: P) -> f64 {
    dot(a, a).sqrt()
}
fn unit(a: P) -> P {
    let l = len(a);
    if l > 0.0 {
        scale(a, 1.0 / l)
    } else {
        (0.0, 0.0)
    }
}

/// Distance from `p` to the segment `a`-`b`.
fn segment_distance(p: P, a: P, b: P) -> f64 {
    let ab = sub(b, a);
    let l2 = dot(ab, ab);
    if l2 == 0.0 {
        return len(sub(p, a));
    }
    let t = (dot(sub(p, a), ab) / l2).clamp(0.0, 1.0);
    len(sub(p, add(a, scale(ab, t))))
}

/// Keep the points of `pts[a..=b]` Douglas-Peucker needs at `tolerance`.
fn douglas_peucker(pts: &[P], a: usize, b: usize, tolerance: f64, keep: &mut [bool]) {
    if b <= a + 1 {
        return;
    }
    let (mut worst, mut at) = (0.0, a);
    for (i, &p) in pts.iter().enumerate().take(b).skip(a + 1) {
        let d = segment_distance(p, pts[a], pts[b]);
        if d > worst {
            worst = d;
            at = i;
        }
    }
    if worst > tolerance {
        keep[at] = true;
        douglas_peucker(pts, a, at, tolerance, keep);
        douglas_peucker(pts, at, b, tolerance, keep);
    }
}

/// Indices of `pts` (a closed loop) that turn by more than [`CORNER_TURN`] on
/// its Douglas-Peucker outline at `tolerance`.
fn corners(pts: &[P], tolerance: f64) -> Vec<usize> {
    let n = pts.len();
    let far = (1..n)
        .max_by(|&i, &j| len(sub(pts[i], pts[0])).total_cmp(&len(sub(pts[j], pts[0]))))
        .unwrap_or(0);
    let mut ring = pts.to_vec();
    ring.push(pts[0]);
    let mut keep = vec![false; n + 1];
    keep[0] = true;
    keep[far] = true;
    douglas_peucker(&ring, 0, far, tolerance, &mut keep);
    douglas_peucker(&ring, far, n, tolerance, &mut keep);
    let kept: Vec<usize> = (0..n).filter(|&i| keep[i]).collect();
    let m = kept.len();
    if m < 3 {
        return Vec::new();
    }
    (0..m)
        .filter(|&k| {
            let prev = pts[kept[(k + m - 1) % m]];
            let here = pts[kept[k]];
            let next = pts[kept[(k + 1) % m]];
            let (a, b) = (unit(sub(here, prev)), unit(sub(next, here)));
            dot(a, b).clamp(-1.0, 1.0).acos() > CORNER_TURN
        })
        .map(|k| kept[k])
        .collect()
}

fn bezier(b: &[P; 4], t: f64) -> P {
    let mt = 1.0 - t;
    let (c0, c1, c2, c3) = (mt * mt * mt, 3.0 * mt * mt * t, 3.0 * mt * t * t, t * t * t);
    (
        c0 * b[0].0 + c1 * b[1].0 + c2 * b[2].0 + c3 * b[3].0,
        c0 * b[0].1 + c1 * b[1].1 + c2 * b[2].1 + c3 * b[3].1,
    )
}

/// Chord-length parameters of `d`, from 0 to 1.
fn chord_parameters(d: &[P]) -> Vec<f64> {
    let mut u = Vec::with_capacity(d.len());
    u.push(0.0);
    for i in 1..d.len() {
        u.push(u[i - 1] + len(sub(d[i], d[i - 1])));
    }
    let total = *u.last().unwrap_or(&0.0);
    if total > 0.0 {
        u.iter_mut().for_each(|v| *v /= total);
    }
    u
}

/// The least-squares cubic through `d`'s ends with tangents `t1` (leaving the
/// start) and `t2` (leaving the end, back into the curve).
fn generate(d: &[P], u: &[f64], t1: P, t2: P) -> [P; 4] {
    let (first, last) = (d[0], d[d.len() - 1]);
    let (mut c00, mut c01, mut c11, mut x0, mut x1) = (0.0, 0.0, 0.0, 0.0, 0.0);
    for (&p, &t) in d.iter().zip(u) {
        let mt = 1.0 - t;
        let (b0, b1, b2, b3) = (mt * mt * mt, 3.0 * mt * mt * t, 3.0 * mt * t * t, t * t * t);
        let (a0, a1) = (scale(t1, b1), scale(t2, b2));
        c00 += dot(a0, a0);
        c01 += dot(a0, a1);
        c11 += dot(a1, a1);
        let rest = sub(p, add(scale(first, b0 + b1), scale(last, b2 + b3)));
        x0 += dot(a0, rest);
        x1 += dot(a1, rest);
    }
    let det = c00 * c11 - c01 * c01;
    let chord = len(sub(last, first));
    let floor = 1e-6 * chord;
    let (mut left, mut right) = if det.abs() > 1e-12 {
        ((x0 * c11 - x1 * c01) / det, (c00 * x1 - c01 * x0) / det)
    } else {
        (0.0, 0.0)
    };
    if left < floor || right < floor {
        left = chord / 3.0;
        right = chord / 3.0;
    }
    [
        first,
        add(first, scale(t1, left)),
        add(last, scale(t2, right)),
        last,
    ]
}

/// The largest squared distance from `d[i]` to the curve at `u[i]`, and where.
fn max_error(d: &[P], b: &[P; 4], u: &[f64]) -> (f64, usize) {
    let mut worst = (0.0, d.len() / 2);
    for i in 1..d.len() - 1 {
        let e = dot(sub(bezier(b, u[i]), d[i]), sub(bezier(b, u[i]), d[i]));
        if e >= worst.0 {
            worst = (e, i);
        }
    }
    worst
}

/// One Newton step per parameter towards the curve point nearest its sample.
fn reparameterise(d: &[P], u: &[f64], b: &[P; 4]) -> Vec<f64> {
    let q1 = [
        scale(sub(b[1], b[0]), 3.0),
        scale(sub(b[2], b[1]), 3.0),
        scale(sub(b[3], b[2]), 3.0),
    ];
    let q2 = [scale(sub(q1[1], q1[0]), 2.0), scale(sub(q1[2], q1[1]), 2.0)];
    d.iter()
        .zip(u)
        .map(|(&p, &t)| {
            let mt = 1.0 - t;
            let at = bezier(b, t);
            let d1 = add(
                add(scale(q1[0], mt * mt), scale(q1[1], 2.0 * mt * t)),
                scale(q1[2], t * t),
            );
            let d2 = add(scale(q2[0], mt), scale(q2[1], t));
            let diff = sub(at, p);
            let den = dot(d1, d1) + dot(diff, d2);
            if den.abs() < 1e-12 {
                t
            } else {
                (t - dot(diff, d1) / den).clamp(0.0, 1.0)
            }
        })
        .collect()
}

/// Fit `d` with cubics within `tolerance`, appending them to `out`.
fn fit_run(d: &[P], t1: P, t2: P, tolerance: f64, depth: u32, out: &mut Vec<[P; 4]>) {
    let n = d.len();
    if n == 2 {
        let third = len(sub(d[1], d[0])) / 3.0;
        out.push([
            d[0],
            add(d[0], scale(t1, third)),
            add(d[1], scale(t2, third)),
            d[1],
        ]);
        return;
    }
    let limit = tolerance * tolerance;
    let mut u = chord_parameters(d);
    let mut curve = generate(d, &u, t1, t2);
    let (mut worst, mut split) = max_error(d, &curve, &u);
    if worst <= limit {
        out.push(curve);
        return;
    }
    if worst <= limit * 4.0 {
        for _ in 0..REPARAMETERISE {
            u = reparameterise(d, &u, &curve);
            curve = generate(d, &u, t1, t2);
            (worst, split) = max_error(d, &curve, &u);
            if worst <= limit {
                out.push(curve);
                return;
            }
        }
    }
    if depth >= MAX_DEPTH {
        out.push(curve);
        return;
    }
    let mut centre = unit(sub(d[split - 1], d[split + 1]));
    if centre == (0.0, 0.0) {
        centre = unit(sub(d[split - 1], d[split]));
    }
    fit_run(&d[..=split], t1, centre, tolerance, depth + 1, out);
    fit_run(
        &d[split..],
        scale(centre, -1.0),
        t2,
        tolerance,
        depth + 1,
        out,
    );
}

/// The direction leaving `d[0]` into `d`, read a few points ahead so a
/// staircase's first step does not set it.
fn lead_tangent(d: &[P]) -> P {
    let ahead = d.len().saturating_sub(1).min(3);
    unit(sub(d[ahead], d[0]))
}

fn straight(d: &[P], tolerance: f64) -> bool {
    let (a, b) = (d[0], d[d.len() - 1]);
    d.iter().all(|&p| segment_distance(p, a, b) <= tolerance)
}

/// Fit `run` (both ends anchors) as one straight segment or Schneider cubics.
fn fit_open_run(run: &[P], tolerance: f64, out: &mut Vec<[P; 4]>) {
    if straight(run, tolerance) {
        let (a, b) = (run[0], run[run.len() - 1]);
        out.push([a, a, b, b]);
        return;
    }
    let reversed: Vec<P> = run.iter().rev().copied().collect();
    fit_run(
        run,
        lead_tangent(run),
        lead_tangent(&reversed),
        tolerance,
        0,
        out,
    );
}

/// A closed subpath of cubics through the closed loop `points` (first point
/// not repeated), every point within `tolerance` of it. `None` under three
/// distinct points.
pub fn fit_closed(points: &[(f64, f64)], tolerance: f64) -> Option<Subpath> {
    let mut pts: Vec<P> = Vec::with_capacity(points.len());
    for &p in points {
        if pts.last() != Some(&p) {
            pts.push(p);
        }
    }
    while pts.len() > 1 && pts.first() == pts.last() {
        pts.pop();
    }
    if pts.len() < 3 {
        return None;
    }
    let tolerance = tolerance.max(HANDLE_EPSILON);
    let found = corners(&pts, tolerance);
    let mut segments = Vec::new();
    // Whether each segment starts on a corner anchor.
    let mut corner_start = Vec::new();
    if found.is_empty() {
        let mut ring = pts.clone();
        ring.push(pts[0]);
        let n = pts.len();
        let seam = unit(sub(pts[1], pts[n - 1]));
        fit_run(&ring, seam, scale(seam, -1.0), tolerance, 0, &mut segments);
        corner_start.resize(segments.len(), false);
    } else {
        let start = found[0];
        let n = pts.len();
        let ring: Vec<P> = (0..=n).map(|i| pts[(start + i) % n]).collect();
        let mut marks: Vec<usize> = found.iter().map(|&c| (c + n - start) % n).collect();
        marks.sort_unstable();
        marks.push(n);
        for pair in marks.windows(2) {
            let before = segments.len();
            fit_open_run(&ring[pair[0]..=pair[1]], tolerance, &mut segments);
            corner_start.push(true);
            corner_start.resize(segments.len().max(before + 1), false);
        }
    }
    let count = segments.len();
    let handle = |anchor: P, h: P| (len(sub(h, anchor)) > HANDLE_EPSILON).then_some(h);
    let points = (0..count)
        .map(|i| {
            let seg = segments[i];
            let prev = segments[(i + count - 1) % count];
            let in_handle = handle(seg[0], prev[2]);
            let out_handle = handle(seg[0], seg[1]);
            PathPoint {
                anchor: seg[0],
                in_handle,
                out_handle,
                smooth: !corner_start[i] && in_handle.is_some() && out_handle.is_some(),
            }
        })
        .collect();
    Some(Subpath {
        points,
        closed: true,
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    fn circle(radius: f64, steps: usize) -> Vec<P> {
        (0..steps)
            .map(|i| {
                let a = i as f64 / steps as f64 * std::f64::consts::TAU;
                (100.0 + radius * a.cos(), 100.0 + radius * a.sin())
            })
            .collect()
    }

    fn nearest(path: &Subpath, p: P) -> f64 {
        let mut best = f64::MAX;
        for i in 0..path.segment_count() {
            let b = path.segment(i).unwrap();
            for k in 0..=200 {
                best = best.min(len(sub(bezier(&b, k as f64 / 200.0), p)));
            }
        }
        best
    }

    #[test]
    fn fit_closed_keeps_a_square_as_four_corners() {
        let mut pts = Vec::new();
        for i in 0..10 {
            pts.push((i as f64, 0.0));
        }
        for i in 0..10 {
            pts.push((10.0, i as f64));
        }
        for i in 0..10 {
            pts.push((10.0 - i as f64, 10.0));
        }
        for i in 0..10 {
            pts.push((0.0, 10.0 - i as f64));
        }
        let fitted = fit_closed(&pts, 1.0).unwrap();
        let anchors: Vec<P> = fitted.points.iter().map(|p| p.anchor).collect();
        assert_eq!(
            anchors,
            vec![(0.0, 0.0), (10.0, 0.0), (10.0, 10.0), (0.0, 10.0)]
        );
        assert!(fitted
            .points
            .iter()
            .all(|p| p.in_handle.is_none() && p.out_handle.is_none()));
    }

    #[test]
    fn fit_closed_follows_a_circle_within_tolerance() {
        let pts = circle(40.0, 360);
        let fitted = fit_closed(&pts, 1.0).unwrap();
        assert!(fitted.points.len() <= 12, "{} anchors", fitted.points.len());
        assert!(
            fitted.points.iter().all(|p| p.smooth),
            "no corners on a circle"
        );
        for &p in &pts {
            assert!(nearest(&fitted, p) <= 1.0 + 1e-6, "{p:?} strays");
        }
    }

    #[test]
    fn fit_closed_needs_three_distinct_points() {
        assert!(fit_closed(&[(0.0, 0.0), (1.0, 1.0), (0.0, 0.0)], 1.0).is_none());
        assert!(fit_closed(&[], 1.0).is_none());
    }
}
