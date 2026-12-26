mod bridge;
pub(in crate::cxxqt_object) mod content_aware;
mod convex;
mod dispatch;
mod distort;
mod geometry;
mod group;
mod mask_move;
mod mode_switch;
mod path;
mod perspective;
mod puppet_warp;
mod scale_about_pivot;
mod selection;
mod session;
mod skew;
mod smart_rect;
mod warp;

pub(in crate::cxxqt_object) use dispatch::land_hdr_conversion;
pub(in crate::cxxqt_object) use geometry::{rect_center, source_corners};
pub(in crate::cxxqt_object) use path::mapped as mapped_path;
pub(in crate::cxxqt_object) use session::{BlendPreview, MoveView, MoveViewPixels};

use super::geometry::{layer_has_effects, move_preview_region};
use super::image_view::{buffer_to_image, document_to_image};
use super::layer_codec::active_pixel_layer;
use super::state::PictureViewRust;
use crate::layer_target::LayerTarget;
use cxx_qt_lib::QImage;
use pictura_core::{layer_move_locked, Document, LayerStack, PsdRect};
use pictura_render::patch_buffer_region;

/// Build the move-preview base for the layers at `paths`: the authoritative
/// composite with each layer's rect recomposited as if hidden, then each layer's
/// prior `visible` flag restored, so starting a move never reveals an invisible
/// layer. A single path is the common case; a link set hides every member.
pub(super) fn build_move_preview_base(
    doc: &mut Document,
    paths: &[String],
    gpu_compute: bool,
) -> QImage {
    let mut members: Vec<(String, bool, PsdRect)> = Vec::new();
    for path in paths {
        if let Some(layer) = pictura_render::resolve_path(doc, path) {
            members.push((path.clone(), layer.visible, layer.rect));
        }
    }
    let Some(union) = members
        .iter()
        .map(|(_, _, rect)| *rect)
        .reduce(PsdRect::union)
    else {
        return QImage::default();
    };
    let composite_ok = doc.has_stored_composite();
    match move_preview_region(union, doc.width, doc.height, composite_ok) {
        Some((x0, y0, ..)) => {
            set_member_visibility(doc, &members, false);
            let (region, _backend) = pictura_render::composite(
                pictura_render::CompositeRequest::region(doc, union, gpu_compute),
            );
            restore_member_visibility(doc, &members);
            let mut base_buffer = doc.composite.buffer().clone();
            patch_buffer_region(&mut base_buffer, &region, x0, y0);
            buffer_to_image(&pictura_codec::buffer_to_srgb(doc, &base_buffer))
        }
        None => {
            // ponytail: a whole backdrop. Callers reach this only when
            // `backdrop_patch` refuses, where the hidden layers' reach is
            // unbounded (a knockout) (#1274).
            set_member_visibility(doc, &members, false);
            let base = document_to_image(doc, gpu_compute);
            restore_member_visibility(doc, &members);
            base
        }
    }
}

/// Hide (`visible` false) or restore each member's own prior `visible` flag.
fn set_member_visibility(doc: &mut Document, members: &[(String, bool, PsdRect)], visible: bool) {
    for (path, _, _) in members {
        if let Some(layer) = pictura_render::resolve_path_mut(doc, path) {
            layer.visible = visible;
        }
    }
}

fn restore_member_visibility(doc: &mut Document, members: &[(String, bool, PsdRect)]) {
    for (path, was_visible, _) in members {
        if let Some(layer) = pictura_render::resolve_path_mut(doc, path) {
            layer.visible = *was_visible;
        }
    }
}

/// Translate every layer in `paths` by `(dx, dy)` through
/// `translate_layer_path` and return the union of each moved layer's
/// before/after reach. A member that cannot be translated (a group, an
/// adjustment, a position-locked layer, or an unresolved path) is skipped;
/// `None` when nothing moved.
pub(super) fn translate_move_group(
    doc: &mut Document,
    paths: &[String],
    dx: i32,
    dy: i32,
) -> Option<PsdRect> {
    let mut candidate = doc.clone();
    let mut dirty: Option<PsdRect> = None;
    for path in paths {
        if movable_layer(&candidate, path).is_none()
            || pictura_render::resolve_path(&candidate, path).is_some_and(layer_move_locked)
        {
            continue;
        }
        let Some(before) = move_reach(&candidate, path) else {
            continue;
        };
        if !pictura_render::translate_layer_path(&mut candidate, path, dx, dy) {
            return None;
        }
        let after = move_reach(&candidate, path).unwrap_or(before);
        let rect = before.union(after);
        dirty = Some(dirty.map_or(rect, |acc| acc.union(rect)));
    }
    if dirty.is_some() {
        *doc = candidate;
    }
    dirty
}

/// What a move of the layer at `path` can change: a shape layer's reach (its
/// outline box with its effects and clipped run; its `rect` is the whole
/// canvas), a plain pixel layer's visible pixels (its rect is often the whole
/// canvas around a small mark, #1207), a layer with effects (or a group holding
/// one) its painted bounds, and any other layer's rect. `None` when the path
/// does not resolve.
fn move_reach(doc: &Document, path: &str) -> Option<PsdRect> {
    let layer = pictura_render::resolve_path(doc, path)?;
    if pictura_render::is_shape_layer(layer) {
        if let Some(reach) = pictura_render::damage::content_influence(doc, path) {
            return Some(reach);
        }
    }
    // A paragraph box can be document-sized around a few words; its ink is all
    // the composite reads, so a move damages (and previews) only that.
    if layer.is_type() {
        if let Some(ink) = pictura_render::damage::type_ink_influence(doc, path) {
            return Some(ink);
        }
    }
    // A drop shadow or glow paints outside the rect; damaging only the rect
    // leaves the old effect pixels behind as ghosts (#1778).
    let effects = layer_has_effects(layer);
    if effects {
        if let Some(reach) = pictura_render::damage::content_influence(doc, path) {
            return Some(reach);
        }
    }
    let plain = !layer.is_group() && !layer.has_adjustment_content() && !effects;
    if plain {
        if let Some(content) = pictura_render::content_rect(doc, path) {
            return Some(content);
        }
    }
    Some(layer.rect)
}

/// The move group's union rect, or `None` when a path does not resolve. The
/// preview cache keys on it: a rendered group's moving image is composited at
/// the layers' positions and clipped to the canvas, so any move makes it stale.
pub(super) fn move_group_union(doc: &Document, paths: &[String]) -> Option<(i32, i32, i32, i32)> {
    let mut bounds: Option<PsdRect> = None;
    for path in paths {
        let layer = pictura_render::resolve_path(doc, path)?;
        bounds = Some(bounds.map_or(layer.rect, |rect| rect.union(layer.rect)));
    }
    bounds.map(|rect| (rect.left, rect.top, rect.right, rect.bottom))
}

/// Render a link set (its members composited over transparency, each keeping
/// its own opacity and blend) cropped to the members' union rect, for the Move
/// preview. `paths` is panel order (topmost-first); the compositor wants
/// bottom-first, so they are reversed.
///
/// ponytail: a member whose blend mode reads the layers below previews as if
/// over transparency (the base is excluded from this render, as the existing
/// clipping-group preview does); the commit recomposites correctly. Only the
/// clamped union is composited (#1101). A group dragged entirely off the canvas
/// has an empty clamped crop, so the preview refuses and only the keyboard
/// nudge recovers it.
pub(super) fn rendered_move_group(
    doc: &Document,
    paths: &[String],
    gpu_compute: bool,
) -> Option<(QImage, i32, i32)> {
    let mut layers = Vec::with_capacity(paths.len());
    for path in paths.iter().rev() {
        layers.push(pictura_render::resolve_path(doc, path)?.clone());
    }
    let (left, top, right, bottom) = move_group_union(doc, paths)?;
    let (x0, y0) = (left.max(0), top.max(0));
    let (x1, y1) = (right.min(doc.width as i32), bottom.min(doc.height as i32));
    if x1 <= x0 || y1 <= y0 {
        return None;
    }
    let mut scratch = doc.clone();
    scratch.layers = LayerStack::from_layers(layers);
    let union = PsdRect {
        top: y0,
        left: x0,
        bottom: y1,
        right: x1,
    };
    let (rendered, _) = pictura_render::composite(pictura_render::CompositeRequest::region(
        &scratch,
        union,
        gpu_compute,
    ));
    let image = buffer_to_image(&pictura_codec::buffer_to_srgb(&scratch, &rendered));
    Some((image, x0, y0))
}

/// The paths of `path`'s link set in panel order (topmost-first), or just
/// `path` when it is not linked.
pub(super) fn link_members(rust: &PictureViewRust, doc: &Document, path: &str) -> Vec<String> {
    let Some(&id) = rust.session.link_sets.get(path) else {
        return vec![path.to_string()];
    };
    let members: Vec<String> = pictura_render::flatten_rows(doc)
        .into_iter()
        .filter(|(candidate, _)| rust.session.link_sets.get(candidate) == Some(&id))
        .map(|(candidate, _)| candidate)
        .collect();
    if members.is_empty() {
        vec![path.to_string()]
    } else {
        members
    }
}

/// The cache key of a move group: its paths joined so a different set or order
/// misses the cache.
pub(super) fn move_group_key(paths: &[String]) -> String {
    paths.join("\n")
}

/// The moving image's document-space origin and the opacity the preview applies:
/// a single layer's own rect/opacity, or a rendered group's union origin with
/// the opacity already baked in (255). A group's origin is clamped to the canvas
/// exactly as [`rendered_move_group`] crops it, so a cached preview and a fresh
/// one place the image identically.
pub(super) fn move_origin_opacity(doc: &Document, paths: &[String]) -> Option<(i32, i32, i32)> {
    if let [path] = paths {
        let layer = pictura_render::resolve_path(doc, path)?;
        return Some((layer.rect.left, layer.rect.top, layer.opacity as i32));
    }
    let mut bounds: Option<PsdRect> = None;
    for path in paths {
        let layer = pictura_render::resolve_path(doc, path)?;
        bounds = Some(bounds.map_or(layer.rect, |rect| rect.union(layer.rect)));
    }
    bounds.map(|rect| (rect.left.max(0), rect.top.max(0), 255))
}

/// The crop of a single non-shape layer's moving image and its offset from the
/// layer's rect: a type layer's ink, else its content rect (or the layer rect).
/// `None` for a shape layer, which is rendered whole, or several layers.
pub(super) fn move_content_rect(doc: &Document, paths: &[String]) -> Option<(PsdRect, (i32, i32))> {
    let [path] = paths else {
        return None;
    };
    let layer = pictura_render::resolve_path(doc, path)?;
    if pictura_render::is_shape_layer(layer) {
        return None;
    }
    let content = if layer.is_type() {
        pictura_render::damage::type_ink_influence(doc, path)
    } else {
        pictura_render::content_rect(doc, path)
    };
    let mut rect = content
        .and_then(|content| content.intersect(layer.rect))
        .unwrap_or(layer.rect);
    if !layer.is_type() && layer_has_effects(layer) {
        let pad = pictura_render::layer_effects_pad(layer);
        if let Some(clipped) = rect.grow(pad).clip_to(doc.width, doc.height) {
            rect = clipped;
        }
    }
    Some((
        rect,
        (rect.left - layer.rect.left, rect.top - layer.rect.top),
    ))
}

impl PictureViewRust {
    /// The crop offset of the Move preview's moving image, recomputed for a
    /// cache hit: a type layer keeps its box after a commit, so its ink offset
    /// must not reset to zero.
    pub(super) fn cached_move_offset(&self, paths: &[String]) -> (i32, i32) {
        self.session
            .doc
            .as_ref()
            .and_then(|doc| move_content_rect(doc, paths))
            .map_or((0, 0), |(_, offset)| offset)
    }
}

/// The layer at `path` the Move tool drags: a pixel layer, or a shape layer,
/// whose outline moves.
pub(super) fn movable_layer<'a>(doc: &'a Document, path: &str) -> Option<&'a pictura_core::Layer> {
    active_pixel_layer(doc, Some(path)).or_else(|| {
        pictura_render::resolve_path(doc, path).filter(|l| pictura_render::is_shape_layer(l))
    })
}

/// Duplicate every selected movable layer, retargeting the selection at the
/// copies. Returns their paths in panel order, `None` when nothing is movable.
pub(super) fn duplicate_move_target(
    doc: &mut Document,
    target: &mut LayerTarget,
) -> Option<Vec<String>> {
    let sources: Vec<&str> = target
        .selected()
        .iter()
        .map(String::as_str)
        .filter(|path| {
            movable_layer(doc, path).is_some_and(|layer| layer.visible && !layer_move_locked(layer))
        })
        .collect();
    let created = pictura_render::duplicate_paths(doc, &sources);
    let anchor = created.last()?.clone();
    target.select(created.iter().cloned(), Some(anchor), Some(doc));
    Some(created)
}

pub(super) struct MoveSession {
    base: Option<QImage>,
    /// Where a preview's backdrop patch sits; `None` for a whole-document base.
    base_origin: Option<(i32, i32)>,
    /// The view a Move preview was built from; `None` for a full-resolution
    /// preview. Its images are then at the view's level, not 1:1.
    view: Option<MoveView>,
    /// A non-Normal layer's blend preview inputs (#832); `None` for a Normal
    /// or view preview.
    blend: Option<BlendPreview>,
    /// The view preview's images as pixels, for a lazy commit's stand-in tiles.
    view_pixels: MoveViewPixels,
    layer: Option<QImage>,
    x: i32,
    y: i32,
    /// The layers above a moving group over transparency, drawn back over the
    /// moving image so a Move preview keeps the document's stacking order
    /// (#1250); `None` when the moving group is topmost. `above_scale` is
    /// document pixels per image pixel.
    above: Option<QImage>,
    above_origin: Option<(i32, i32)>,
    above_scale: i32,
    /// The presented level and rect `above` was built for; a pan or zoom
    /// makes its coverage stale.
    above_presented: Option<(i32, PsdRect)>,
    /// Where a single pixel layer's moving image sits inside the layer's rect:
    /// the image covers only the layer's content (#1207), so a cached preview
    /// is placed at the moved rect plus this offset.
    layer_offset: (i32, i32),
    opacity: i32,
    prepared_revision: u64,
    /// The move-group key (its paths joined by `\n`) the move-preview base was
    /// built from; empty when no whole-layer preview is prepared.
    prepared_layer: String,
    /// The move group's union rect when the moving image is a rendered group.
    /// A rendered group is composited at the layers' positions and clipped to
    /// the canvas, so a move makes the cached image stale; the cache is reused
    /// only while this rect is unchanged.
    prepared_union: Option<(i32, i32, i32, i32)>,
    preview_cache_hit: bool,
    /// A Move drag is down. A landing composite must not clear its preview.
    drag_active: bool,
    mask_move_baseline: Option<(String, pictura_core::Layer)>,
    /// Whether the live transform belongs to the Move tool's per-gesture
    /// controls box. Such a session is never modal and does not lock edits.
    controls: bool,
    /// The level a transform session's preview images were built at:
    /// `2^level` document pixels a preview pixel (#1297).
    level: u32,
    /// A layered RGB Move left its display tiles stale: the drag preview stays
    /// until the presented tiles rebuild from the moved layers.
    lazy_pending: bool,
}

impl Default for MoveSession {
    fn default() -> Self {
        Self {
            base: None,
            base_origin: None,
            view: None,
            blend: None,
            view_pixels: Default::default(),
            layer: None,
            x: 0,
            y: 0,
            above: None,
            above_origin: None,
            above_scale: 1,
            above_presented: None,
            layer_offset: (0, 0),
            opacity: 0,
            prepared_revision: 0,
            prepared_layer: String::new(),
            prepared_union: None,
            preview_cache_hit: false,
            drag_active: false,
            mask_move_baseline: None,
            controls: false,
            level: 0,
            lazy_pending: false,
        }
    }
}

impl MoveSession {
    pub(super) fn reset_for_document(&mut self) {
        *self = Self::default();
    }

    pub(super) fn clear_overlay(&mut self) {
        *self = Self {
            controls: self.controls,
            lazy_pending: self.lazy_pending,
            ..Self::default()
        };
    }

    pub(super) fn controls(&self) -> bool {
        self.controls
    }
    pub(super) fn end_controls(&mut self) {
        self.controls = false;
    }
    pub(super) fn dragging(&self) -> bool {
        self.drag_active
    }
    pub(super) fn lazy_pending(&self) -> bool {
        self.lazy_pending
    }
    pub(super) fn set_lazy_pending(&mut self, value: bool) {
        self.lazy_pending = value;
    }
    pub(super) fn view(&self) -> Option<MoveView> {
        self.view
    }
    pub(super) fn pixels(&self) -> &MoveViewPixels {
        &self.view_pixels
    }
    pub(super) fn base_origin(&self) -> Option<(i32, i32)> {
        self.base_origin
    }
    pub(super) fn opacity(&self) -> i32 {
        self.opacity
    }

    pub(super) fn preview_duplicate(
        &mut self,
        base: QImage,
        layer: QImage,
        opacity: i32,
        revision: u64,
    ) {
        self.base = Some(base);
        self.base_origin = None;
        self.view = None;
        self.view_pixels = Default::default();
        self.layer = Some(layer);
        self.x = 0;
        self.y = 0;
        self.layer_offset = (0, 0);
        self.opacity = opacity;
        self.prepared_revision = revision;
        // The empty sentinel excludes the selection from whole-layer cache hits.
        self.prepared_layer.clear();
        self.prepared_union = None;
        self.preview_cache_hit = false;
    }
}
#[cfg(test)]
impl MoveSession {
    pub(super) fn seed_base(&mut self, origin: (i32, i32), key: &str) {
        self.base_origin = Some(origin);
        self.prepared_layer = key.to_owned();
    }
    pub(super) fn seed_above(&mut self, level: i32, rect: PsdRect) {
        self.above = Some(QImage::default());
        self.above_origin = Some((1, 2));
        self.above_scale = 1 << level;
        self.above_presented = Some((level, rect));
        self.level = 2;
    }
    pub(super) fn seed_controls(&mut self, layer: pictura_core::Layer) {
        self.controls = true;
        self.drag_active = true;
        self.mask_move_baseline = Some(("0".into(), layer));
    }
    pub(super) fn assert_cleared(&self) {
        assert!(self.above.is_none());
        assert!(self.above_origin.is_none());
        assert_eq!(self.above_scale, 1);
        assert!(self.above_presented.is_none());
        assert_eq!(self.level, 0);
        assert!(!self.controls);
        assert!(!self.drag_active);
        assert!(self.base_origin.is_none());
        assert!(self.prepared_layer.is_empty());
        assert!(self.mask_move_baseline.is_none());
    }
}
