//! Live path mirror (#691), a Kooka Pictura extension: no Photoshop version
//! mirrors a path while it is drawn. A subpath that ends while a mirror axis is
//! on gains its reflection, joined at the axis where its ends touch it.

use super::{PathPoint, Subpath, VectorPath};

/// A mirror line in document pixels: `Vertical(x)` or `Horizontal(y)`.
#[derive(Clone, Copy, Debug, PartialEq)]
pub enum MirrorAxis {
    Vertical(f64),
    Horizontal(f64),
}

impl MirrorAxis {
    pub fn reflect(self, (x, y): (f64, f64)) -> (f64, f64) {
        match self {
            Self::Vertical(at) => (2.0 * at - x, y),
            Self::Horizontal(at) => (x, 2.0 * at - y),
        }
    }

    pub fn distance(self, (x, y): (f64, f64)) -> f64 {
        match self {
            Self::Vertical(at) => (x - at).abs(),
            Self::Horizontal(at) => (y - at).abs(),
        }
    }

    /// The offset that moves `p` onto the axis.
    fn offset(self, (x, y): (f64, f64)) -> (f64, f64) {
        match self {
            Self::Vertical(at) => (at - x, 0.0),
            Self::Horizontal(at) => (0.0, at - y),
        }
    }

    /// Whether a handle at `h` from `anchor` on the axis points straight across
    /// it, so the handle and its reflection are collinear.
    fn across(self, anchor: (f64, f64), h: (f64, f64)) -> bool {
        match self {
            Self::Vertical(_) => (h.1 - anchor.1).abs() < 1e-9,
            Self::Horizontal(_) => (h.0 - anchor.0).abs() < 1e-9,
        }
    }
}

/// `p` reflected, its handles swapped because the copy is walked backwards.
fn reflected_backwards(p: &PathPoint, axis: MirrorAxis) -> PathPoint {
    PathPoint {
        anchor: axis.reflect(p.anchor),
        in_handle: p.out_handle.map(|h| axis.reflect(h)),
        out_handle: p.in_handle.map(|h| axis.reflect(h)),
        smooth: p.smooth,
    }
}

/// An end point moved onto the axis, keeping `kept` (its handle on the drawn
/// side) and taking that handle's reflection on the mirrored side.
fn joined(p: &PathPoint, axis: MirrorAxis, keep_in: bool) -> PathPoint {
    let (dx, dy) = axis.offset(p.anchor);
    let shift = |(x, y): (f64, f64)| (x + dx, y + dy);
    let anchor = shift(p.anchor);
    let kept = if keep_in { p.in_handle } else { p.out_handle }.map(shift);
    let mirrored = kept.map(|h| axis.reflect(h));
    let (in_handle, out_handle) = if keep_in {
        (kept, mirrored)
    } else {
        (mirrored, kept)
    };
    PathPoint {
        anchor,
        in_handle,
        out_handle,
        smooth: kept.is_some_and(|h| axis.across(anchor, h)),
    }
}

impl Subpath {
    /// The reflection about `axis`, walked backwards so it turns the same way
    /// as the original (a reflection alone would reverse its winding).
    pub fn mirrored(&self, axis: MirrorAxis) -> Subpath {
        let mut copy = self.reversed();
        for p in &mut copy.points {
            for h in [
                Some(&mut p.anchor),
                p.in_handle.as_mut(),
                p.out_handle.as_mut(),
            ]
            .into_iter()
            .flatten()
            {
                *h = axis.reflect(*h);
            }
        }
        copy
    }
}

impl VectorPath {
    /// Add subpath `sp`'s reflection about `axis` and end the drawing session.
    /// A closed subpath gains a mirrored copy. An open one whose ends lie
    /// within `tolerance` of the axis is joined to its reflection there: into
    /// one closed subpath when both ends touch, one open subpath when one does.
    /// Otherwise it gains a mirrored open copy. Refused under two anchors.
    pub fn mirror_subpath(&mut self, sp: usize, axis: MirrorAxis, tolerance: f64) -> bool {
        let Some(sub) = self.subpaths.get(sp) else {
            return false;
        };
        let n = sub.points.len();
        if n < 2 {
            return false;
        }
        self.editing = None;
        let on = |p: &PathPoint| axis.distance(p.anchor) <= tolerance;
        let pts = &sub.points;
        let back = |range: std::ops::Range<usize>| {
            range
                .rev()
                .map(|i| reflected_backwards(&pts[i], axis))
                .collect::<Vec<_>>()
        };
        let joined_sub = match (sub.closed, on(&pts[0]), on(&pts[n - 1])) {
            (false, true, true) => {
                let mut points = vec![joined(&pts[0], axis, false)];
                points.extend_from_slice(&pts[1..n - 1]);
                points.push(joined(&pts[n - 1], axis, true));
                points.extend(back(1..n - 1));
                Some(Subpath {
                    points,
                    closed: true,
                })
            }
            (false, false, true) => {
                let mut points = pts[..n - 1].to_vec();
                points.push(joined(&pts[n - 1], axis, true));
                points.extend(back(0..n - 1));
                Some(Subpath {
                    points,
                    closed: false,
                })
            }
            (false, true, false) => {
                let mut points = back(1..n);
                points.push(joined(&pts[0], axis, false));
                points.extend_from_slice(&pts[1..]);
                Some(Subpath {
                    points,
                    closed: false,
                })
            }
            _ => None,
        };
        match joined_sub {
            Some(joined_sub) => self.subpaths[sp] = joined_sub,
            None => {
                let copy = sub.mirrored(axis);
                self.subpaths.push(copy);
            }
        }
        true
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn open(points: &[(f64, f64)]) -> VectorPath {
        let mut p = VectorPath::default();
        for &(x, y) in points {
            p.append_corner(x, y);
        }
        p
    }

    fn anchors(s: &Subpath) -> Vec<(f64, f64)> {
        s.points.iter().map(|p| p.anchor).collect()
    }

    /// Twice the signed area of the anchor polygon: its sign is the winding.
    fn signed_area(s: &Subpath) -> f64 {
        let a = anchors(s);
        (0..a.len())
            .map(|i| {
                let (p, q) = (a[i], a[(i + 1) % a.len()]);
                p.0 * q.1 - q.0 * p.1
            })
            .sum()
    }

    #[test]
    fn both_ends_on_the_axis_close_the_path() {
        let mut p = open(&[(100.0, 10.0), (60.0, 50.0), (100.0, 90.0)]);
        assert!(p.mirror_subpath(0, MirrorAxis::Vertical(100.0), 0.5));
        assert_eq!(p.subpaths.len(), 1);
        let s = &p.subpaths[0];
        assert!(s.closed);
        assert_eq!(
            anchors(s),
            vec![(100.0, 10.0), (60.0, 50.0), (100.0, 90.0), (140.0, 50.0)]
        );
        assert_eq!(p.editing_subpath(), None);
    }

    #[test]
    fn ends_within_tolerance_move_onto_the_axis() {
        let mut p = open(&[(100.4, 10.0), (60.0, 50.0), (99.7, 90.0)]);
        assert!(p.mirror_subpath(0, MirrorAxis::Vertical(100.0), 0.5));
        let s = &p.subpaths[0];
        assert!(s.closed);
        assert_eq!(s.points[0].anchor, (100.0, 10.0));
        assert_eq!(s.points[2].anchor, (100.0, 90.0));
    }

    #[test]
    fn one_end_on_the_axis_joins_an_open_path() {
        let mut p = open(&[(100.0, 10.0), (60.0, 50.0)]);
        assert!(p.mirror_subpath(0, MirrorAxis::Vertical(100.0), 0.5));
        assert_eq!(p.subpaths.len(), 1);
        assert!(!p.subpaths[0].closed);
        assert_eq!(
            anchors(&p.subpaths[0]),
            vec![(140.0, 50.0), (100.0, 10.0), (60.0, 50.0)]
        );

        let mut q = open(&[(60.0, 50.0), (100.0, 10.0)]);
        assert!(q.mirror_subpath(0, MirrorAxis::Vertical(100.0), 0.5));
        assert_eq!(
            anchors(&q.subpaths[0]),
            vec![(60.0, 50.0), (100.0, 10.0), (140.0, 50.0)]
        );
    }

    #[test]
    fn an_open_path_off_the_axis_gains_a_copy() {
        let mut p = open(&[(10.0, 10.0), (60.0, 50.0)]);
        assert!(p.mirror_subpath(0, MirrorAxis::Vertical(100.0), 0.5));
        assert_eq!(p.subpaths.len(), 2);
        assert!(!p.subpaths[1].closed);
        assert_eq!(anchors(&p.subpaths[1]), vec![(140.0, 50.0), (190.0, 10.0)]);
    }

    #[test]
    fn a_closed_subpath_gains_a_mirrored_copy() {
        let mut p = open(&[(10.0, 10.0), (40.0, 10.0), (10.0, 40.0)]);
        assert!(p.close_active_subpath());
        assert!(p.mirror_subpath(0, MirrorAxis::Vertical(100.0), 0.5));
        assert_eq!(p.subpaths.len(), 2);
        let copy = &p.subpaths[1];
        assert!(copy.closed);
        let mut got = anchors(copy);
        got.sort_by(|a, b| a.partial_cmp(b).unwrap());
        assert_eq!(got, vec![(160.0, 10.0), (190.0, 10.0), (190.0, 40.0)]);
        assert_eq!(
            signed_area(copy).signum(),
            signed_area(&p.subpaths[0]).signum()
        );
    }

    #[test]
    fn mirrored_reflects_handles_and_keeps_direction() {
        let mut p = open(&[(10.0, 10.0)]);
        p.update_last_handle(20.0, 5.0, false);
        p.append_corner(40.0, 20.0);
        p.update_last_handle(50.0, 30.0, false);
        p.append_corner(10.0, 30.0);
        p.close_active_subpath();
        let source = p.subpaths[0].clone();
        let axis = MirrorAxis::Horizontal(50.0);
        let copy = source.mirrored(axis);
        assert_eq!(copy.points.len(), source.points.len());
        assert_eq!(signed_area(&copy).signum(), signed_area(&source).signum());
        for src in &source.points {
            let m = copy
                .points
                .iter()
                .find(|q| q.anchor == axis.reflect(src.anchor))
                .expect("every anchor is reflected");
            // Walked backwards, so the in handle is the reflected out handle.
            assert_eq!(m.in_handle, src.out_handle.map(|h| axis.reflect(h)));
            assert_eq!(m.out_handle, src.in_handle.map(|h| axis.reflect(h)));
            assert_eq!(m.smooth, src.smooth);
        }
        // Every mirrored segment is the reflection of a source segment.
        for i in 0..copy.segment_count() {
            let seg = copy.segment(i).unwrap();
            let reflected = seg.map(|q| axis.reflect(q));
            let reversed = [reflected[3], reflected[2], reflected[1], reflected[0]];
            assert!((0..source.segment_count()).any(|j| source.segment(j) == Some(reversed)));
        }
    }

    #[test]
    fn a_joined_end_takes_the_reflected_handle() {
        let mut p = open(&[(60.0, 50.0)]);
        p.append_corner(100.0, 10.0);
        p.update_last_handle(110.0, 10.0, false);
        assert!(p.mirror_subpath(0, MirrorAxis::Vertical(100.0), 0.5));
        let joint = p.subpaths[0].points[1];
        assert_eq!(joint.anchor, (100.0, 10.0));
        assert_eq!(joint.in_handle, Some((90.0, 10.0)));
        assert_eq!(joint.out_handle, Some((110.0, 10.0)));
        assert!(joint.smooth);
    }

    #[test]
    fn a_single_anchor_is_refused() {
        let mut p = open(&[(10.0, 10.0)]);
        assert!(!p.mirror_subpath(0, MirrorAxis::Vertical(100.0), 0.5));
        assert!(!p.mirror_subpath(3, MirrorAxis::Vertical(100.0), 0.5));
        assert_eq!(p.subpaths.len(), 1);
    }
}
