//! Display-only live previews.
//!
//! A preview patches only the presented level's cached display tiles and
//! leaves the document's composite alone. The commit that ends
//! the gesture composites the exact frame and records one history state.

use super::edit::Edit;
use super::presentation::{Presentation, Rebuild};
use super::qobject::PictureView;
use super::state::PictureViewRust;
use core::pin::Pin;
use cxx_qt::CxxQtType;
use pictura_core::{Document, Layer, PsdRect};
use pictura_render::planar::display_rgba_bytes;

/// The property a display preview is changing.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub(super) enum PreviewKind {
    Adjustment,
    Opacity,
    Fill,
}

/// A live display preview: the targets, the pre-gesture layers, and the
/// document generation it belongs to.
pub(super) struct DisplayPreview {
    pub(super) paths: Vec<String>,
    pub(super) kind: PreviewKind,
    pub(super) pre_layers: Vec<(String, Layer)>,
    pub(super) presented: bool,
    /// The view-pyramid level the preview was last presented at.
    pub(super) level: Option<u32>,
    pub(super) generation: u64,
    pub(super) hdr_merged_before: bool,
    pub(super) exact_fallback: bool,
    dirty_before: bool,
    history_before: Option<u64>,
    saved_before: Option<u64>,
    metadata_before: u64,
}

impl DisplayPreview {
    /// Whether the committed values equal the values before the gesture.
    fn unchanged(&self, doc: Option<&Document>) -> bool {
        let Some(doc) = doc else {
            return false;
        };
        self.pre_layers.iter().all(|(path, before)| {
            let Some(now) = pictura_render::resolve_path(doc, path) else {
                return false;
            };
            match self.kind {
                PreviewKind::Adjustment => before.adjustment() == now.adjustment(),
                PreviewKind::Opacity => before.opacity == now.opacity,
                PreviewKind::Fill => before.fill == now.fill,
            }
        })
    }

    /// The exact edit that finishes the gesture: the union of the targets'
    /// damage bounds, or the full composite when any is unbounded.
    fn exact_edit(&self, doc: Option<&Document>) -> Edit {
        let Some(doc) = doc else {
            return Edit::Full;
        };
        // Above level 0 the preview patched a reduced level; only a full
        // composite makes every stored level exact again.
        if self.level.is_some_and(|level| level > 0) {
            return Edit::Full;
        }
        let mut rects = Vec::with_capacity(self.paths.len());
        for path in &self.paths {
            match pictura_render::damage::influence(doc, path) {
                Some(rect) => rects.push(rect),
                None => return Edit::Full,
            }
        }
        Edit::regions(rects, true)
    }
}

impl PictureViewRust {
    /// Start (or continue) a display preview. The first call of a gesture
    /// captures the targets' pre-gesture layers for the commit's no-op check.
    pub(super) fn begin_display_preview(&mut self, paths: Vec<String>, kind: PreviewKind) {
        let generation = self.session.document_generation;
        let matches = self.display_preview.as_ref().is_some_and(|preview| {
            preview.kind == kind && preview.paths == paths && preview.generation == generation
        });
        if matches {
            return;
        }
        let pre_layers = self.session.doc.as_ref().map_or_else(Vec::new, |doc| {
            paths
                .iter()
                .filter_map(|path| {
                    pictura_render::resolve_path(doc, path)
                        .cloned()
                        .map(|layer| (path.clone(), layer))
                })
                .collect()
        });
        let hdr_merged_before = self.native_pixels.merged();
        self.native_pixels.set_merged(false);
        self.display_preview = Some(DisplayPreview {
            paths,
            kind,
            pre_layers,
            presented: false,
            level: None,
            generation,
            hdr_merged_before,
            exact_fallback: false,
            dirty_before: self.session.dirty,
            history_before: self.session.history.current_id(),
            saved_before: self.session.saved_id,
            metadata_before: self.session.persisted_metadata_revision,
        });
    }

    /// Composite and present the current preview at the level and rectangle the
    /// canvas last reported. `None` when the exact path must run instead.
    pub(super) fn present_display_preview(&mut self) -> Option<PsdRect> {
        if self.has_active_session()
            || self.layers.solo().is_some()
            || self.hdr_preview_options().is_some()
        {
            return None;
        }
        let preview = self.display_preview.as_ref()?;
        let level = self.presented_level;
        if level < 0 {
            return None;
        }
        let doc = self.session.doc.as_ref()?;
        // The canvas reports a rect rounded out to the level grid, which can
        // overshoot the document by up to 2^level - 1 pixels. Clamp it so the
        // reduced frame and the level rect have the same size.
        let rect = self
            .presented_rect
            .clip_to(doc.width, doc.height)
            .unwrap_or_default();
        if rect.width() <= 0 || rect.height() <= 0 {
            return None;
        }
        let key = self.preview_key();
        let targets: Vec<&str> = preview.paths.iter().map(String::as_str).collect();
        let frame = self
            .render_session
            .preview(doc, &targets, level as u32, rect, key)?;
        let srgb = pictura_codec::display_to_srgb(doc, &frame).into_owned();
        if level == 0 {
            let rows = pictura_render::interleave(&srgb);
            self.patch_display_level(0, rect, &rows);
        } else {
            let rgba = display_rgba_bytes(&srgb);
            let scale = 1i32 << level;
            let level_rect = PsdRect {
                top: rect.top / scale,
                left: rect.left / scale,
                bottom: rect.bottom / scale,
                right: rect.right / scale,
            };
            self.patch_display_level(level as usize, level_rect, &rgba);
        }
        self.frame.mark_changed(rect);
        if let Some(preview) = self.display_preview.as_mut() {
            preview.presented = true;
            preview.level = Some(level as u32);
        }
        Some(rect)
    }

    pub(super) fn clear_display_preview(&mut self) {
        self.display_preview = None;
    }

    /// Abandon the live preview: put the pre-gesture layers back, then restore
    /// the exact display from the unchanged document composite.
    pub(super) fn cancel_display_preview(&mut self) -> bool {
        let Some(preview) = self.display_preview.take() else {
            return false;
        };
        if preview.generation != self.session.document_generation {
            return false;
        }
        if preview.history_before == self.session.history.current_id()
            && preview.saved_before == self.session.saved_id
            && preview.metadata_before == self.session.persisted_metadata_revision
        {
            self.session.dirty = preview.dirty_before;
        }
        if let Some(doc) = self.session.doc.as_mut() {
            for (path, before) in &preview.pre_layers {
                if let Some(layer) = pictura_render::resolve_path_mut(doc, path) {
                    *layer = before.clone();
                }
            }
        }
        self.native_pixels.set_merged(preview.hdr_merged_before);
        self.reset_pyramid();
        preview.exact_fallback
    }

    /// The document with the layers as they were when the live Properties
    /// adjustment edit began; `None` without one.
    pub(super) fn before_adjustment_edit(&self) -> Option<Document> {
        let preview = self
            .display_preview
            .as_ref()
            .filter(|preview| preview.kind == PreviewKind::Adjustment)?;
        let mut original = self.session.doc.as_ref()?.clone();
        for (path, before) in &preview.pre_layers {
            if let Some(layer) = pictura_render::resolve_path_mut(&mut original, path) {
                *layer = before.clone();
            }
        }
        Some(original)
    }

    pub(super) fn display_preview_active(&self) -> bool {
        self.display_preview.is_some()
    }

    /// Whether the live preview actually patched a display level. A fallback
    /// preview keeps the pre-gesture state but leaves the composite exact.
    pub(super) fn display_preview_presented(&self) -> bool {
        self.display_preview
            .as_ref()
            .is_some_and(|preview| preview.presented)
    }

    fn preview_key(&self) -> u64 {
        use std::collections::hash_map::DefaultHasher;
        use std::hash::{Hash, Hasher};
        let mut hasher = DefaultHasher::new();
        self.session.document_generation.hash(&mut hasher);
        self.non_preview_revision.hash(&mut hasher);
        hasher.finish()
    }
}

/// Finish the live display preview: composite the exact frame and record one
/// history state, or restore the display and record nothing when the value
/// returned to its pre-gesture value.
///
/// `None` when there is no display-preview state; `Some(false)` when the value
/// is unchanged and nothing was recorded; `Some(true)` when a state was
/// recorded.
pub(super) fn commit_display_preview_core(
    rust: &mut PictureViewRust,
    label: &str,
) -> Option<(bool, Presentation)> {
    let preview = rust.display_preview.take()?;
    let doc = rust.session.doc.as_ref();
    let unchanged = preview.unchanged(doc);
    let edit = preview.exact_edit(doc);
    let presented = preview.presented;
    if unchanged {
        rust.native_pixels.set_merged(preview.hdr_merged_before);
        return Some((
            false,
            Presentation {
                rebuild: Rebuild::Sync,
                notify: true,
                ..Presentation::none()
            },
        ));
    }
    let presentation = rust.apply_edit(label, if presented { edit } else { Edit::Record });
    Some((true, presentation))
}

pub(super) fn commit_display_preview(mut view: Pin<&mut PictureView>, label: &str) -> Option<bool> {
    let (recorded, presentation) = {
        let mut rust = view.as_mut().rust_mut();
        commit_display_preview_core(&mut rust, label)?
    };
    view.as_mut().present(presentation);
    Some(recorded)
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::cxxqt_object::document_session::DocumentSession;
    use crate::cxxqt_object::edit::Edit;
    use pictura_core::Document;

    fn document() -> Document {
        Document::from_rgba("d", 8, 8, &[255u8; 256])
    }

    fn view_of(doc: Document) -> PictureViewRust {
        let mut view = PictureViewRust {
            session: DocumentSession::with_document(doc),
            ..Default::default()
        };
        view.presented_level = 0;
        view.presented_rect = PsdRect {
            top: 0,
            left: 0,
            bottom: 8,
            right: 8,
        };
        view.reset_pyramid();
        view
    }

    /// The presented crop of `level` over `rect`, premultiplied, building
    /// (and so caching) its tiles.
    fn shown(view: &PictureViewRust, level: i32, rect: PsdRect) -> Vec<u8> {
        let (crop, missing) = view.tile_crop(pictura_render::TileSource::Composite, level, rect);
        assert!(
            missing.is_empty(),
            "a small document builds its tiles at once"
        );
        crop.data().to_vec()
    }

    #[test]
    fn preview_patches_only_the_presented_level() {
        let mut view = view_of(document());
        view.presented_rect = PsdRect {
            top: 2,
            left: 2,
            bottom: 6,
            right: 6,
        };
        let whole = PsdRect {
            top: 0,
            left: 0,
            bottom: 8,
            right: 8,
        };
        let before = shown(&view, 0, whole);
        let composite = view
            .session
            .doc
            .as_ref()
            .expect("doc")
            .composite
            .buffer()
            .clone();
        view.begin_display_preview(vec!["0".to_string()], PreviewKind::Opacity);
        view.session.doc.as_mut().expect("doc").layers[0].opacity = 128;
        let rect = view.present_display_preview().expect("preview");
        assert_eq!(rect, view.presented_rect);
        let (after, _) = view.tile_crop(pictura_render::TileSource::Composite, 0, whole);
        let after = after.data();
        let alpha = |x: usize, y: usize| (y * 8 + x) * 4 + 3;
        assert_eq!(after[alpha(0, 0)], before[alpha(0, 0)], "outside the rect");
        assert_eq!(after[alpha(7, 0)], before[alpha(7, 0)], "outside the rect");
        assert_ne!(after[alpha(2, 2)], before[alpha(2, 2)], "inside alpha");
        assert_eq!(view.session.doc.as_ref().expect("doc").composite, composite);
    }

    #[test]
    fn preview_leaves_the_composite_unchanged() {
        let mut view = view_of(document());
        assert_eq!(view.display_level_count(), 1);
        let composite = view
            .session
            .doc
            .as_ref()
            .expect("doc")
            .composite
            .buffer()
            .clone();
        view.begin_display_preview(vec!["0".to_string()], PreviewKind::Opacity);
        view.session.doc.as_mut().expect("doc").layers[0].opacity = 128;
        assert!(view.present_display_preview().is_some());
        assert_eq!(view.session.doc.as_ref().expect("doc").composite, composite);
        let doc = view.session.doc.as_ref().expect("doc");
        let exact =
            pictura_codec::display_to_srgb(doc, &pictura_render::composite_rgba(doc)).into_owned();
        assert_eq!(
            shown(&view, 0, view.presented_rect),
            pictura_render::premultiply_planar(&exact)
        );
    }

    #[test]
    fn commit_produces_the_exact_frame() {
        let mut view = view_of(document());
        view.begin_display_preview(vec!["0".to_string()], PreviewKind::Opacity);
        view.session.doc.as_mut().expect("doc").layers[0].opacity = 128;
        assert!(view.present_display_preview().is_some());
        let preview = view.display_preview.take().expect("preview");
        let edit = preview.exact_edit(view.session.doc.as_ref());
        let presentation = view.apply_edit("Opacity", edit);
        crate::cxxqt_object::presentation::present_core(&mut view, &presentation);
        crate::cxxqt_object::tests::assert_display_current(&view);
        assert_eq!(view.session.history.count(), 1);
    }

    #[test]
    fn display_preview_commit_follows_the_bound() {
        let mut view = view_of(document());
        let bounded = {
            let mut doc = view.session.doc.take().expect("doc");
            let path =
                pictura_render::add_raster_layer_from_rgba(&mut doc, "small", 2, 2, &[0u8; 16]);
            view.session.doc.set(Some(doc));
            path
        };
        view.begin_display_preview(vec![bounded], PreviewKind::Opacity);
        let preview = view.display_preview.as_ref().expect("preview");
        assert!(matches!(
            preview.exact_edit(view.session.doc.as_ref()),
            Edit::Regions { .. }
        ));

        let path = {
            let mut doc = view.session.doc.take().expect("doc");
            let index = pictura_render::add_layer(&mut doc, -1, "adjustment");
            let path = index.to_string();
            if let Some(layer) = pictura_render::resolve_path_mut(&mut doc, &path) {
                pictura_codec::edit_layer(layer, |parts| {
                    parts.adjustment = Some(pictura_render::encode_invert())
                });
            }
            view.session.doc.set(Some(doc));
            path
        };
        view.begin_display_preview(vec![path], PreviewKind::Adjustment);
        let preview = view.display_preview.as_ref().expect("preview");
        assert!(matches!(
            preview.exact_edit(view.session.doc.as_ref()),
            Edit::Full
        ));
    }

    #[test]
    fn unchanged_preview_records_nothing() {
        let mut view = view_of(document());
        view.begin_display_preview(vec!["0".to_string()], PreviewKind::Opacity);
        let preview = view.display_preview.as_ref().expect("preview");
        assert!(preview.unchanged(view.session.doc.as_ref()));
    }

    #[test]
    fn noop_round_trip_records_nothing() {
        let mut view = view_of(document());
        view.begin_display_preview(vec!["0".to_string()], PreviewKind::Opacity);
        view.session.doc.as_mut().expect("doc").layers[0].opacity = 128;
        view.session.doc.as_mut().expect("doc").layers[0].opacity = 255;
        let preview = view.display_preview.as_ref().expect("preview");
        assert!(preview.unchanged(view.session.doc.as_ref()));
    }

    #[test]
    fn no_presented_level_falls_back_to_exact() {
        let mut view = view_of(document());
        view.presented_level = -1;
        view.begin_display_preview(vec!["0".to_string()], PreviewKind::Opacity);
        assert!(view.present_display_preview().is_none());
    }

    #[test]
    fn no_stored_level_falls_back_to_exact() {
        let mut view = view_of(document());
        let before = shown(&view, 0, view.presented_rect);
        view.frame.damage.take(view.presented_rect);
        view.presented_level = 99;
        view.begin_display_preview(vec!["0".to_string()], PreviewKind::Opacity);
        assert!(view.present_display_preview().is_none());
        assert!(view.frame.damage.take(view.presented_rect).is_empty());
        assert_eq!(shown(&view, 0, view.presented_rect), before);
    }

    #[test]
    fn preview_patches_the_presented_stored_level() {
        let doc = Document::from_rgba("d", 1024, 1024, &vec![255u8; 1024 * 1024 * 4]);
        let mut view = PictureViewRust {
            session: DocumentSession::with_document(doc),
            ..Default::default()
        };
        view.presented_level = 2;
        view.presented_rect = PsdRect {
            top: 0,
            left: 0,
            bottom: 1024,
            right: 1024,
        };
        view.reset_pyramid();
        let whole = PsdRect {
            top: 0,
            left: 0,
            bottom: 256,
            right: 256,
        };
        let before = shown(&view, 2, whole);
        view.begin_display_preview(vec!["0".to_string()], PreviewKind::Opacity);
        view.session.doc.as_mut().expect("doc").layers[0].opacity = 128;
        let rect = view.present_display_preview().expect("preview");
        assert_eq!(rect, view.presented_rect);
        let (after, _) = view.tile_crop(pictura_render::TileSource::Composite, 2, whole);
        assert_ne!(before, after.data(), "the level-2 tiles were patched");
    }

    #[test]
    fn solo_mask_and_live_stroke_fall_back() {
        let mut view = view_of(document());
        view.layers.set_solo(Some("0".to_string()));
        view.begin_display_preview(vec!["0".to_string()], PreviewKind::Opacity);
        assert!(view.present_display_preview().is_none());
        view.layers.set_solo(None);
        view.session
            .live
            .set_stroke_session(super::super::document_session::StrokeSession::default());
        assert!(view.present_display_preview().is_none());
    }

    #[test]
    fn cancel_restores_the_pre_gesture_display() {
        let doc = Document::from_rgba("d", 4, 4, &[255u8; 64]);
        let mut view = PictureViewRust {
            session: DocumentSession::with_document(doc),
            ..Default::default()
        };
        view.presented_level = 0;
        view.presented_rect = PsdRect {
            top: 0,
            left: 0,
            bottom: 4,
            right: 4,
        };
        view.reset_pyramid();
        let whole = view.presented_rect;
        let before = shown(&view, 0, whole);
        view.begin_display_preview(vec!["0".to_string()], PreviewKind::Opacity);
        view.session.doc.as_mut().expect("doc").layers[0].opacity = 128;
        assert!(view.present_display_preview().is_some());
        let (patched, _) = view.tile_crop(pictura_render::TileSource::Composite, 0, whole);
        assert_ne!(patched.data(), &before[..]);
        view.cancel_display_preview();
        assert_eq!(shown(&view, 0, whole), before);
        assert!(!view.display_preview_active());
    }
}
