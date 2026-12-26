//! Whether the Move tool's selection drag can move the active target's pixels.

use super::super::hit_testing::active_mask_target;
use super::super::layer_codec::active_pixel_layer;
use super::super::qobject;
use super::super::state::PictureViewRust;
use cxx_qt::CxxQtType;

impl qobject::PictureView {
    /// Whether the Move tool's selection drag can move the active target's
    /// selected pixels. False for a mask-less target that is a type or shape
    /// layer, hidden, or locked (position always, pixels always, transparency
    /// when cutting), so the tool moves the whole layer instead of previewing a
    /// content move the engine will refuse. A mask edit target is always
    /// movable, as `move_selection_content` handles it separately.
    pub fn selection_content_movable(&self, duplicate: bool) -> bool {
        let rust = self.rust();
        if !rust.quick_mask_content_allowed() {
            return false;
        }
        if active_mask_target(rust).is_some() {
            return true;
        }
        let Some(doc) = rust.session.doc.as_ref() else {
            return false;
        };
        let Some(path) = rust.layer_target.single() else {
            return false;
        };
        let Some(layer) = active_pixel_layer(doc, Some(path)) else {
            return false;
        };
        // Mirrors the engine's refusals in `pictura_render::move_selection_content`;
        // a new lock flag must be added in both places.
        layer.visible
            && !layer.is_type()
            && !pictura_render::is_shape_layer(layer)
            && !pictura_core::layer_move_locked(layer)
            && !pictura_core::layer_pixel_locked(layer)
            && (duplicate || !pictura_core::layer_transparency_locked(layer))
    }
}

impl qobject::PictureView {
    /// Whether a Move-tool drag takes the whole single target layer and
    /// carries the selection with it, instead of cutting the selected pixels:
    /// the selection reaches every pixel the layer shows, as after filling a
    /// feathered selection (#1778, `pictura_render::selection_reaches_layer`).
    pub fn move_carries_selection(&self) -> bool {
        self.rust().move_carries_selection()
    }
}

impl PictureViewRust {
    /// See [`qobject::PictureView::move_carries_selection`].
    pub(in crate::cxxqt_object) fn move_carries_selection(&self) -> bool {
        self.session
            .selection
            .as_ref()
            .is_some_and(|selection| self.selection_reaches_target(selection))
    }

    /// Whether `selection` reaches every pixel the single target layer shows,
    /// so a move takes the whole layer. False for a mask edit target, a type
    /// or shape layer, or a selection that is not document-sized.
    pub(in crate::cxxqt_object) fn selection_reaches_target(
        &self,
        selection: &pictura_select::Selection,
    ) -> bool {
        if active_mask_target(self).is_some() {
            return false;
        }
        let Some(doc) = self.session.doc.as_ref() else {
            return false;
        };
        if (selection.width, selection.height) != (doc.width, doc.height) {
            return false;
        }
        let Some(path) = self.layer_target.single() else {
            return false;
        };
        active_pixel_layer(doc, Some(path)).is_some_and(|layer| {
            !layer.is_type()
                && !pictura_render::is_shape_layer(layer)
                && pictura_render::selection_reaches_layer(doc, path, &selection.data)
        })
    }
}
