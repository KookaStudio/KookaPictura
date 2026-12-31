use super::super::document_session::{TransformMode, TransformSession};
use super::super::layer_codec::{parse_anchor, parse_resample};
use super::super::qobject;
use super::distort::{gesture_distort, gesture_free_distort};
use super::geometry::{
    gesture_rotate, gesture_scale, gesture_translate, handle_points, hit_test_quad, pivot_drag,
    pivot_hit, pivot_point, session_quad, MOVE_HANDLE, PIVOT_HANDLE, ROTATE_HANDLE,
};
use super::perspective::{gesture_perspective, gesture_scale_base};
use super::skew::{gesture_free_skew, gesture_skew};
use super::translate_move_group;
use super::warp::{refresh_warp_preview, warp_hit_test, warp_move, warp_press};
use crate::cxxqt_object::edit::Edit;
use crate::cxxqt_object::impl_core::{document_engine_error, JobBar, Outcome};
use crate::cxxqt_object::state::PictureViewRust;
use core::pin::Pin;
use cxx_qt::CxxQtType;
use cxx_qt_lib::QString;
use pictura_error::ErrorCode;

/// Trim every moved pixel layer to its content after a committed translation.
/// Only fully transparent padding is dropped, so the composite is unchanged.
fn trim_moved(doc: &mut pictura_core::Document, paths: &[String]) {
    for path in paths {
        pictura_render::trim_to_content(doc, path);
    }
}

/// Hit-test the session's box through its mode: a Scale session has no rotate
/// band, and a Rotate session turns every scale handle into the rotate handle.
fn mode_hit(session: &TransformSession, quad: &[(f64, f64); 4], x: f64, y: f64, zoom: f64) -> i32 {
    let hit = hit_test_quad(quad, session.mode.is_projective(), x, y, zoom);
    match session.mode {
        TransformMode::Scale if hit == ROTATE_HANDLE => -1,
        TransformMode::Rotate if (0..=7).contains(&hit) => ROTATE_HANDLE,
        _ => hit,
    }
}

/// Where the pressed scale handle goes for the pointer at `(x, y)`: it keeps
/// its distance from where it was grabbed, as in the other gestures.
fn dragged_handle(session: &TransformSession, x: f64, y: f64) -> (f64, f64) {
    let handle = handle_points(&session.start_quad)[session.handle as usize];
    (
        handle.0 + x - session.press_x,
        handle.1 + y - session.press_y,
    )
}

impl qobject::PictureView {
    /// Begin a drag at document-space `(x, y)`; returns the hit handle
    /// (0..=7 scale, 8 rotate, 9 move) or -1 when nothing was hit.
    pub fn transform_press(
        mut self: Pin<&mut Self>,
        x: f64,
        y: f64,
        zoom: f64,
        _shift: bool,
        _alt: bool,
    ) -> i32 {
        let (hit, start_quad) = {
            let rust = self.rust();
            match rust.session.live.transform() {
                Some(session) if session.warp_editing => {
                    let hit = warp_hit_test(session, x, y, zoom);
                    (hit, session_quad(session))
                }
                Some(session) => {
                    if pivot_hit(session, x, y, zoom) {
                        (PIVOT_HANDLE, session_quad(session))
                    } else {
                        let quad = session_quad(session);
                        let hit = mode_hit(session, &quad, x, y, zoom);
                        (hit, quad)
                    }
                }
                None => return -1,
            }
        };
        if hit < 0 {
            return -1;
        }
        let mut rust = self.as_mut().rust_mut();
        if let Some(session) = rust.session.live.transform_mut() {
            if session.warp_editing && warp_press(session, x, y, zoom) < 0 {
                return -1;
            }
            session.handle = hit;
            session.dragging = true;
            session.press_x = x;
            session.press_y = y;
            session.start = [
                session.scale_x,
                session.scale_y,
                session.angle,
                session.dx,
                session.dy,
            ];
            session.start_quad = start_quad;
            session.start_pivot = pivot_point(session);
            session.free_perspective = false;
            session.free_distort = false;
            session.free_skew = false;
            session.perspective_side = None;
        }
        hit
    }

    /// Hover hit-test for cursor selection; no session is mutated.
    pub fn transform_hit_test(&self, x: f64, y: f64, zoom: f64) -> i32 {
        match self.rust().session.live.transform() {
            Some(session) if session.warp_editing => warp_hit_test(session, x, y, zoom),
            Some(session) => {
                if pivot_hit(session, x, y, zoom) {
                    return PIVOT_HANDLE;
                }
                let quad = session_quad(session);
                mode_hit(session, &quad, x, y, zoom)
            }
            None => -1,
        }
    }

    /// Update the active drag from document-space `(x, y)`. In a projective mode
    /// the matching gesture edits the live quad; in `Free`, Shift locks the
    /// aspect ratio on a corner and snaps rotation to 15°. Returns false without
    /// an active drag.
    pub fn transform_move(
        mut self: Pin<&mut Self>,
        x: f64,
        y: f64,
        zoom: f64,
        shift: bool,
        alt: bool,
    ) -> bool {
        if !x.is_finite() || !y.is_finite() {
            return false;
        }
        let mut rust = self.as_mut().rust_mut();
        let Some(session) = rust.session.live.transform_mut() else {
            return false;
        };
        if !session.dragging {
            return false;
        }
        if session.warp_editing {
            if !warp_move(session, x, y) {
                return false;
            }
            return refresh_warp_preview(self);
        }
        if session.handle == PIVOT_HANDLE {
            pivot_drag(session, x, y, zoom);
            return true;
        }
        let mode = session.mode;
        let handle = session.handle;
        let changed = match mode {
            TransformMode::Distort => gesture_distort(session, handle, x, y),
            TransformMode::Perspective => gesture_perspective(session, handle, x, y),
            TransformMode::Skew => gesture_skew(session, handle, x, y, alt),
            TransformMode::Scale => match handle {
                MOVE_HANDLE => {
                    gesture_translate(session, x, y);
                    true
                }
                0..=7 => {
                    session.handle = handle;
                    let (x, y) = dragged_handle(session, x, y);
                    gesture_scale(session, x, y, shift, alt)
                }
                _ => false,
            },
            TransformMode::Rotate => match handle {
                MOVE_HANDLE => {
                    gesture_translate(session, x, y);
                    true
                }
                ROTATE_HANDLE => {
                    gesture_rotate(session, x, y, shift);
                    true
                }
                _ => false,
            },
            TransformMode::Free if session.free_perspective => {
                gesture_perspective(session, handle, x, y)
            }
            TransformMode::Free if session.free_distort => {
                gesture_free_distort(session, handle, x, y)
            }
            TransformMode::Free if session.free_skew => {
                gesture_free_skew(session, handle, x, y, alt)
            }
            TransformMode::Free => match handle {
                MOVE_HANDLE => {
                    gesture_translate(session, x, y);
                    true
                }
                ROTATE_HANDLE => {
                    gesture_rotate(session, x, y, shift);
                    true
                }
                0..=7 if session.base_quad.is_some() => {
                    let (x, y) = dragged_handle(session, x, y);
                    gesture_scale_base(session, x, y, shift, alt)
                }
                h @ 0..=7 => {
                    session.handle = h;
                    let (x, y) = dragged_handle(session, x, y);
                    gesture_scale(session, x, y, shift, alt)
                }
                _ => false,
            },
        };
        let warped = changed && session.warp.is_some();
        if warped {
            refresh_warp_preview(self)
        } else {
            changed
        }
    }

    /// End the active drag. The session stays open until commit/cancel.
    pub fn transform_release(mut self: Pin<&mut Self>) -> bool {
        let mut rust = self.as_mut().rust_mut();
        let Some(session) = rust.session.live.transform_mut() else {
            return false;
        };
        session.dragging = false;
        session.handle = -1;
        session.warp_drag = None;
        session.free_perspective = false;
        session.free_distort = false;
        session.free_skew = false;
        session.perspective_side = None;
        true
    }
}

impl qobject::PictureView {
    pub fn translate_layer(mut self: Pin<&mut Self>, dx: i32, dy: i32) -> bool {
        if !self.rust().quick_mask_content_allowed() {
            return false;
        }
        if let Some(path) = super::mask_move::target(self.rust()) {
            return self.commit_mask_move(path, dx, dy);
        }
        let Some(paths) = self.as_ref().move_group_paths() else {
            return false;
        };
        let dirty = {
            let mut rust = self.as_mut().rust_mut();
            let Some(doc) = rust.session.doc.as_mut() else {
                return false;
            };
            let dirty = translate_move_group(doc, &paths, dx, dy);
            if dirty.is_some() {
                trim_moved(doc, &paths);
            }
            dirty
        };
        let Some(dirty) = dirty else {
            return false;
        };
        // The damage covers each moved layer's effects before and after (#1778),
        // so a styled layer refreshes only that, as a Move commit does (#1956).
        self.as_mut()
            .commit_move_edit("Move Layer", |_| Edit::regions(vec![dirty], false));
        true
    }

    pub fn move_preview(mut self: Pin<&mut Self>, dx: i32, dy: i32) -> bool {
        if !self.rust().quick_mask_content_allowed() {
            return false;
        }
        if dx == 0 && dy == 0 {
            return false;
        }
        if let Some(path) = super::mask_move::target(self.rust()) {
            if self.rust().movement.mask_move_baseline.is_none()
                && !self.as_mut().begin_mask_move(path)
            {
                return false;
            }
            return self.render_mask_move_preview(dx, dy);
        }
        let Some(paths) = self.as_ref().move_group_paths() else {
            return false;
        };
        let dirty = {
            let mut rust = self.as_mut().rust_mut();
            let Some(doc) = rust.session.doc.as_mut() else {
                return false;
            };
            translate_move_group(doc, &paths, dx, dy)
        };
        let Some(dirty) = dirty else {
            return false;
        };
        self.as_mut().refresh_region(dirty);
        true
    }
}

impl PictureViewRust {
    /// Whether a turn by `quarter_turns`, or a flip at 0, passes its gate
    /// (#1294); false without a document. A refusal is recorded.
    fn orient_admits(&self, quarter_turns: u8) -> bool {
        crate::cxxqt_object::helpers::memory_gate::clear();
        self.session
            .doc
            .as_ref()
            .is_some_and(|doc| crate::cxxqt_object::helpers::orient_admits(doc, quarter_turns))
    }
}

impl qobject::PictureView {
    pub fn resize_image(mut self: Pin<&mut Self>, kind: &QString, width: i32, height: i32) -> bool {
        if self.rust().modal_transform_blocks_edit() {
            return self.document_preflight_refusal(ErrorCode::Capability);
        }
        let Some(resample) = parse_resample(&kind.to_string()) else {
            return self.document_preflight_refusal(ErrorCode::InvalidArg);
        };
        if width < 1 || height < 1 {
            return self.document_preflight_refusal(ErrorCode::InvalidArg);
        }
        if !crate::cxxqt_object::image_adjust::image_size_fits_budget(&self, width, height) {
            return self.document_preflight_refusal(ErrorCode::Host);
        }
        self.as_mut().document_op(
            "Image Size",
            JobBar::Counted,
            move |doc| {
                pictura_render::resize_document(doc, width as u32, height as u32, resample)
                    .map(|()| Some(Outcome::default()))
                    .map_err(document_engine_error)
            },
            move |rust, _| {
                if crate::history_log::detailed() {
                    rust.session.history_log_detail =
                        Some(format!("image.image.size width={width} height={height}"));
                }
                rust.session.clear_geometry_selection();
                Edit::Full
            },
        )
    }

    pub fn resize_canvas(
        mut self: Pin<&mut Self>,
        anchor: &QString,
        width: i32,
        height: i32,
    ) -> bool {
        if self.rust().modal_transform_blocks_edit() {
            return self.document_preflight_refusal(ErrorCode::Capability);
        }
        let Some(anchor) = parse_anchor(&anchor.to_string()) else {
            return self.document_preflight_refusal(ErrorCode::InvalidArg);
        };
        if width < 1 || height < 1 {
            return self.document_preflight_refusal(ErrorCode::InvalidArg);
        }
        let admitted = self.rust().session.doc.as_ref().is_some_and(|doc| {
            crate::cxxqt_object::helpers::canvas_size_admits(doc, width, height, anchor)
        });
        if !admitted {
            return self.document_preflight_refusal(ErrorCode::Host);
        }
        self.as_mut().document_op(
            "Canvas Size",
            JobBar::Busy,
            move |doc| {
                pictura_render::resize_canvas_document(doc, width as u32, height as u32, anchor)
                    .map(|()| Some(Outcome::default()))
                    .map_err(document_engine_error)
            },
            |rust, _| {
                rust.session.clear_geometry_selection();
                Edit::Full
            },
        )
    }

    pub fn rotate_doc(mut self: Pin<&mut Self>, quarter_turns: i32) -> bool {
        if self.rust().modal_transform_blocks_edit() {
            return self.document_preflight_refusal(ErrorCode::Capability);
        }
        if !(1..=3).contains(&quarter_turns) {
            return self.document_preflight_refusal(ErrorCode::InvalidArg);
        }
        if !self.rust().orient_admits(quarter_turns as u8) {
            return self.document_preflight_refusal(ErrorCode::Host);
        }
        self.as_mut().document_op(
            "Rotate",
            JobBar::Counted,
            move |doc| {
                pictura_render::rotate_document(doc, quarter_turns as u8)
                    .map(|()| Some(Outcome::default()))
                    .map_err(document_engine_error)
            },
            |rust, _| {
                rust.session.clear_geometry_selection();
                Edit::Full
            },
        )
    }

    pub fn flip_doc(mut self: Pin<&mut Self>, horizontal: bool) -> bool {
        if self.rust().modal_transform_blocks_edit() {
            return self.document_preflight_refusal(ErrorCode::Capability);
        }
        if !self.rust().orient_admits(0) {
            return self.document_preflight_refusal(ErrorCode::Host);
        }
        self.as_mut().document_op(
            "Flip",
            JobBar::Counted,
            move |doc| {
                pictura_render::flip_document(doc, horizontal)
                    .map(|()| Some(Outcome::default()))
                    .map_err(document_engine_error)
            },
            |rust, _| {
                rust.session.clear_geometry_selection();
                Edit::Full
            },
        )
    }

    /// Convert a 32-bit document to `bits` (16 or 8) through the CS6 HDR
    /// Conversion "Exposure & Gamma" method, clear the selection, recomposite,
    /// and record one "HDR Conversion" history state. Returns false without a
    /// document or when the engine refuses the conversion.
    pub fn convert_depth(
        mut self: Pin<&mut Self>,
        bits: i32,
        exposure_ev: f64,
        gamma: f64,
    ) -> bool {
        if self.rust().modal_transform_blocks_edit() {
            return self.document_preflight_refusal(ErrorCode::Capability);
        }
        let out = match bits {
            16 => pictura_core::BitDepth::Sixteen,
            8 => pictura_core::BitDepth::Eight,
            _ => return self.document_preflight_refusal(ErrorCode::InvalidArg),
        };
        let tone = pictura_render::ExposureGamma { exposure_ev, gamma };
        self.as_mut().document_op(
            "HDR Conversion",
            JobBar::Busy,
            move |doc| {
                pictura_render::convert_depth_exposure_gamma(doc, out, tone)
                    .map(|()| Some(Outcome::default()))
                    .map_err(document_engine_error)
            },
            land_hdr_conversion,
        )
    }
}

/// An HDR conversion drops the selection and points at the flattened layer.
pub(in crate::cxxqt_object) fn land_hdr_conversion(
    rust: &mut crate::cxxqt_object::PictureViewRust,
    _: &Outcome,
) -> Edit {
    rust.session.set_selection_in_place(None);
    if rust
        .session
        .doc
        .as_ref()
        .is_some_and(|doc| !doc.layers.is_empty())
    {
        rust.select_only_layer("0");
    }
    Edit::Full
}
