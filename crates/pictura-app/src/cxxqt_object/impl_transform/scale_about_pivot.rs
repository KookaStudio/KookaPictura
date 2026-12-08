//! The point a handle scale keeps fixed: the opposite handle, or with Alt the
//! reference point, as CS6's Alt-drag of a Free Transform handle (#1723).
//! Inferred from the CS6 manual; no Adobe pixel oracle.

use super::geometry::opposite_handle;

/// The source-frame anchor of a scale by handle `h` of `handles`. Without a
/// `pivot` it is the opposite handle. With one, a corner anchors on the pivot,
/// and a side handle on the pivot's coordinate along its own axis only, so the
/// handle and the anchor share a line and the other axis stays unscaled.
pub(super) fn scale_anchor(
    handles: &[(f64, f64); 8],
    h: i32,
    pivot: Option<(f64, f64)>,
) -> (f64, f64) {
    let handle = handles[h as usize];
    match (pivot, h) {
        (None, _) => handles[opposite_handle(h) as usize],
        (Some(p), 4 | 6) => (handle.0, p.1),
        (Some(p), 5 | 7) => (p.0, handle.1),
        (Some(p), _) => p,
    }
}

#[cfg(test)]
mod tests {
    use super::super::super::document_session::{TransformMode, TransformSession, TransformTarget};
    use super::super::geometry::{gesture_scale, pivot_point, session_quad, source_corners};
    use super::super::perspective::{gesture_perspective, gesture_scale_base};
    use pictura_core::PsdRect;

    fn rect100() -> PsdRect {
        PsdRect {
            top: 0,
            left: 0,
            bottom: 100,
            right: 100,
        }
    }

    /// A `Free` session over a 100×100 rect with the pivot moved off-centre.
    fn session() -> TransformSession {
        let mut s = TransformSession::new(
            TransformTarget::Layer,
            "0".to_string(),
            vec![("0".to_string(), rect100())],
            rect100(),
            TransformMode::Free,
            false,
            "Free Transform",
        );
        s.dragging = true;
        s.pivot = (30.0, 40.0);
        s
    }

    /// Press `handle` at `(x, y)` the way `transform_press` does.
    fn press(s: &mut TransformSession, handle: i32, x: f64, y: f64) {
        s.handle = handle;
        s.press_x = x;
        s.press_y = y;
        s.start = [s.scale_x, s.scale_y, s.angle, s.dx, s.dy];
        s.start_quad = session_quad(s);
        s.start_pivot = pivot_point(s);
        s.perspective_side = None;
    }

    fn close(a: (f64, f64), b: (f64, f64)) -> bool {
        (a.0 - b.0).abs() < 1e-6 && (a.1 - b.1).abs() < 1e-6
    }

    #[test]
    fn alt_corner_scale_keeps_the_pivot_fixed() {
        let mut s = session();
        press(&mut s, 2, 100.0, 100.0);
        assert!(gesture_scale(&mut s, 115.0, 130.0, false, true));
        let (fx, fy) = (85.0 / 70.0, 1.5);
        assert!((s.scale_x - fx).abs() < 1e-9 && (s.scale_y - fy).abs() < 1e-9);
        assert!(
            close(pivot_point(&s), (30.0, 40.0)),
            "{:?}",
            pivot_point(&s)
        );
        let quad = session_quad(&s);
        for (after, before) in quad.iter().zip(source_corners(rect100())) {
            let want = (30.0 + fx * (before.0 - 30.0), 40.0 + fy * (before.1 - 40.0));
            assert!(close(*after, want), "{quad:?}");
        }
        assert!(
            quad[0].0 < 0.0 && quad[0].1 < 0.0,
            "the opposite corner moves"
        );
    }

    #[test]
    fn alt_edge_scale_leaves_the_other_axis() {
        let mut s = session();
        press(&mut s, 5, 100.0, 50.0);
        assert!(gesture_scale(&mut s, 130.0, 70.0, false, true));
        assert!((s.scale_x - 100.0 / 70.0).abs() < 1e-9);
        assert!((s.scale_y - 1.0).abs() < 1e-9, "y stays 1.0");
        assert!(close(pivot_point(&s), (30.0, 40.0)));
        let quad = session_quad(&s);
        assert!(quad[0].0 < 0.0, "the left side moves left: {quad:?}");
        assert!(close((quad[0].1, quad[3].1), (0.0, 100.0)), "{quad:?}");
    }

    #[test]
    fn alt_shift_corner_scales_uniformly_about_the_pivot() {
        let mut s = session();
        press(&mut s, 2, 100.0, 100.0);
        assert!(gesture_scale(&mut s, 115.0, 130.0, true, true));
        assert!((s.scale_x - 1.5).abs() < 1e-9 && (s.scale_y - 1.5).abs() < 1e-9);
        assert!(close(pivot_point(&s), (30.0, 40.0)));
    }

    #[test]
    fn alt_scale_recomputes_from_the_press() {
        let fresh = |alt: bool| {
            let mut s = session();
            press(&mut s, 2, 100.0, 100.0);
            assert!(gesture_scale(&mut s, 115.0, 130.0, false, alt));
            session_quad(&s)
        };
        let (anchored, centred) = (fresh(false), fresh(true));
        assert!(close(anchored[0], (0.0, 0.0)), "the opposite corner stays");
        let mut s = session();
        press(&mut s, 2, 100.0, 100.0);
        for alt in [true, false, true, false] {
            assert!(gesture_scale(&mut s, 115.0, 130.0, false, alt));
            let want = if alt { centred } else { anchored };
            let got = session_quad(&s);
            assert!(got.iter().zip(&want).all(|(a, b)| close(*a, *b)), "{got:?}");
        }
    }

    #[test]
    fn alt_scale_base_keeps_the_pivot_fixed() {
        let mut s = session();
        s.pivot = (50.0, 50.0);
        press(&mut s, 1, 100.0, 0.0);
        s.base_quad = Some(source_corners(rect100()));
        s.free_perspective = true;
        assert!(gesture_perspective(&mut s, 1, 120.0, 0.0));
        s.free_perspective = false;
        let before = session_quad(&s);
        let right = (
            (before[1].0 + before[2].0) / 2.0,
            (before[1].1 + before[2].1) / 2.0,
        );
        press(&mut s, 5, right.0, right.1);
        let pivot_before = pivot_point(&s);
        assert!(gesture_scale_base(
            &mut s,
            right.0 + 30.0,
            right.1,
            false,
            true
        ));
        let after = session_quad(&s);
        assert!(
            close(pivot_point(&s), pivot_before),
            "{:?} vs {pivot_before:?}",
            pivot_point(&s)
        );
        assert!(
            after[0].0 < before[0].0 - 1e-3 && after[3].0 < before[3].0 - 1e-3,
            "the left side moves: {after:?}"
        );
    }
}
