//! The Move tool's preview: the cached base composite, the moving image, the
//! view preview, and the Move commit. It shares the preview fields the transform
//! session draws with, through one teardown, and holds no lifetime rule of its
//! own.
//!
//! A pure move out of `session.rs`, which reached the file-size cap.

use super::super::super::image_view::buffer_to_image;
use super::super::super::qobject;
use super::super::super::state::PictureViewRust;
use super::super::group::move_commit_cost;
use super::super::{
    build_move_preview_base, duplicate_move_target, link_members, movable_layer, move_group_key,
    move_group_union, move_origin_opacity, rendered_move_group, translate_move_group,
};
use super::blend_preview::BlendPreview;
use super::preview::{backdrop_patch, single_layer_move_image};
use crate::cxxqt_object::edit::Edit;
use crate::cxxqt_object::helpers::memory_gate;
use crate::cxxqt_object::impl_layers_select::remap_after_insert;
use core::pin::Pin;
use cxx_qt::CxxQtType;
use cxx_qt_lib::QImage;
use pictura_core::{layer_move_locked, BlendMode};

impl qobject::PictureView {
    /// Cache the base composite (every move-group layer hidden), the moving
    /// image, its document-space origin, and opacity. One region composite at
    /// drag start, derived from the authoritative `doc.composite`.
    ///
    /// Reuses the cached base when the content revision and move-group key
    /// match; otherwise it recomputes.
    pub fn begin_move_preview(mut self: Pin<&mut Self>) -> bool {
        memory_gate::clear();
        if !self.rust().quick_mask_content_allowed() {
            return false;
        }
        if let Some(path) = super::super::mask_move::target(self.rust()) {
            return self.begin_mask_move(path);
        }
        let Some(paths) = self.as_ref().move_group_paths() else {
            return false;
        };
        // A channel-less type layer has no alpha to measure its ink; render its
        // raster once, so this and later drags preview the words, not the whole
        // paragraph box.
        if let Some(doc) = self.as_mut().rust_mut().session.doc.as_mut() {
            for path in &paths {
                pictura_render::materialize_type_layer(doc, path);
            }
        }
        // A committed move leaves the cached base valid: its content and the
        // hidden-layer backdrop do not change with the layer's position. Reuse
        // it before settling a pending composite, which is a whole-document
        // composite on a large document.
        if self.as_ref().move_cache_valid(&paths) {
            let union = self
                .rust()
                .session
                .doc
                .as_ref()
                .and_then(|doc| move_group_union(doc, &paths));
            let moved = union != self.rust().movement.prepared_union;
            let offset = if moved {
                self.rust().cached_move_offset(&paths)
            } else {
                (0, 0)
            };
            // A whole-document base is position-independent. A patch cropped to
            // the content rect is tied to the rect it was built over: its
            // backdrop (including the layers above the group) would shift with
            // the layer, so a committed move must rebuild it rather than
            // translate it (#1250).
            let whole = {
                let rust = self.rust();
                rust.movement.base_origin.is_none()
                    || rust.session.doc.as_ref().is_some_and(|doc| {
                        rust.movement.base_origin == Some((0, 0))
                            && rust.movement.base.as_ref().is_some_and(|base| {
                                base.width() == doc.width as i32
                                    && base.height() == doc.height as i32
                            })
                    })
            };
            if moved && !whole && !self.as_mut().refresh_move_base(&paths) {
                // The patch could not be rebuilt; fall through to a full
                // preview compute.
            } else {
                {
                    let mut rust = self.as_mut().rust_mut();
                    if moved {
                        // A commit trims a pixel layer to its content; a type
                        // layer keeps its box, so its ink offset is recomputed.
                        rust.movement.layer_offset = offset;
                        rust.movement.prepared_union = union;
                    }
                    let (x, y, opacity) = rust
                        .session
                        .doc
                        .as_ref()
                        .and_then(|doc| move_origin_opacity(doc, &paths))
                        .unwrap_or((0, 0, 0));
                    let (ox, oy) = rust.movement.layer_offset;
                    rust.movement.x = x + ox;
                    rust.movement.y = y + oy;
                    rust.movement.opacity = opacity;
                    rust.movement.preview_cache_hit = true;
                    rust.movement.drag_active = true;
                }
                return true;
            }
        }
        // A view preview reads the layer stack, not the stale composite, so a
        // pending commit can stay on its worker while the next drag starts.
        if self.as_ref().rust().move_composite_pending()
            && self.as_mut().rust_mut().compute_view_move_preview(&paths)
        {
            let mut rust = self.as_mut().rust_mut();
            rust.movement.preview_cache_hit = false;
            rust.movement.drag_active = true;
            return true;
        }
        self.as_mut().settle_pending_composite();
        let computed = self.as_mut().compute_move_preview(paths);
        {
            let mut rust = self.as_mut().rust_mut();
            rust.movement.preview_cache_hit = false;
            rust.movement.drag_active = computed;
        }
        computed
    }

    /// Begin a duplicate drag. With a selection active this is the Alt
    /// selection-content case: the selected pixels are prepared as the live
    /// move-preview layer, no document change. Otherwise every selected movable
    /// layer is cloned, and the clones are selected and previewed.
    pub fn begin_move_duplicate(mut self: Pin<&mut Self>) -> bool {
        if !self.rust().quick_mask_content_allowed() {
            return false;
        }
        self.as_mut().settle_pending_composite();
        if self.rust().session.selection.is_some() {
            return self.as_mut().begin_selection_duplicate_preview();
        }
        let baseline = self
            .rust()
            .session
            .doc
            .snapshot()
            .map(|doc| (doc, self.rust().layer_target.clone()));
        let copies = {
            let mut guard = self.as_mut().rust_mut();
            let rust = &mut *guard;
            let (doc, layer_target) = (&mut rust.session.doc, &mut rust.layer_target);
            let doc = doc.as_mut();
            let duplicate = doc.and_then(|d| duplicate_move_target(d, layer_target));
            let Some(copies) = duplicate else {
                return false;
            };
            // Link sets are keyed by path, and this insert is not a structural
            // edit: remap them here, lowest copy first, or a copy takes a linked
            // original's path and the commit moves that original.
            for path in copies.iter().rev() {
                rust.session.link_sets = remap_after_insert(&rust.session.link_sets, path);
            }
            copies
        };
        self.as_mut()
            .preview(|_| Edit::layers(copies.clone(), true));
        let begun = self.as_mut().compute_move_preview(copies);
        if begun {
            self.as_mut().rust_mut().session.quick_mask.move_origin = baseline;
        }
        begun
    }

    /// Warm the move-preview cache without entering preview mode. A layer the
    /// Move tool may not move (a Background) is never previewed, so it is not
    /// warmed either: the warm composites the whole document.
    pub fn prepare_move_preview(mut self: Pin<&mut Self>) -> bool {
        if !self.rust().quick_mask_content_allowed() {
            return false;
        }
        let Some(paths) = self.as_ref().move_group_paths() else {
            return false;
        };
        if self.as_ref().move_cache_valid(&paths) {
            return true;
        }
        self.as_mut().settle_pending_composite();
        self.as_mut().compute_move_preview(paths)
    }

    pub fn move_preview_cache_hit(&self) -> bool {
        self.rust().movement.preview_cache_hit
    }

    /// The paths the Move tool acts on: every selected layer plus every movable
    /// member of a selected layer's link set, restricted to movable
    /// (pixel/shape), visible, position-unlocked layers and ordered by panel
    /// position (topmost-first). `None` when the selection has no such layer.
    pub(in crate::cxxqt_object) fn move_group_paths(&self) -> Option<Vec<String>> {
        if let Some(path) = super::super::mask_move::target(self.rust()) {
            return Some(vec![path]);
        }
        let rust = self.rust();
        let doc = rust.session.doc.as_ref()?;
        if rust.layer_target.is_empty() {
            return None;
        }
        let mut wanted: Vec<String> = Vec::new();
        for path in rust.layer_target.selected() {
            for member in link_members(rust, doc, path) {
                if wanted.contains(&member) {
                    continue;
                }
                let Some(layer) = pictura_render::resolve_path(doc, &member) else {
                    continue;
                };
                if movable_layer(doc, &member).is_some()
                    && layer.visible
                    && !layer_move_locked(layer)
                {
                    wanted.push(member);
                }
            }
        }
        if wanted.is_empty() {
            return None;
        }
        let group: Vec<String> = pictura_render::flatten_rows(doc)
            .into_iter()
            .map(|(path, _)| path)
            .filter(|path| wanted.contains(path))
            .collect();
        Some(group)
    }

    /// Rebuild the cached Move backdrop patch for `paths` after their rects
    /// moved. The patch is cropped to the content rect, so its backdrop is tied
    /// to the rect it was built over; the moving image and the above-layer
    /// overlay stay valid, so only the base is recomposited.
    fn refresh_move_base(mut self: Pin<&mut Self>, paths: &[String]) -> bool {
        let mut guard = self.as_mut().rust_mut();
        let rust = &mut *guard;
        let gpu_compute = rust.gpu_compute;
        let Some(doc) = rust.session.doc.as_mut() else {
            return false;
        };
        let (base, origin) = match backdrop_patch(doc, paths, gpu_compute) {
            Some((base, origin)) => (base, Some(origin)),
            None => (build_move_preview_base(doc, paths, gpu_compute), None),
        };
        rust.movement.base = Some(base);
        rust.movement.base_origin = origin;
        true
    }

    fn move_cache_valid(&self, paths: &[String]) -> bool {
        let rust = self.rust();
        // The base image is the document with every move-group layer hidden, so
        // its pixels do not depend on their positions: a committed move leaves
        // it valid. Its *placement* does, though: a patch base is cropped to the
        // content rect at the press, and the moving image's origin follows the
        // layer rect. The move commit deliberately does not bump
        // `content_revision`, so the group's union rect is the cheap signal that
        // the layers moved; `begin_move_preview` refreshes a single layer's
        // patch. A rendered group's moving image is composited at the layers'
        // positions and clipped to the canvas, so any move makes it stale and
        // the group must recompute. A shape's moving image is rendered at its
        // outline, which a move shifts without changing the layer rect, so a
        // group with one is never reused.
        let Some(doc) = rust.session.doc.as_ref() else {
            return false;
        };
        // A non-Normal layer's moving image is a per-frame blend over the
        // backdrop, not a reusable image, so it is rebuilt on every press.
        if let [path] = paths {
            if pictura_render::resolve_path(doc, path)
                .is_some_and(|layer| layer.blend != BlendMode::Normal)
            {
                return false;
            }
        }
        if paths.len() > 1 && move_group_union(doc, paths) != rust.movement.prepared_union {
            return false;
        }
        let shape = paths.iter().any(|path| {
            pictura_render::resolve_path(doc, path).is_some_and(pictura_render::is_shape_layer)
        });
        // A view preview covers only what the canvas showed at its press. The
        // above-layer image covers the presented rect, so a pan or zoom between
        // drags makes it stale even when the base is still valid.
        let presented = (rust.presented_level, rust.presented_rect);
        !shape
            && rust.movement.view.is_none()
            && rust.movement.base.is_some()
            && (rust.movement.above.is_none() || rust.movement.above_presented == Some(presented))
            && rust.movement.prepared_revision == rust.session.content_revision
            && rust.movement.prepared_layer == move_group_key(paths)
    }

    /// Store a non-Normal layer's blend preview: the cached hidden backdrop and
    /// the moving layer, and the first frame at the press position. False unless
    /// `paths` is exactly one non-Normal layer whose images can be built.
    fn compute_blend_move_preview(mut self: Pin<&mut Self>, paths: &[String]) -> bool {
        let [path] = paths else {
            return false;
        };
        let mut guard = self.as_mut().rust_mut();
        let rust = &mut *guard;
        let gpu_compute = rust.gpu_compute;
        let presented = (rust.presented_level, rust.presented_rect);
        let Some(doc) = rust.session.doc.as_ref() else {
            return false;
        };
        let Some(layer) = pictura_render::resolve_path(doc, path) else {
            return false;
        };
        if layer.blend == BlendMode::Normal {
            return false;
        }
        let above = super::view_preview::above_patch(
            doc,
            paths,
            presented.0.max(0) as u32,
            presented.1,
            gpu_compute,
        );
        let (base, origin) = match backdrop_patch(doc, paths, gpu_compute) {
            Some((base, origin)) => (base, Some(origin)),
            None => {
                let Some(doc) = rust.session.doc.as_mut() else {
                    return false;
                };
                (build_move_preview_base(doc, paths, gpu_compute), None)
            }
        };
        let Some(doc) = rust.session.doc.as_ref() else {
            return false;
        };
        let Some(mut blend) = BlendPreview::new(doc, path, gpu_compute) else {
            return false;
        };
        let Some((image, x, y)) = blend.render(0, 0, gpu_compute) else {
            return false;
        };
        let union = move_group_union(doc, paths);
        rust.movement.base = Some(base);
        rust.movement.base_origin = origin;
        rust.movement.view = None;
        rust.movement.view_pixels = Default::default();
        rust.movement.layer = Some(image);
        rust.movement.x = x;
        rust.movement.y = y;
        rust.movement.layer_offset = (0, 0);
        // The blend and opacity are baked into the image; C++ draws it with
        // source composition, replacing the backdrop it already contains.
        rust.movement.opacity = 255;
        rust.movement.blend = Some(blend);
        let (above_image, above_origin, above_scale) = match above {
            Some((image, origin)) => (Some(image), Some(origin), 1i32 << presented.0.clamp(0, 16)),
            None => (None, None, 1),
        };
        rust.movement.above = above_image;
        rust.movement.above_origin = above_origin;
        rust.movement.above_scale = above_scale;
        rust.movement.above_presented = above_origin.map(|_| presented);
        rust.movement.prepared_revision = rust.session.content_revision;
        rust.movement.prepared_layer = move_group_key(paths);
        rust.movement.prepared_union = union;
        true
    }

    /// Compute and store the move-preview base/layer for `paths` and record the
    /// revision and group key they were built from.
    fn compute_move_preview(mut self: Pin<&mut Self>, paths: Vec<String>) -> bool {
        if self.as_mut().rust_mut().compute_view_move_preview(&paths) {
            return true;
        }
        if self.as_mut().compute_blend_move_preview(&paths) {
            return true;
        }
        let mut guard = self.as_mut().rust_mut();
        let rust = &mut *guard;
        let gpu_compute = rust.gpu_compute;
        let presented = (rust.presented_level, rust.presented_rect);
        let above = rust.session.doc.as_ref().and_then(|doc| {
            super::view_preview::above_patch(
                doc,
                &paths,
                presented.0.max(0) as u32,
                presented.1,
                gpu_compute,
            )
        });
        let Some(doc) = rust.session.doc.as_mut() else {
            return false;
        };
        let mut offset = (0, 0);
        let moving = if let [path] = paths.as_slice() {
            single_layer_move_image(doc, path, gpu_compute).map(|(image, x, y, crop_offset)| {
                offset = crop_offset;
                (image, x, y)
            })
        } else {
            rendered_move_group(doc, &paths, gpu_compute)
        };
        let Some((layer_image, x, y)) = moving else {
            return false;
        };
        // A single layer's own image carries no opacity; the preview applies it
        // once. A rendered group already has each member's opacity baked in.
        let opacity = if let [path] = paths.as_slice() {
            pictura_render::resolve_path(doc, path).map_or(255, |layer| layer.opacity as i32)
        } else {
            255
        };
        let (base, origin) = match backdrop_patch(doc, &paths, gpu_compute) {
            Some((base, origin)) => (base, Some(origin)),
            None => (build_move_preview_base(doc, &paths, gpu_compute), None),
        };
        rust.movement.base = Some(base);
        rust.movement.base_origin = origin;
        rust.movement.view = None;
        rust.movement.view_pixels = Default::default();
        rust.movement.layer = Some(layer_image);
        rust.movement.x = x;
        rust.movement.y = y;
        rust.movement.layer_offset = offset;
        rust.movement.opacity = opacity;
        rust.movement.blend = None;
        let (above_image, above_origin, above_scale) = match above {
            Some((image, origin)) => (Some(image), Some(origin), 1i32 << presented.0.clamp(0, 16)),
            None => (None, None, 1),
        };
        rust.movement.above = above_image;
        rust.movement.above_origin = above_origin;
        rust.movement.above_scale = above_scale;
        rust.movement.above_presented = above_origin.map(|_| presented);
        rust.movement.prepared_revision = rust.session.content_revision;
        rust.movement.prepared_layer = move_group_key(&paths);
        rust.movement.prepared_union = move_group_union(doc, &paths);
        true
    }

    pub fn move_preview_base(&self) -> QImage {
        self.rust().movement.base.clone().unwrap_or_default()
    }

    /// The layers above the moving group over transparency, drawn back over the
    /// moving image so the preview keeps the stacking order (#1250); null when
    /// the group is topmost.
    pub fn move_preview_above(&self) -> QImage {
        self.rust().movement.above.clone().unwrap_or_default()
    }

    pub fn move_preview_layer(&self) -> QImage {
        self.rust().movement.layer.clone().unwrap_or_default()
    }

    pub fn move_preview_x(&self) -> i32 {
        self.rust().movement.x
    }

    pub fn move_preview_y(&self) -> i32 {
        self.rust().movement.y
    }

    pub fn move_preview_opacity(&self) -> i32 {
        self.rust().movement.opacity
    }

    /// Rebuild a view preview's moving image when a drag of `(dx, dy)` has
    /// carried the on-screen part of the layer past the region it covers.
    /// True when the image (and its origin) changed.
    pub(in crate::cxxqt_object) fn follow_move_preview(
        mut self: Pin<&mut Self>,
        dx: i32,
        dy: i32,
    ) -> bool {
        if self.rust().movement.mask_move_baseline.is_some() {
            return self.render_mask_move_preview(dx, dy);
        }
        let mut guard = self.as_mut().rust_mut();
        let rust = &mut *guard;
        if let Some(blend) = rust.movement.blend.as_mut() {
            let gpu_compute = rust.gpu_compute;
            let Some((image, x, y)) = blend.render(dx, dy, gpu_compute) else {
                return false;
            };
            rust.movement.layer = Some(image);
            rust.movement.x = x;
            rust.movement.y = y;
            rust.movement.opacity = 255;
            return true;
        }
        let (Some(view), Some(doc)) = (rust.movement.view, rust.session.doc.as_ref()) else {
            return false;
        };
        let paths: Vec<String> = rust
            .movement
            .prepared_layer
            .lines()
            .map(str::to_string)
            .collect();
        let Some((pixels, view)) =
            super::view_preview::follow(doc, &paths, view, dx, dy, rust.gpu_compute)
        else {
            return false;
        };
        rust.movement.layer = Some(buffer_to_image(&pixels));
        rust.movement.view_pixels.layer = Some(pixels);
        rust.movement.x = view.region.left;
        rust.movement.y = view.region.top;
        rust.movement.view = Some(view);
        true
    }

    pub fn end_move_preview(mut self: Pin<&mut Self>) {
        self.as_mut().rust_mut().session.quick_mask.move_origin = None;
        self.as_mut().end_mask_move();
        // Keep the cache: the next press reuses a full-resolution preview when
        // the revision, topmost layer, and clamped rect are unchanged. A view
        // preview and a blend preview are rebuilt on every press
        // (`move_cache_valid`).
        let mut rust = self.as_mut().rust_mut();
        rust.movement.blend = None;
        rust.movement.drag_active = false;
    }

    pub fn commit_move(mut self: Pin<&mut Self>, dx: i32, dy: i32) -> bool {
        memory_gate::clear();
        if !self.rust().quick_mask_content_allowed() {
            return false;
        }
        if dx == 0 && dy == 0 {
            return false;
        }
        if let Some(path) = super::super::mask_move::target(self.rust()) {
            return self.commit_mask_move(path, dx, dy);
        }
        let Some(paths) = self.as_ref().move_group_paths() else {
            return false;
        };
        // Read before the layer moves: the moved selection rides in the same
        // history state as the layer.
        let carried = self
            .rust()
            .move_carries_selection()
            .then(|| {
                self.rust()
                    .session
                    .selection
                    .as_ref()
                    .map(|s| s.translate(dx, dy))
            })
            .flatten();
        let dirty = {
            let mut rust = self.as_mut().rust_mut();
            let Some(doc) = rust.session.doc.as_mut() else {
                return false;
            };
            let original = doc.clone();
            let dirty = translate_move_group(doc, &paths, dx, dy);
            let cost = dirty.map(move_commit_cost);
            if cost.is_some_and(|cost| !memory_gate::admit_commit(&cost).admitted()) {
                *doc = original;
                return false;
            }
            if dirty.is_some() {
                for path in &paths {
                    pictura_render::trim_to_content(doc, path);
                }
            }
            dirty
        };
        let Some(dirty) = dirty else {
            return false;
        };
        if let Some(selection) = carried {
            self.as_mut()
                .rust_mut()
                .session
                .set_selection_in_place(Some(selection));
        }
        self.as_mut()
            .commit_move_edit("Move Layer", |_| Edit::regions(vec![dirty], false));
        if self.rust().movement.lazy_pending {
            let mut rust = self.as_mut().rust_mut();
            if rust.movement.view.is_some() {
                rust.bake_move_stand_in(dx, dy);
            } else {
                rust.paint_reduced_stand_in(&[dirty]);
            }
        }
        // A deferred commit reports when its composite lands; a synchronous one
        // reports now so the canvas drops the drag preview either way.
        if !self.rust().move_composite_pending() {
            self.as_mut().move_committed();
        }
        true
    }

    pub fn commit_move_legacy(mut self: Pin<&mut Self>) -> bool {
        if self.rust().session.doc.is_none() {
            return false;
        }
        // The legacy bridge supplies neither the source paths nor their old bounds.
        self.as_mut().commit_move_edit("Move Layer", |_| Edit::Full);
        true
    }
}

impl PictureViewRust {
    /// Build and store a view preview of `paths` when the canvas presents one.
    /// It reads the layer stack, not `doc.composite`, so it stays valid while a
    /// Move commit's composite is still on its worker.
    pub(in crate::cxxqt_object) fn compute_view_move_preview(&mut self, paths: &[String]) -> bool {
        let Some(doc) = self.session.doc.as_ref() else {
            return false;
        };
        let mut baked = None;
        let Some(preview) = super::view_preview::view_preview_cached(
            doc,
            paths,
            self.presented_level,
            self.presented_rect,
            self.gpu_compute,
            &mut baked,
        ) else {
            return false;
        };
        // A group's image has each member's opacity baked in; one layer's
        // image carries none, so the preview applies it once.
        let opacity = match paths {
            [path] => match pictura_render::resolve_path(doc, path) {
                Some(layer) => layer.opacity as i32,
                None => return false,
            },
            _ => 255,
        };
        let above = super::view_preview::above_patch_with_baked(
            doc,
            baked.as_ref(),
            paths,
            self.presented_level.max(0) as u32,
            self.presented_rect,
            self.gpu_compute,
        );
        let union = move_group_union(doc, paths);
        self.movement.base = Some(preview.base);
        self.movement.base_origin = Some(preview.base_origin);
        self.movement.layer = Some(preview.layer);
        self.movement.x = preview.view.region.left;
        self.movement.y = preview.view.region.top;
        self.movement.opacity = opacity;
        self.movement.view = Some(preview.view);
        self.movement.view_pixels = preview.pixels;
        let (above_image, above_origin) = match above {
            Some((image, origin)) => (Some(image), Some(origin)),
            None => (None, None),
        };
        self.movement.above = above_image;
        self.movement.above_origin = above_origin;
        self.movement.above_scale = 1i32 << self.presented_level.clamp(0, 16);
        self.movement.above_presented =
            above_origin.map(|_| (self.presented_level, self.presented_rect));
        self.movement.prepared_revision = self.session.content_revision;
        self.movement.prepared_layer = move_group_key(paths);
        self.movement.prepared_union = union;
        true
    }
}
