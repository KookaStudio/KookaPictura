//! Smoothing: the path from the last sample to a new one as a curve.

/// The points from `p1` to `p2` (excluding `p1`, ending at `p2`) along a
/// cubic Hermite curve whose tangent at `p1` is the Catmull-Rom chord
/// `(p2 − p0) / 2` and at `p2` the incoming chord. Without both earlier
/// samples it is the straight segment. One-sided at `p2`, so it paints as
/// the samples arrive instead of one sample late.
/// ponytail: CS6's smoothing filter is closed; this rounds corners between
/// samples and keeps collinear input straight, without CS6's input lag.
pub(super) fn smooth_path(
    p0: Option<(f32, f32)>,
    p1: Option<(f32, f32)>,
    p2: (f32, f32),
) -> Vec<(f32, f32)> {
    let (Some(p0), Some(p1)) = (p0, p1) else {
        return vec![p2];
    };
    let chord = ((p2.0 - p1.0).powi(2) + (p2.1 - p1.1).powi(2)).sqrt();
    let pieces = (chord / 2.0).ceil().clamp(1.0, 64.0) as usize;
    let start_tangent = ((p2.0 - p0.0) * 0.5, (p2.1 - p0.1) * 0.5);
    let end_tangent = (p2.0 - p1.0, p2.1 - p1.1);
    (1..=pieces)
        .map(|k| {
            let t = k as f32 / pieces as f32;
            let (t2, t3) = (t * t, t * t * t);
            let h00 = 2.0 * t3 - 3.0 * t2 + 1.0;
            let h10 = t3 - 2.0 * t2 + t;
            let h01 = -2.0 * t3 + 3.0 * t2;
            let h11 = t3 - t2;
            (
                h00 * p1.0 + h10 * start_tangent.0 + h01 * p2.0 + h11 * end_tangent.0,
                h00 * p1.1 + h10 * start_tangent.1 + h01 * p2.1 + h11 * end_tangent.1,
            )
        })
        .collect()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn straight_without_history() {
        assert_eq!(
            smooth_path(None, Some((0.0, 0.0)), (10.0, 0.0)),
            vec![(10.0, 0.0)]
        );
        assert_eq!(smooth_path(None, None, (3.0, 4.0)), vec![(3.0, 4.0)]);
    }

    #[test]
    fn ends_on_the_sample_and_keeps_lines_straight() {
        let path = smooth_path(Some((0.0, 0.0)), Some((10.0, 0.0)), (20.0, 0.0));
        assert_eq!(*path.last().unwrap(), (20.0, 0.0));
        assert!(path.iter().all(|&(_, y)| y.abs() < 1e-4), "{path:?}");
        assert!(
            path.windows(2).all(|w| w[1].0 > w[0].0),
            "monotone: {path:?}"
        );
    }

    #[test]
    fn rounds_a_corner() {
        // A right-angle turn at (10, 0): the straight segment runs along
        // x = 10; the curve leaves it, carried by the incoming direction.
        let path = smooth_path(Some((0.0, 0.0)), Some((10.0, 0.0)), (10.0, 10.0));
        let bow = path.iter().map(|&(x, _)| x).fold(f32::MIN, f32::max);
        assert!(bow > 10.5, "the curve bows out of the corner: {path:?}");
        assert_eq!(*path.last().unwrap(), (10.0, 10.0));
    }
}
