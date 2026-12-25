//! `tiny-skia` paths as document-space subpaths.

use pictura_core::path::{PathPoint, Subpath};
use pictura_core::VectorFillRule;
use resvg::tiny_skia::{Path, PathSegment, PathStroker, Point, Transform};
use resvg::usvg;

/// Two points this close are one knot.
const JOIN: f64 = 1e-4;

fn near(a: (f64, f64), b: (f64, f64)) -> bool {
    (a.0 - b.0).abs() < JOIN && (a.1 - b.1).abs() < JOIN
}

/// `path` sent through `transform`; `None` when a point is not finite or no
/// subpath draws anything.
pub(super) fn subpaths(path: &Path, transform: Transform) -> Option<Vec<Subpath>> {
    let row = [
        transform.sx,
        transform.ky,
        transform.kx,
        transform.sy,
        transform.tx,
        transform.ty,
    ]
    .map(f64::from);
    let send = |p: Point| {
        let (x, y) = (f64::from(p.x), f64::from(p.y));
        (
            row[0] * x + row[2] * y + row[4],
            row[1] * x + row[3] * y + row[5],
        )
    };
    let mut out: Vec<Subpath> = Vec::new();
    let mut current = Subpath::default();
    let corner = |anchor| PathPoint {
        anchor,
        in_handle: None,
        out_handle: None,
        smooth: false,
    };
    let curve = |current: &mut Subpath, c1, c2, end| {
        if let Some(last) = current.points.last_mut() {
            last.out_handle = (!near(c1, last.anchor)).then_some(c1);
        }
        let mut point = corner(end);
        point.in_handle = (!near(c2, end)).then_some(c2);
        current.points.push(point);
    };
    for segment in path.segments() {
        match segment {
            PathSegment::MoveTo(p) => {
                finish(&mut out, std::mem::take(&mut current));
                current.points.push(corner(send(p)));
            }
            PathSegment::LineTo(p) => current.points.push(corner(send(p))),
            PathSegment::QuadTo(c, p) => {
                let (c, end) = (send(c), send(p));
                let start = current.points.last()?.anchor;
                let lift = |from: (f64, f64)| {
                    (
                        from.0 + (c.0 - from.0) * 2.0 / 3.0,
                        from.1 + (c.1 - from.1) * 2.0 / 3.0,
                    )
                };
                curve(&mut current, lift(start), lift(end), end);
            }
            PathSegment::CubicTo(c1, c2, p) => curve(&mut current, send(c1), send(c2), send(p)),
            PathSegment::Close => {
                let start = current.points.first().copied();
                current.closed = true;
                finish(&mut out, std::mem::take(&mut current));
                // Drawing may go on from the closed subpath's start.
                current.points.extend(start.map(|p| corner(p.anchor)));
            }
        }
    }
    finish(&mut out, current);
    let finite = |p: (f64, f64)| p.0.is_finite() && p.1.is_finite();
    let valid = out.iter().flat_map(|s| &s.points).all(|p| {
        finite(p.anchor) && p.in_handle.is_none_or(finite) && p.out_handle.is_none_or(finite)
    });
    (valid && !out.is_empty()).then_some(out)
}

/// Keep `subpath` if it has a segment, dropping a closing knot that repeats
/// the first and marking smooth knots.
fn finish(out: &mut Vec<Subpath>, mut subpath: Subpath) {
    if subpath.closed && subpath.points.len() > 1 {
        let last = subpath.points[subpath.points.len() - 1];
        if near(last.anchor, subpath.points[0].anchor) {
            subpath.points.pop();
            subpath.points[0].in_handle = last.in_handle;
        }
        if let [knot] = subpath.points.as_mut_slice() {
            let middle = split_loop(knot);
            subpath.points.extend(middle);
        }
    }
    if subpath.points.len() < 2 {
        return;
    }
    for point in &mut subpath.points {
        if let (Some(a), Some(b)) = (point.in_handle, point.out_handle) {
            let (ax, ay) = (point.anchor.0 - a.0, point.anchor.1 - a.1);
            let (bx, by) = (b.0 - point.anchor.0, b.1 - point.anchor.1);
            let lengths = ax.hypot(ay) * bx.hypot(by);
            point.smooth = ax * bx + ay * by > lengths * 0.999_999;
        }
    }
    out.push(subpath);
}

/// Halve a curve that starts and ends at `knot`: one knot is no segment.
/// Returns the knot halfway, or `None` when there is no curve.
fn split_loop(knot: &mut PathPoint) -> Option<PathPoint> {
    if knot.in_handle.is_none() && knot.out_handle.is_none() {
        return None;
    }
    let mid = |a: (f64, f64), b: (f64, f64)| ((a.0 + b.0) / 2.0, (a.1 + b.1) / 2.0);
    let end = knot.anchor;
    let (c1, c2) = (
        knot.out_handle.unwrap_or(end),
        knot.in_handle.unwrap_or(end),
    );
    let (first, inner, last) = (mid(end, c1), mid(c1, c2), mid(c2, end));
    let (before, after) = (mid(first, inner), mid(inner, last));
    knot.out_handle = Some(first);
    knot.in_handle = Some(last);
    Some(PathPoint {
        anchor: mid(before, after),
        in_handle: Some(before),
        out_handle: Some(after),
        smooth: true,
    })
}

/// The outline as SVG fills it: every subpath closed.
pub(super) fn filled(mut outline: Vec<Subpath>) -> Vec<Subpath> {
    for subpath in &mut outline {
        subpath.closed = true;
    }
    outline
}

/// The area `stroke` covers, to be filled nonzero.
pub(super) fn stroke_outline(
    path: &Path,
    stroke: &usvg::Stroke,
    transform: Transform,
) -> Option<Vec<Subpath>> {
    let scale = PathStroker::compute_resolution_scale(&transform);
    let stroke = stroke.to_tiny_skia();
    let dashed = match &stroke.dash {
        Some(dash) => Some(path.dash(dash, scale)?),
        None => None,
    };
    let outline = dashed.as_ref().unwrap_or(path).stroke(&stroke, scale)?;
    Some(filled(subpaths(&outline, transform)?))
}

/// The factor of a transform that keeps every angle, or `None`.
pub(super) fn uniform_scale(t: Transform) -> Option<f64> {
    let [sx, ky, kx, sy] = [t.sx, t.ky, t.kx, t.sy].map(f64::from);
    let (x, y) = (sx.hypot(ky), kx.hypot(sy));
    let slack = 1e-4 * x.max(y);
    (x > 0.0 && (x - y).abs() <= slack && (sx * kx + ky * sy).abs() <= slack * x).then_some(x)
}

/// Whether every subpath is closed and made of horizontal and vertical lines.
pub(super) fn is_axis_aligned(outline: &[Subpath]) -> bool {
    outline.iter().all(|subpath| {
        subpath.closed
            && (0..subpath.segment_count()).all(|i| {
                subpath.segment(i).is_some_and(|[a, c1, c2, b]| {
                    let straight = near(a, c1) && near(c2, b);
                    straight && ((a.0 - b.0).abs() < JOIN || (a.1 - b.1).abs() < JOIN)
                })
            })
    })
}

/// Whether `outline` stays at least `margin` inside a canvas of `size`.
pub(super) fn is_inside(outline: &[Subpath], margin: f64, size: (u32, u32)) -> bool {
    let fits = |v: f64, limit: u32| v >= margin - JOIN && v <= f64::from(limit) - margin + JOIN;
    outline
        .iter()
        .flat_map(|subpath| &subpath.points)
        .all(|point| fits(point.anchor.0, size.0) && fits(point.anchor.1, size.1))
}

/// More edges than this are not compared pair by pair.
const MAX_COMPARED_EDGES: usize = 512;

/// Whether every edge of an axis-aligned `outline` is also an edge of its
/// filled area: no two edges cross or touch, and each subpath has fill on
/// exactly one side.
pub(super) fn edges_bound_fill(outline: &[Subpath], rule: VectorFillRule) -> bool {
    struct Edge {
        subpath: usize,
        index: usize,
        from: (f64, f64),
        to: (f64, f64),
    }
    let mut edges = Vec::new();
    for (subpath, path) in outline.iter().enumerate() {
        for index in 0..path.segment_count() {
            let Some([from, _, _, to]) = path.segment(index) else {
                return false;
            };
            edges.push(Edge {
                subpath,
                index,
                from,
                to,
            });
        }
    }
    if edges.len() > MAX_COMPARED_EDGES {
        return false;
    }
    let apart = edges.iter().enumerate().all(|(at, a)| {
        edges[at + 1..].iter().all(|b| {
            let shared = |a0: f64, a1: f64, b0: f64, b1: f64| {
                a0.max(a1).min(b0.max(b1)) - a0.min(a1).max(b0.min(b1))
            };
            let x = shared(a.from.0, a.to.0, b.from.0, b.to.0);
            let y = shared(a.from.1, a.to.1, b.from.1, b.to.1);
            let last = outline[a.subpath].segment_count() - 1;
            let neighbours = a.subpath == b.subpath
                && (b.index == a.index + 1 || (a.index == 0 && b.index == last));
            if neighbours {
                // They meet in their common knot and nowhere else.
                x < JOIN && y < JOIN
            } else {
                x < -JOIN || y < -JOIN
            }
        })
    });
    // With no edge meeting another, the winding beside a subpath is the same
    // all along it.
    apart
        && outline.iter().enumerate().all(|(index, path)| {
            let Some(start) = path.points.first().map(|point| point.anchor) else {
                return false;
            };
            let outside: i32 = edges
                .iter()
                .filter(|edge| edge.subpath != index && edge.from.0 > start.0)
                .map(|edge| {
                    let (from, to) = (edge.from.1 <= start.1, edge.to.1 <= start.1);
                    i32::from(from) - i32::from(to)
                })
                .sum();
            let area: f64 = edges
                .iter()
                .filter(|edge| edge.subpath == index)
                .map(|edge| edge.from.0 * edge.to.1 - edge.to.0 * edge.from.1)
                .sum();
            let inside = outside + if area > 0.0 { 1 } else { -1 };
            match rule {
                VectorFillRule::NonZero => (outside == 0) != (inside == 0),
                VectorFillRule::EvenOdd => true,
            }
        })
}
