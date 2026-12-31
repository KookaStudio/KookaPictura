pub(super) use super::super::content_aware::{
    content_aware_active, content_aware_amount, content_aware_begin, content_aware_can_begin,
    content_aware_commit, content_aware_pending, content_aware_poll, content_aware_protect,
    content_aware_ready, content_aware_request, content_aware_set_options,
    content_aware_test_finished, content_aware_test_generation, content_aware_test_hold,
    content_aware_test_release, content_aware_test_started,
};
use super::*;

use super::super::super::document_session::{TransformMode, TransformSession, TransformTarget};
use super::super::super::helpers::memory_gate;
use super::super::geometry::{
    hit_test_quad, identity_transform, pivot_point, pivot_preset, projective_coefficients,
    quad_anchors, quad_driven, rect_center, session_quad, set_pivot, source_corners, store_quad,
    translate_to, MapParams,
};
use super::super::group::transform_group;
use super::super::mode_switch::{can_set_mode, switch_mode};
use super::super::perspective::drag_angle_degrees;
use super::super::session::can_begin_mode;
use core::pin::Pin;
use cxx_qt::CxxQtType;
use cxx_qt_lib::{QString, QStringList};
use pictura_render::Interpolation;

pub(super) fn path_transform_can_begin(
    view: &PictureView,
    components: &[i32],
    anchors: &[i32],
    repeat: bool,
) -> bool {
    super::super::path::can_begin(view, components, anchors, repeat)
}

pub(super) fn path_transform_begin(
    view: Pin<&mut PictureView>,
    components: &[i32],
    anchors: &[i32],
    mode: &QString,
    repeat: bool,
) -> bool {
    super::super::path::begin(view, components, anchors, mode, repeat)
}

pub(super) fn path_transform_active(view: &PictureView) -> bool {
    view.rust()
        .session
        .live
        .transform()
        .is_some_and(|s| s.path_transform.is_some())
}

pub(super) fn path_transform_has_repeat(view: &PictureView) -> bool {
    view.rust().session.last_path_transform.is_some()
}

pub(super) fn path_transform_repeat(mut view: Pin<&mut PictureView>) -> bool {
    let Some(last) = view.rust().session.last_path_transform else {
        return false;
    };
    let mut rust = view.as_mut().rust_mut();
    let Some(session) = rust.session.live.transform_mut() else {
        return false;
    };
    if session.path_transform.is_none() {
        return false;
    }
    let (cx, cy) = session.source_center();
    session.pivot = (cx + last.pivot_offset.0, cy + last.pivot_offset.1);
    session.pivot_origin = (cx, cy);
    session.scale_x = last.scale_x;
    session.scale_y = last.scale_y;
    session.angle = last.angle;
    session.skew_x = last.skew_x;
    session.skew_y = last.skew_y;
    session.dx = last.dx;
    session.dy = last.dy;
    session.grid_shift = (0.0, 0.0);
    true
}

/// The projective-mode readouts derived from the live quad: `(width_pct,
/// height_pct, angle_deg, h_skew_deg, v_skew_deg)`. The rotation is the
/// balanced estimate `(top_edge_angle − left_edge_deviation)/2`; the skews are
/// the edges' deviations from their axes relative to it. Inferred (no Adobe
/// oracle); a readout, not state.
pub(super) fn derived_readouts(session: &TransformSession) -> (f64, f64, f64, f64, f64) {
    let quad = session_quad(session);
    let (tl, tr, bl) = (quad[0], quad[1], quad[3]);
    let u = (tr.0 - tl.0, tr.1 - tl.1);
    let v = (bl.0 - tl.0, bl.1 - tl.1);
    let top_angle = u.1.atan2(u.0);
    let left_dev = v.0.atan2(v.1);
    let rotation = (top_angle - left_dev) / 2.0;
    let source = session.source_corners();
    let (w, h) = (source[1].0 - source[0].0, source[3].1 - source[0].1);
    let width_pct = if w > 0.0 {
        u.0.hypot(u.1) / w * 100.0
    } else {
        100.0
    };
    let height_pct = if h > 0.0 {
        v.0.hypot(v.1) / h * 100.0
    } else {
        100.0
    };
    (
        width_pct,
        height_pct,
        rotation.to_degrees(),
        (left_dev + rotation).to_degrees(),
        (top_angle - rotation).to_degrees(),
    )
}

pub(super) fn transform_session_mode(view: &PictureView) -> QString {
    view.rust()
        .session
        .live
        .transform()
        .map(|session| QString::from(session.mode.name()))
        .unwrap_or_default()
}

pub(super) fn transform_session_rect(view: &PictureView) -> QString {
    view.rust()
        .session
        .live
        .transform()
        .map(|session| {
            let rect = session.orig_rect;
            QString::from(format!(
                "{} {} {} {}",
                rect.left, rect.top, rect.right, rect.bottom
            ))
        })
        .unwrap_or_default()
}

pub(super) fn transform_is_identity(view: &PictureView) -> bool {
    let Some(session) = view.rust().session.live.transform() else {
        return true;
    };
    if session.path_transform.is_some() {
        return super::super::path::is_identity(session);
    }
    identity_transform(
        session_quad(session),
        session.orig_rect,
        MapParams::of(session),
        session.warp.as_ref(),
        quad_driven(session),
    )
}

pub(super) fn move_group_paths(view: &PictureView) -> QStringList {
    let mut out = QStringList::default();
    for path in view.move_group_paths().unwrap_or_default() {
        out.append(QString::from(path));
    }
    out
}

pub(super) fn layer_rect_extents(view: &PictureView, path: &QString) -> Vec<i32> {
    view.rust()
        .session
        .doc
        .as_ref()
        .and_then(|doc| pictura_render::resolve_path(doc, &path.to_string()))
        .map(|layer| layer.rect)
        .map_or_else(Vec::new, |rect| {
            vec![rect.left, rect.top, rect.right, rect.bottom]
        })
}

pub(super) fn layer_can_transform_mode(view: &PictureView, path: &QString, mode: &QString) -> bool {
    let mode = TransformMode::parse(&mode.to_string()).unwrap_or(TransformMode::Free);
    can_begin_mode(view.rust(), &path.to_string(), mode)
}

pub(super) fn layer_content_bounds_extents(view: &PictureView, path: &QString) -> Vec<i32> {
    view.rust()
        .session
        .doc
        .as_ref()
        .and_then(|doc| pictura_render::layer_content_bounds(doc, &path.to_string()))
        .map_or_else(Vec::new, |rect| {
            vec![rect.left, rect.top, rect.right, rect.bottom]
        })
}

pub(super) fn move_preview_base_origin(view: &PictureView) -> Vec<i32> {
    view.rust()
        .movement
        .base_origin
        .map_or_else(Vec::new, |(x, y)| vec![x, y])
}

pub(super) fn move_preview_scale(view: &PictureView) -> i32 {
    view.rust().movement.view.map_or(1, |view| view.scale())
}

pub(super) fn transform_preview_scale(view: &PictureView) -> i32 {
    let rust = view.rust();
    if rust.session.live.transform().is_some() {
        1 << rust.movement.level
    } else {
        1
    }
}

pub(super) fn set_transform_preview_pixels_for_test(pixels: i64) {
    super::super::session::set_transform_preview_pixels_for_test(pixels);
}

pub(super) fn move_preview_content_extents(view: &PictureView) -> Vec<i32> {
    view.rust().movement.view.map_or_else(Vec::new, |view| {
        let rect = view.content;
        vec![rect.left, rect.top, rect.right, rect.bottom]
    })
}

pub(super) fn move_preview_above_origin(view: &PictureView) -> Vec<i32> {
    view.rust()
        .movement
        .above_origin
        .map_or_else(Vec::new, |(x, y)| vec![x, y])
}

pub(super) fn move_preview_above_scale(view: &PictureView) -> i32 {
    view.rust().movement.above_scale
}

pub(super) fn move_preview_source_composition(view: &PictureView) -> bool {
    view.rust().movement.blend.is_some()
}

pub(super) fn move_preview_follow(view: Pin<&mut PictureView>, dx: i32, dy: i32) -> bool {
    view.follow_move_preview(dx, dy)
}

pub(super) fn controls_box_extents(view: &PictureView, path: &QString) -> Vec<i32> {
    let rust = view.rust();
    let Some(doc) = rust.session.doc.as_ref() else {
        return Vec::new();
    };
    let path = path.to_string();
    // With a selection that lifts, the box hugs the selected pixels a handle
    // gesture would lift and transform, as CS6 draws it.
    // A mask edit target under a selection keeps no box, as before the box
    // showed with selections.
    if rust.session.selection.is_some()
        && super::super::super::hit_testing::active_mask_target(rust).is_some()
    {
        return Vec::new();
    }
    if let Some(lifted) = super::super::session::lift_box(rust, &path) {
        return lifted.map_or_else(Vec::new, |rect| {
            vec![rect.left, rect.top, rect.right, rect.bottom]
        });
    }
    let mut bounds: Option<pictura_core::PsdRect> = None;
    for member in transform_group(rust, doc, &path) {
        if let Some(rect) = pictura_render::content_rect(doc, &member) {
            bounds = Some(bounds.map_or(rect, |bounds| bounds.union(rect)));
        }
    }
    bounds.map_or_else(Vec::new, |rect| {
        vec![rect.left, rect.top, rect.right, rect.bottom]
    })
}

/// The link set containing `path` as a cache key for the controls box; empty
/// when the layer is unlinked. Linking or unlinking changes the box's union
/// without changing the layer rect or history, so the box key needs it.
pub(super) fn layer_link_key(view: &PictureView, path: &QString) -> QString {
    let rust = view.rust();
    let Some(doc) = rust.session.doc.as_ref() else {
        return QString::default();
    };
    let members = super::super::link_members(rust, doc, &path.to_string());
    if members.len() <= 1 {
        return QString::default();
    }
    QString::from(members.join("\n"))
}

pub(super) fn controls_box_hit_test(
    left: i32,
    top: i32,
    right: i32,
    bottom: i32,
    x: f64,
    y: f64,
    zoom: f64,
) -> i32 {
    let rect = pictura_core::PsdRect {
        top,
        left,
        bottom,
        right,
    };
    hit_test_quad(&source_corners(rect), false, x, y, zoom)
}

pub(super) fn transform_quad_extents(view: &PictureView) -> Vec<f64> {
    let Some(session) = view.rust().session.live.transform() else {
        return Vec::new();
    };
    let quad = session_quad(session);
    let mut out = Vec::with_capacity(8);
    for (x, y) in quad {
        out.push(x);
        out.push(y);
    }
    out
}

pub(super) fn transform_preview_matrix_extents(view: &PictureView) -> Vec<f64> {
    let Some(session) = view.rust().session.live.transform() else {
        return Vec::new();
    };
    if session.warp.is_some() {
        return vec![1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0];
    }
    let coeffs = if quad_driven(session) {
        projective_coefficients(session.source_corners(), session_quad(session))
    } else {
        let params = MapParams::of(session);
        let a = params.linear();
        let (px, py) = params.pivot;
        let tx = px + params.dx - (a[0][0] * px + a[0][1] * py);
        let ty = py + params.dy - (a[1][0] * px + a[1][1] * py);
        Some([a[0][0], a[1][0], 0.0, a[0][1], a[1][1], 0.0, tx, ty, 1.0])
    };
    coeffs.map_or_else(Vec::new, |c| c.to_vec())
}

pub(super) fn transform_preview_local_matrix_extents(view: &PictureView) -> Vec<f64> {
    let rust = view.rust();
    let Some(session) = rust.session.live.transform() else {
        return Vec::new();
    };
    if session.warp.is_some() {
        return vec![1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0];
    }
    if rust.movement.layer.is_none() {
        return Vec::new();
    }
    let (x, y) = (f64::from(rust.movement.x), f64::from(rust.movement.y));
    if !quad_driven(session) {
        // The similarity map conjugated into the image's own coordinates:
        // `q_local = A·(p_local + o) + t − o` for the image origin `o`.
        let doc = transform_preview_matrix_extents(view);
        let [xx, xy, _, yx, yy, _, dx, dy, _] = doc[..] else {
            return Vec::new();
        };
        return vec![
            xx,
            xy,
            0.0,
            yx,
            yy,
            0.0,
            xx * x + yx * y + dx - x,
            xy * x + yy * y + dy - y,
            1.0,
        ];
    }
    let rect = session.orig_rect;
    let source = [
        (f64::from(rect.left) - x, f64::from(rect.top) - y),
        (f64::from(rect.right) - x, f64::from(rect.top) - y),
        (f64::from(rect.right) - x, f64::from(rect.bottom) - y),
        (f64::from(rect.left) - x, f64::from(rect.bottom) - y),
    ];
    let target = session_quad(session).map(|(qx, qy)| (qx - x, qy - y));
    projective_coefficients(source, target).map_or_else(Vec::new, |c| c.to_vec())
}

pub(super) fn transform_set_pivot(mut view: Pin<&mut PictureView>, x: f64, y: f64) -> bool {
    if !x.is_finite() || !y.is_finite() {
        return false;
    }
    let mut rust = view.as_mut().rust_mut();
    let Some(session) = rust.session.live.transform_mut() else {
        return false;
    };
    set_pivot(session, x, y)
}

pub(super) fn transform_set_position(mut view: Pin<&mut PictureView>, x: f64, y: f64) -> bool {
    if !x.is_finite() || !y.is_finite() {
        return false;
    }
    let mut rust = view.as_mut().rust_mut();
    let Some(session) = rust.session.live.transform_mut() else {
        return false;
    };
    session.grid_shift = (0.0, 0.0);
    translate_to(session, x, y)
}

pub(super) fn transform_shift_to_grid(mut view: Pin<&mut PictureView>, dx: f64, dy: f64) -> bool {
    let mut rust = view.as_mut().rust_mut();
    let Some(session) = rust.session.live.transform_mut() else {
        return false;
    };
    let (x, y) = pivot_point(session);
    if !translate_to(session, x + dx, y + dy) {
        return false;
    }
    session.grid_shift.0 += dx;
    session.grid_shift.1 += dy;
    true
}

pub(super) fn transform_set_pivot_preset(mut view: Pin<&mut PictureView>, anchor: i32) -> bool {
    if !(0..=8).contains(&anchor) {
        return false;
    }
    let mut rust = view.as_mut().rust_mut();
    let Some(session) = rust.session.live.transform_mut() else {
        return false;
    };
    let point = quad_anchors(&session_quad(session))[anchor as usize];
    set_pivot(session, point.0, point.1)
}

pub(super) fn transform_set_show_pivot(mut view: Pin<&mut PictureView>, on: bool) {
    if let Some(session) = view.as_mut().rust_mut().session.live.transform_mut() {
        session.show_pivot = on;
    }
}

pub(super) fn transform_set_controls(mut view: Pin<&mut PictureView>, controls: bool) {
    view.as_mut().rust_mut().movement.controls = controls;
}

pub(super) fn transform_controls_session(view: &PictureView) -> bool {
    view.rust().movement.controls
}

pub(super) fn transform_set_width(view: Pin<&mut PictureView>, pct: f64, link: bool) -> bool {
    set_scale_axis(view, pct, link, true)
}

pub(super) fn transform_set_height(view: Pin<&mut PictureView>, pct: f64, link: bool) -> bool {
    set_scale_axis(view, pct, link, false)
}

pub(super) fn set_scale_axis(
    mut view: Pin<&mut PictureView>,
    pct: f64,
    link: bool,
    horizontal: bool,
) -> bool {
    if !pct.is_finite() || pct.abs() < 1e-3 {
        return false;
    }
    let warped = {
        let mut rust = view.as_mut().rust_mut();
        let Some(session) = rust.session.live.transform_mut() else {
            return false;
        };
        if session.content_aware.is_some() && pct <= 0.0 {
            return false;
        }
        if session.mode.is_projective() {
            // W/H are readouts in a projective mode; angle/H/V edit the quad.
            return false;
        }
        let target = pct / 100.0;
        if horizontal {
            let factor = target / session.scale_x;
            session.scale_x = target;
            if link {
                session.scale_y *= factor;
            }
        } else {
            let factor = target / session.scale_y;
            session.scale_y = target;
            if link {
                session.scale_x *= factor;
            }
        }
        session.warp.is_some()
    };
    if warped {
        super::super::warp::refresh_warp_preview(view)
    } else {
        true
    }
}

pub(super) fn transform_set_angle(mut view: Pin<&mut PictureView>, degrees: f64) -> bool {
    if !degrees.is_finite() {
        return false;
    }
    let (changed, warped) = {
        let mut rust = view.as_mut().rust_mut();
        let Some(session) = rust.session.live.transform_mut() else {
            return false;
        };
        if session.content_aware.is_some() {
            return false;
        }
        if session.mode.is_projective() {
            let delta = degrees.to_radians() - derived_readouts(session).2.to_radians();
            let quad = session_quad(session);
            (
                rotate_quad_about(session, &quad, delta),
                session.warp.is_some(),
            )
        } else {
            session.angle = degrees.to_radians();
            (true, session.warp.is_some())
        }
    };
    if changed && warped {
        super::super::warp::refresh_warp_preview(view)
    } else {
        changed
    }
}

pub(super) fn transform_set_skew(
    mut view: Pin<&mut PictureView>,
    h_degrees: f64,
    v_degrees: f64,
) -> bool {
    if !h_degrees.is_finite() || !v_degrees.is_finite() {
        return false;
    }
    let (changed, warped) = {
        let mut rust = view.as_mut().rust_mut();
        let Some(session) = rust.session.live.transform_mut() else {
            return false;
        };
        if session.content_aware.is_some() {
            return false;
        }
        if session.mode.is_projective() {
            let (_, _, _, h, v) = derived_readouts(session);
            let quad = session_quad(session);
            (
                shear_quad_about(
                    session,
                    &quad,
                    (h_degrees - h).to_radians(),
                    (v_degrees - v).to_radians(),
                ),
                session.warp.is_some(),
            )
        } else {
            session.skew_x = h_degrees.to_radians();
            session.skew_y = v_degrees.to_radians();
            (true, session.warp.is_some())
        }
    };
    if changed && warped {
        super::super::warp::refresh_warp_preview(view)
    } else {
        changed
    }
}

pub(super) fn transform_set_interpolation(mut view: Pin<&mut PictureView>, id: &QString) -> bool {
    if content_aware_active(view.as_ref().get_ref()) {
        return false;
    }
    let Some(interpolation) = Interpolation::from_id(&id.to_string()) else {
        return false;
    };
    let mut rust = view.as_mut().rust_mut();
    let Some(session) = rust.session.live.transform_mut() else {
        return false;
    };
    session.interpolation = interpolation;
    true
}

pub(super) fn transform_pivot_x(view: &PictureView) -> f64 {
    view.rust()
        .session
        .live
        .transform()
        .map_or(0.0, |s| pivot_point(s).0)
}

pub(super) fn transform_pivot_y(view: &PictureView) -> f64 {
    view.rust()
        .session
        .live
        .transform()
        .map_or(0.0, |s| pivot_point(s).1)
}

pub(super) fn transform_pivot_preset(view: &PictureView) -> i32 {
    view.rust()
        .session
        .live
        .transform()
        .map_or(-1, pivot_preset)
}

/// The session origin: the reference point's document position when the
/// session began, or the carried origin after a projective mode switch. The
/// fixed base of the relative-positioning display.
pub(super) fn transform_pivot_origin_x(view: &PictureView) -> f64 {
    view.rust()
        .session
        .live
        .transform()
        .map_or(0.0, |s| s.pivot_origin.0)
}

pub(super) fn transform_pivot_origin_y(view: &PictureView) -> f64 {
    view.rust()
        .session
        .live
        .transform()
        .map_or(0.0, |s| s.pivot_origin.1)
}

pub(super) fn transform_show_pivot(view: &PictureView) -> bool {
    view.rust()
        .session
        .live
        .transform()
        .is_some_and(|s| s.show_pivot)
}

/// The horizontal scale as a percentage of the source rect: the stored scalar
/// in `Free`, the live quad's top edge in a projective mode.
pub(super) fn transform_width_pct(view: &PictureView) -> f64 {
    let Some(session) = view.rust().session.live.transform() else {
        return 100.0;
    };
    if session.mode.is_projective() {
        derived_readouts(session).0
    } else {
        session.scale_x.abs() * 100.0
    }
}

pub(super) fn transform_height_pct(view: &PictureView) -> f64 {
    let Some(session) = view.rust().session.live.transform() else {
        return 100.0;
    };
    if session.mode.is_projective() {
        derived_readouts(session).1
    } else {
        session.scale_y.abs() * 100.0
    }
}

pub(super) fn transform_angle_degrees(view: &PictureView) -> f64 {
    let Some(session) = view.rust().session.live.transform() else {
        return 0.0;
    };
    if session.mode.is_projective() {
        derived_readouts(session).2
    } else {
        session.angle.to_degrees()
    }
}

pub(super) fn transform_skew_h_degrees(view: &PictureView) -> f64 {
    let Some(session) = view.rust().session.live.transform() else {
        return 0.0;
    };
    if session.mode.is_projective() {
        derived_readouts(session).3
    } else {
        session.skew_x.to_degrees()
    }
}

pub(super) fn transform_skew_v_degrees(view: &PictureView) -> f64 {
    let Some(session) = view.rust().session.live.transform() else {
        return 0.0;
    };
    if session.mode.is_projective() {
        derived_readouts(session).4
    } else {
        session.skew_y.to_degrees()
    }
}

pub(super) fn transform_interpolation_id(view: &PictureView) -> QString {
    view.rust()
        .session
        .live
        .transform()
        .map(|s| QString::from(s.interpolation.id()))
        .unwrap_or_else(|| QString::from(Interpolation::Bicubic.id()))
}

/// Rotate `quad` about the reference point by `delta`; degenerate results are
/// refused.
pub(super) fn rotate_quad_about(
    session: &mut TransformSession,
    quad: &[(f64, f64); 4],
    delta: f64,
) -> bool {
    if !delta.is_finite() {
        return false;
    }
    let (sin, cos) = delta.sin_cos();
    let (px, py) = pivot_point(session);
    let mut out = *quad;
    for corner in &mut out {
        let (x, y) = (corner.0 - px, corner.1 - py);
        *corner = (px + cos * x - sin * y, py + sin * x + cos * y);
    }
    store_quad(session, out)
}

/// Shear `quad` about the reference point in document space by `(dh, dv)`;
/// degenerate results are refused.
pub(super) fn shear_quad_about(
    session: &mut TransformSession,
    quad: &[(f64, f64); 4],
    dh: f64,
    dv: f64,
) -> bool {
    if !dh.is_finite() || !dv.is_finite() {
        return false;
    }
    let (th, tv) = (dh.tan(), dv.tan());
    let (px, py) = pivot_point(session);
    let mut out = *quad;
    for corner in &mut out {
        let (x, y) = (corner.0 - px, corner.1 - py);
        *corner = (px + x + th * y, py + tv * x + y);
    }
    store_quad(session, out)
}

pub(super) fn transform_begin_free_perspective(mut view: Pin<&mut PictureView>) -> bool {
    let mut rust = view.as_mut().rust_mut();
    let Some(session) = rust.session.live.transform_mut() else {
        return false;
    };
    if session.mode != TransformMode::Free
        || !session.dragging
        || !(0..=3).contains(&session.handle)
        || session.warp_editing
        || session.type_layer
    {
        return false;
    }
    let source = session.source_corners();
    session.base_quad.get_or_insert(source);
    session.free_perspective = true;
    session.free_distort = false;
    session.free_skew = false;
    true
}

pub(super) fn transform_begin_free_distort(mut view: Pin<&mut PictureView>) -> bool {
    let mut rust = view.as_mut().rust_mut();
    let Some(session) = rust.session.live.transform_mut() else {
        return false;
    };
    if session.mode != TransformMode::Free
        || !session.dragging
        || !(0..=3).contains(&session.handle)
        || session.warp_editing
        || session.type_layer
    {
        return false;
    }
    let source = session.source_corners();
    session.base_quad.get_or_insert(source);
    session.free_distort = true;
    session.free_skew = false;
    session.free_perspective = false;
    true
}

pub(super) fn transform_begin_free_skew(mut view: Pin<&mut PictureView>) -> bool {
    let mut rust = view.as_mut().rust_mut();
    let Some(session) = rust.session.live.transform_mut() else {
        return false;
    };
    if session.mode != TransformMode::Free
        || !session.dragging
        || !(4..=7).contains(&session.handle)
        || session.warp_editing
    {
        return false;
    }
    let source = session.source_corners();
    session.base_quad.get_or_insert(source);
    session.free_skew = true;
    session.free_distort = false;
    session.free_perspective = false;
    true
}

pub(super) fn transform_drag_angle_degrees(view: &PictureView) -> f64 {
    view.rust()
        .session
        .live
        .transform()
        .and_then(drag_angle_degrees)
        .unwrap_or(f64::NAN)
}

/// The exact transform commands that apply to the open session in one step.
#[derive(Clone, Copy)]
pub(super) enum TransformOp {
    Rotate180,
    Rotate90Cw,
    Rotate90Ccw,
    FlipHorizontal,
    FlipVertical,
}

impl TransformOp {
    fn parse(name: &str) -> Option<Self> {
        match name {
            "rotate180" => Some(Self::Rotate180),
            "rotate90cw" => Some(Self::Rotate90Cw),
            "rotate90ccw" => Some(Self::Rotate90Ccw),
            "flipHorizontal" => Some(Self::FlipHorizontal),
            "flipVertical" => Some(Self::FlipVertical),
            _ => None,
        }
    }
}

pub(super) fn transform_apply(mut view: Pin<&mut PictureView>, op: &QString) -> bool {
    if content_aware_active(view.as_ref().get_ref()) {
        return false;
    }
    let Some(op) = TransformOp::parse(&op.to_string()) else {
        return false;
    };
    let (changed, warped) = {
        let mut rust = view.as_mut().rust_mut();
        let Some(session) = rust.session.live.transform_mut() else {
            return false;
        };
        // With a stored warp, the quad is the frame applied after the mesh;
        // the exact command still turns that frame.
        if session.mode.is_projective() {
            let quad = session_quad(session);
            let changed = match op {
                TransformOp::Rotate180 => rotate_quad_about(session, &quad, std::f64::consts::PI),
                TransformOp::Rotate90Cw => {
                    rotate_quad_about(session, &quad, std::f64::consts::FRAC_PI_2)
                }
                TransformOp::Rotate90Ccw => {
                    rotate_quad_about(session, &quad, -std::f64::consts::FRAC_PI_2)
                }
                TransformOp::FlipHorizontal => reflect_quad_about(session, &quad, true),
                TransformOp::FlipVertical => reflect_quad_about(session, &quad, false),
            };
            (changed, session.warp.is_some())
        } else {
            match op {
                TransformOp::Rotate180 => session.angle += std::f64::consts::PI,
                TransformOp::Rotate90Cw => session.angle += std::f64::consts::FRAC_PI_2,
                TransformOp::Rotate90Ccw => session.angle -= std::f64::consts::FRAC_PI_2,
                TransformOp::FlipHorizontal => session.scale_x = -session.scale_x,
                TransformOp::FlipVertical => session.scale_y = -session.scale_y,
            }
            (true, session.warp.is_some())
        }
    };
    if changed && warped {
        super::super::warp::refresh_warp_preview(view)
    } else {
        changed
    }
}

pub(super) fn transform_set_mode(mut view: Pin<&mut PictureView>, mode: &QString) -> bool {
    let Some(mode) = TransformMode::parse(&mode.to_string()) else {
        return false;
    };
    let mut rust = view.as_mut().rust_mut();
    rust.session
        .live
        .transform_mut()
        .is_some_and(|session| switch_mode(session, mode))
}

pub(super) fn transform_can_set_mode(view: &PictureView, mode: &QString) -> bool {
    let Some(mode) = TransformMode::parse(&mode.to_string()) else {
        return false;
    };
    view.rust()
        .session
        .live
        .transform()
        .is_some_and(|session| can_set_mode(session, mode))
}

pub(super) fn transform_repeat(mut view: Pin<&mut PictureView>) -> bool {
    let Some(last) = view.rust().session.last_transform else {
        return false;
    };
    let mut rust = view.as_mut().rust_mut();
    let Some(session) = rust.session.live.transform_mut() else {
        return false;
    };
    if session.warp.is_some() || session.mode.is_projective() {
        return false;
    }
    let (cx, cy) = rect_center(session.orig_rect);
    session.pivot = (cx + last.pivot_offset.0, cy + last.pivot_offset.1);
    session.pivot_origin = (cx, cy);
    session.scale_x = last.scale_x;
    session.scale_y = last.scale_y;
    session.angle = last.angle;
    session.skew_x = last.skew_x;
    session.skew_y = last.skew_y;
    session.dx = last.dx;
    session.dy = last.dy;
    session.grid_shift = (0.0, 0.0);
    true
}

pub(super) fn transform_has_repeat(view: &PictureView) -> bool {
    view.rust().session.last_transform.is_some()
}

pub(super) fn transform_set_history_label(mut view: Pin<&mut PictureView>, label: &QString) {
    if let Some(session) = view.as_mut().rust_mut().session.live.transform_mut() {
        session.history_label = label.to_string();
    }
}

/// Reflect `quad` about the reference point's horizontal or vertical axis;
/// degenerate results are refused.
pub(super) fn reflect_quad_about(
    session: &mut TransformSession,
    quad: &[(f64, f64); 4],
    horizontal: bool,
) -> bool {
    let (px, py) = pivot_point(session);
    let mut out = *quad;
    for corner in &mut out {
        if horizontal {
            corner.0 = 2.0 * px - corner.0;
        } else {
            corner.1 = 2.0 * py - corner.1;
        }
    }
    store_quad(session, out)
}

pub(super) fn transform_session_is_selection(view: &PictureView) -> bool {
    view.rust().selection_transform_live()
}

/// Begin a Transform Selection session on the live selection border.
pub(super) fn begin_transform_selection(mut view: Pin<&mut PictureView>) -> bool {
    memory_gate::clear();
    view.as_mut().settle_pending_composite();
    let begun = view.as_mut().rust_mut().begin_selection_transform();
    if begun {
        view.as_mut().clear_transform_preview();
    }
    begun
}

pub(super) fn transform_selection_contour_extents(view: &PictureView) -> Vec<f64> {
    view.rust().selection_transform_contour()
}

pub(super) fn transform_last_target(view: &PictureView) -> QString {
    match view.rust().session.last_transform.as_ref() {
        Some(repeat) if repeat.target == TransformTarget::Selection => QString::from("selection"),
        Some(_) => QString::from("layer"),
        None => QString::default(),
    }
}
