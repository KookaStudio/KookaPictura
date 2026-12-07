//! Make Work Path: a selection's 50 % edge as a path of fitted cubics.
//!
//! [`contour_within`] gives each boundary as a closed loop on the pixel-corner
//! lattice, holes wound opposite to their outer boundary. The fit points are
//! the midpoint of every lattice edge plus each vertex between two edges at
//! least [`LONG_EDGE`] long, so a one-pixel staircase reads as a straight run
//! while a rectangle keeps its exact corners. [`fit_closed`] then fits them.

use crate::{contour_within, Selection};
use pictura_core::path::{fit_closed, VectorPath};

/// The coverage the traced edge follows (50 %).
const EDGE_THRESHOLD: u8 = 128;

/// A lattice vertex between two edges at least this long is kept as a fit
/// point; shorter edges are staircase steps.
const LONG_EDGE: i32 = 2;

/// Make Work Path's tolerance range in pixels.
pub const TRACE_TOLERANCE_MIN: f64 = 0.5;
pub const TRACE_TOLERANCE_MAX: f64 = 10.0;

fn fit_points(lattice: &[[i32; 2]]) -> Vec<(f64, f64)> {
    let n = lattice.len();
    let edge = |i: usize| {
        let (a, b) = (lattice[i], lattice[(i + 1) % n]);
        (b[0] - a[0]).abs() + (b[1] - a[1]).abs()
    };
    let mut out = Vec::with_capacity(n * 2);
    for i in 0..n {
        let (a, b) = (lattice[i], lattice[(i + 1) % n]);
        if edge((i + n - 1) % n) >= LONG_EDGE && edge(i) >= LONG_EDGE {
            out.push((f64::from(a[0]), f64::from(a[1])));
        }
        out.push((f64::from(a[0] + b[0]) / 2.0, f64::from(a[1] + b[1]) / 2.0));
    }
    out
}

/// The selection's 50 % edge as closed subpaths whose every point lies within
/// `tolerance` (clamped to 0.5-10 px) of the fit points. Empty when nothing is
/// selected.
pub fn trace_path(selection: &Selection, tolerance: f64) -> VectorPath {
    let tolerance = tolerance.clamp(TRACE_TOLERANCE_MIN, TRACE_TOLERANCE_MAX);
    let mut path = VectorPath::default();
    let Some(bounds) = selection.bounds() else {
        return path;
    };
    for lattice in contour_within(selection, EDGE_THRESHOLD, bounds) {
        if let Some(subpath) = fit_closed(&fit_points(&lattice), tolerance) {
            path.add_subpath(subpath);
        }
    }
    path
}

#[cfg(test)]
mod tests {
    use super::*;
    use pictura_core::shape::path_coverage;

    fn disc(side: u32, radius: f64, hole: f64) -> Selection {
        let c = f64::from(side) / 2.0;
        let data: Vec<u8> = (0..side * side)
            .map(|i| {
                let (x, y) = (f64::from(i % side) + 0.5 - c, f64::from(i / side) + 0.5 - c);
                let r = (x * x + y * y).sqrt();
                if r <= radius && r > hole {
                    255
                } else {
                    0
                }
            })
            .collect();
        Selection {
            width: side,
            height: side,
            data: data.into(),
        }
    }

    fn anchors(path: &VectorPath) -> usize {
        path.subpaths.iter().map(|s| s.points.len()).sum()
    }

    /// The largest distance from a lattice outline point to the path.
    fn worst_stray(selection: &Selection, path: &VectorPath) -> f64 {
        let flat: Vec<(f64, f64)> = path
            .flatten(0.05)
            .into_iter()
            .flat_map(|(points, _)| points)
            .collect();
        let mut worst: f64 = 0.0;
        for lattice in crate::contour(selection, EDGE_THRESHOLD) {
            for p in lattice {
                let (x, y) = (f64::from(p[0]), f64::from(p[1]));
                let near = flat
                    .iter()
                    .map(|&(fx, fy)| ((fx - x).powi(2) + (fy - y).powi(2)).sqrt())
                    .fold(f64::MAX, f64::min);
                worst = worst.max(near);
            }
        }
        worst
    }

    #[test]
    fn rectangle_keeps_four_exact_corners() {
        let sel = Selection::rect(100, 80, 10, 20, 50, 30);
        let path = trace_path(&sel, 2.0);
        assert_eq!(path.subpaths.len(), 1);
        let sub = &path.subpaths[0];
        assert!(sub.closed);
        let mut got: Vec<(f64, f64)> = sub.points.iter().map(|p| p.anchor).collect();
        got.sort_by(|a, b| a.partial_cmp(b).unwrap());
        assert_eq!(
            got,
            vec![(10.0, 20.0), (10.0, 50.0), (60.0, 20.0), (60.0, 50.0)]
        );
        assert!(sub
            .points
            .iter()
            .all(|p| p.in_handle.is_none() && p.out_handle.is_none()));
    }

    #[test]
    fn disc_becomes_a_few_smooth_curves() {
        let sel = disc(120, 40.0, -1.0);
        let path = trace_path(&sel, 2.0);
        assert_eq!(path.subpaths.len(), 1);
        let count = anchors(&path);
        assert!(count <= 16, "{count} anchors");
        assert!(path.subpaths[0]
            .points
            .iter()
            .any(|p| p.out_handle.is_some()));
        let stray = worst_stray(&sel, &path);
        assert!(stray <= 3.0, "an outline point is {stray} px off");
    }

    #[test]
    fn higher_tolerance_gives_no_more_anchors() {
        let sel = disc(120, 40.0, -1.0);
        let fine = anchors(&trace_path(&sel, 0.5));
        let coarse = anchors(&trace_path(&sel, 10.0));
        assert!(
            coarse <= fine,
            "tolerance 10: {coarse}, tolerance 0.5: {fine}"
        );
        assert!(worst_stray(&sel, &trace_path(&sel, 0.5)) <= 1.5);
    }

    #[test]
    fn ring_hole_stays_open() {
        let sel = disc(120, 40.0, 20.0);
        let path = trace_path(&sel, 2.0);
        assert_eq!(path.subpaths.len(), 2);
        let mask = path_coverage(&path, 120, 120);
        assert_eq!(mask[60 * 120 + 60], 0, "the centre stays open");
        assert!(mask[60 * 120 + 30] > 0, "the ring is covered");
        assert!(mask[60 * 120 + 90] > 0, "the ring is covered");
    }

    #[test]
    fn nothing_selected_traces_nothing() {
        let sel = Selection::none(10, 10);
        assert!(trace_path(&sel, 2.0).subpaths.is_empty());
    }
}
