//! `tiny-skia` paths as document-space subpaths.

use pictura_core::path::{PathPoint, Subpath};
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
