//! A plane family's flat editing space. A root plane's flat coordinates are
//! its frame coordinates in metric units; each related plane unfolds about
//! its hinge into its parent's flat space, keeping distances from the hinge.
//! Pasted pixels, marquees and brush dabs are placed and sized here and
//! reach the image through the plane under each pixel.

use pictura_core::Homography;

use super::geometry::{hinge_axes, Validity, P2};
use super::planes::VpPlanes;

/// `flat = o + s·a + t·b` for frame coordinates `(s, t)`.
#[derive(Clone, Copy, Debug, PartialEq)]
struct Affine {
    o: P2,
    a: P2,
    b: P2,
}

impl Affine {
    fn apply(&self, s: f64, t: f64) -> P2 {
        (
            self.o.0 + s * self.a.0 + t * self.b.0,
            self.o.1 + s * self.a.1 + t * self.b.1,
        )
    }

    fn invert(&self, p: P2) -> Option<P2> {
        let det = self.a.0 * self.b.1 - self.a.1 * self.b.0;
        if det.abs() < 1e-12 {
            return None;
        }
        let (dx, dy) = (p.0 - self.o.0, p.1 - self.o.1);
        Some((
            (dx * self.b.1 - dy * self.b.0) / det,
            (self.a.0 * dy - self.a.1 * dx) / det,
        ))
    }
}

#[derive(Clone, Debug)]
struct PlaneMap {
    index: usize,
    to_image: Homography,
    to_frame: Homography,
    flat: Affine,
    rect: [f64; 4],
    quad: [P2; 4],
}

/// The flat space of the family grown from `root`: every valid plane in it,
/// with its image and flat mappings.
#[derive(Clone, Debug)]
pub struct FamilyMap {
    pub root: usize,
    planes: Vec<PlaneMap>,
}

fn inside_quad(q: &[P2; 4], p: P2) -> bool {
    let mut inside = false;
    for k in 0..4 {
        let (a, b) = (q[k], q[(k + 1) % 4]);
        if (a.1 > p.1) != (b.1 > p.1) && p.0 < a.0 + (p.1 - a.1) * (b.0 - a.0) / (b.1 - a.1) {
            inside = !inside;
        }
    }
    inside
}

impl FamilyMap {
    /// The family `root` grows from; `None` when its root is not valid.
    pub fn new(planes: &VpPlanes, root: usize) -> Option<Self> {
        Self::new_inner(planes, root, None).flatten()
    }

    /// Build a family map, returning outer `None` on cancellation.
    pub fn new_cancellable(planes: &VpPlanes, root: usize) -> Option<Option<Self>> {
        let job = crate::cancel::current();
        Self::new_inner(planes, root, job.as_ref())
    }

    fn new_inner(
        planes: &VpPlanes,
        root: usize,
        job: Option<&std::sync::Arc<pictura_core::job::JobProgress>>,
    ) -> Option<Option<Self>> {
        if crate::cancel::cancelled(job) {
            return None;
        }
        if root >= planes.len() || planes.validity(root) != Validity::Valid {
            return Some(None);
        }
        let mut maps: Vec<PlaneMap> = Vec::new();
        for i in root..planes.len() {
            if (i > root && crate::cancel::checkpoint(job, "vp-map-build", (i - root) as u64))
                || crate::cancel::cancelled(job)
            {
                return None;
            }
            if planes.root_of_cancellable(i, job)? != root || planes.validity(i) != Validity::Valid
            {
                continue;
            }
            let Some(frame) = planes.frame(i).copied() else {
                continue;
            };
            let flat = match planes.hinge_of(i) {
                None => {
                    let k = 1.0 / planes.unit(i);
                    Affine {
                        o: (0.0, 0.0),
                        a: (k, 0.0),
                        b: (0.0, k),
                    }
                }
                Some((parent, edge)) => {
                    let mut up = None;
                    for (n, candidate) in maps.iter().enumerate() {
                        if (n > 0
                            && n.is_multiple_of(128)
                            && crate::cancel::checkpoint(job, "vp-map-parent", n as u64))
                            || crate::cancel::cancelled(job)
                        {
                            return None;
                        }
                        if candidate.index == parent {
                            up = Some(candidate);
                            break;
                        }
                    }
                    let Some(up) = up else {
                        continue;
                    };
                    let Some(pf) = planes.frame(parent) else {
                        continue;
                    };
                    let Some((_, _, out)) = hinge_axes(pf, edge) else {
                        continue;
                    };
                    let Some((oa, ob)) = pf.components(out) else {
                        continue;
                    };
                    let [u0, u1, v0, v1] = pf.rect;
                    let p = up.flat;
                    let (o, a) = match edge {
                        0 => (p.apply(0.0, v0), p.a),
                        1 => (p.apply(u1, 0.0), p.b),
                        2 => (p.apply(0.0, v1), p.a),
                        _ => (p.apply(u0, 0.0), p.b),
                    };
                    let b = (oa * p.a.0 + ob * p.b.0, oa * p.a.1 + ob * p.b.1);
                    Affine { o, a, b }
                }
            };
            let quad = planes.corners(i);
            let Some(to_image) = Homography::from_quads(frame.corner_coords(), quad) else {
                continue;
            };
            let Some(to_frame) = to_image.inverse() else {
                continue;
            };
            maps.push(PlaneMap {
                index: i,
                to_image,
                to_frame,
                flat,
                rect: frame.rect,
                quad,
            });
        }
        if crate::cancel::cancelled(job) {
            None
        } else {
            Some((!maps.is_empty()).then_some(FamilyMap { root, planes: maps }))
        }
    }

    /// The family's planes, `prefer` first, then the newest.
    fn order(&self, prefer: Option<usize>) -> impl Iterator<Item = &PlaneMap> {
        let first = self.planes.iter().filter(move |m| Some(m.index) == prefer);
        first.chain(
            self.planes
                .iter()
                .rev()
                .filter(move |m| Some(m.index) != prefer),
        )
    }

    /// The plane under image point `p` and the flat point it shows.
    pub fn locate(&self, p: P2, prefer: Option<usize>) -> Option<(usize, P2)> {
        self.order(prefer).find_map(|m| {
            if !inside_quad(&m.quad, p) {
                return None;
            }
            let (s, t) = m.to_frame.apply(p.0, p.1)?;
            Some((m.index, m.flat.apply(s, t)))
        })
    }

    /// Cancellable form of `locate`; outer `None` means cancellation.
    pub fn locate_cancellable(&self, p: P2, prefer: Option<usize>) -> Option<Option<(usize, P2)>> {
        let job = crate::cancel::current();
        let mut completed = 0u64;
        let test = |m: &PlaneMap| {
            if !inside_quad(&m.quad, p) {
                return None;
            }
            let (s, t) = m.to_frame.apply(p.0, p.1)?;
            Some((m.index, m.flat.apply(s, t)))
        };
        for m in &self.planes {
            if (completed > 0
                && completed.is_multiple_of(128)
                && crate::cancel::checkpoint(job.as_ref(), "vp-map-locate", completed))
                || crate::cancel::cancelled(job.as_ref())
            {
                return None;
            }
            completed += 1;
            if Some(m.index) == prefer {
                if let Some(found) = test(m) {
                    return Some(Some(found));
                }
            }
        }
        for m in self.planes.iter().rev() {
            if (completed > 0
                && completed.is_multiple_of(128)
                && crate::cancel::checkpoint(job.as_ref(), "vp-map-locate", completed))
                || crate::cancel::cancelled(job.as_ref())
            {
                return None;
            }
            completed += 1;
            if Some(m.index) != prefer {
                if let Some(found) = test(m) {
                    return Some(Some(found));
                }
            }
        }
        if crate::cancel::cancelled(job.as_ref()) {
            None
        } else {
            Some(None)
        }
    }

    /// Where flat point `f` shows in the image: through the plane whose
    /// unfolded rect holds it, or extrapolated through `prefer`.
    pub fn to_image(&self, f: P2, prefer: Option<usize>) -> Option<P2> {
        const SLACK: f64 = 1e-9;
        let inside = self.order(prefer).find_map(|m| {
            let (s, t) = m.flat.invert(f)?;
            let [u0, u1, v0, v1] = m.rect;
            (s >= u0 - SLACK && s <= u1 + SLACK && t >= v0 - SLACK && t <= v1 + SLACK)
                .then(|| m.to_image.apply(s, t))
                .flatten()
        });
        inside.or_else(|| {
            let m = self.order(prefer).next()?;
            let (s, t) = m.flat.invert(f)?;
            m.to_image.apply(s, t)
        })
    }

    /// Cancellable form of `to_image`; outer `None` means cancellation.
    pub fn to_image_cancellable(&self, f: P2, prefer: Option<usize>) -> Option<Option<P2>> {
        const SLACK: f64 = 1e-9;
        let job = crate::cancel::current();
        let mut completed = 0u64;
        let mut first = None;
        let inside = |m: &PlaneMap| {
            let (s, t) = m.flat.invert(f)?;
            let [u0, u1, v0, v1] = m.rect;
            (s >= u0 - SLACK && s <= u1 + SLACK && t >= v0 - SLACK && t <= v1 + SLACK)
                .then(|| m.to_image.apply(s, t))
                .flatten()
        };
        for m in &self.planes {
            if (completed > 0
                && completed.is_multiple_of(128)
                && crate::cancel::checkpoint(job.as_ref(), "vp-map-to-image", completed))
                || crate::cancel::cancelled(job.as_ref())
            {
                return None;
            }
            completed += 1;
            if Some(m.index) == prefer {
                if first.is_none() {
                    first = Some(m);
                }
                if let Some(found) = inside(m) {
                    return Some(Some(found));
                }
            }
        }
        for m in self.planes.iter().rev() {
            if (completed > 0
                && completed.is_multiple_of(128)
                && crate::cancel::checkpoint(job.as_ref(), "vp-map-to-image", completed))
                || crate::cancel::cancelled(job.as_ref())
            {
                return None;
            }
            completed += 1;
            if Some(m.index) != prefer {
                if first.is_none() {
                    first = Some(m);
                }
                if let Some(found) = inside(m) {
                    return Some(Some(found));
                }
            }
        }
        if crate::cancel::cancelled(job.as_ref()) {
            return None;
        }
        Some(first.and_then(|m| {
            let (s, t) = m.flat.invert(f)?;
            m.to_image.apply(s, t)
        }))
    }

    /// Plane `i`'s rect in flat space, as its four corners.
    pub fn flat_corners(&self, i: usize) -> Option<[P2; 4]> {
        let m = self.planes.iter().find(|m| m.index == i)?;
        let [u0, u1, v0, v1] = m.rect;
        Some([
            m.flat.apply(u0, v0),
            m.flat.apply(u1, v0),
            m.flat.apply(u1, v1),
            m.flat.apply(u0, v1),
        ])
    }

    /// Cancellable form of `image_bounds`.
    pub fn image_bounds_cancellable(&self) -> Option<[f64; 4]> {
        let job = crate::cancel::current();
        let mut b = [
            f64::INFINITY,
            f64::INFINITY,
            f64::NEG_INFINITY,
            f64::NEG_INFINITY,
        ];
        for (i, map) in self.planes.iter().enumerate() {
            if (i > 0
                && i.is_multiple_of(128)
                && crate::cancel::checkpoint(job.as_ref(), "vp-map-bounds", i as u64))
                || crate::cancel::cancelled(job.as_ref())
            {
                return None;
            }
            for p in map.quad {
                b = [b[0].min(p.0), b[1].min(p.1), b[2].max(p.0), b[3].max(p.1)];
            }
        }
        if crate::cancel::cancelled(job.as_ref()) {
            None
        } else {
            Some(b)
        }
    }

    /// The image bounding box of the family's planes, `[x0, y0, x1, y1]`.
    pub fn image_bounds(&self) -> [f64; 4] {
        let mut b = [
            f64::INFINITY,
            f64::INFINITY,
            f64::NEG_INFINITY,
            f64::NEG_INFINITY,
        ];
        for p in self.planes.iter().flat_map(|m| m.quad) {
            b = [b[0].min(p.0), b[1].min(p.1), b[2].max(p.0), b[3].max(p.1)];
        }
        b
    }
}

/// The family an image point falls in: the first valid plane (newest
/// first) containing it, as `(map, plane, flat point)`.
pub fn family_at(
    planes: &VpPlanes,
    p: P2,
    prefer: Option<usize>,
) -> Option<(FamilyMap, usize, P2)> {
    let mut order: Vec<usize> = prefer.into_iter().collect();
    order.extend((0..planes.len()).rev().filter(|&i| Some(i) != prefer));
    order.into_iter().find_map(|i| {
        if planes.validity(i) != Validity::Valid || !planes.contains(i, p) {
            return None;
        }
        let map = FamilyMap::new(planes, planes.root_of(i))?;
        let (plane, flat) = map.locate(p, Some(i))?;
        Some((map, plane, flat))
    })
}

#[cfg(test)]
mod cancellation_tests {
    use super::super::tests::{planes_with, square_on};
    use super::*;

    #[test]
    fn vp_family_map_cancellation_preserves_queries() {
        let mut planes = planes_with(square_on());
        planes.add(square_on());
        let map = FamilyMap::new(&planes, 0).unwrap();
        let rebuilt = FamilyMap::new_cancellable(&planes, 0).unwrap().unwrap();
        assert_eq!(rebuilt.image_bounds(), map.image_bounds());
        let mut crowded = map.clone();
        let first = crowded.planes[0].clone();
        crowded.planes.extend(std::iter::repeat_n(first, 255));
        for prefer in [None, Some(0), Some(999)] {
            for point in [(400.0, 300.0), (-1000.0, -1000.0)] {
                assert_eq!(
                    crowded.locate_cancellable(point, prefer),
                    Some(crowded.locate(point, prefer))
                );
                assert_eq!(
                    crowded.to_image_cancellable(point, prefer),
                    Some(crowded.to_image(point, prefer))
                );
            }
        }
        assert_eq!(
            crowded.image_bounds_cancellable(),
            Some(crowded.image_bounds())
        );
        for stage in [
            "vp-map-build",
            "vp-map-locate",
            "vp-map-to-image",
            "vp-map-bounds",
        ] {
            let token = pictura_core::job::JobProgress::new();
            let pause = crate::cancel::test_support::pause_once(&token, stage);
            let worker_token = token.clone();
            let candidate = crowded.clone();
            let candidate_planes = planes.clone();
            let worker = std::thread::spawn(move || {
                pictura_core::job::scope(&worker_token, || match stage {
                    "vp-map-build" => FamilyMap::new_cancellable(&candidate_planes, 0).is_none(),
                    "vp-map-locate" => candidate
                        .locate_cancellable((-1000.0, -1000.0), None)
                        .is_none(),
                    "vp-map-to-image" => candidate
                        .to_image_cancellable((-1000.0, -1000.0), None)
                        .is_none(),
                    _ => candidate.image_bounds_cancellable().is_none(),
                })
            });
            let reached = pause.wait();
            token.cancel();
            pause.release();
            assert!(worker.join().expect("family map worker panicked"));
            assert!(reached, "family map never reached {stage}");
            assert!(pause.completed_units() >= 1);
            assert!(!pause.did_work());
        }
    }
}
