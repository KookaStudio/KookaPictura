//! The Move tool's view preview (#1148). A layer too large to bake whole is
//! previewed from what the canvas shows: the backdrop under the layer's
//! on-screen part and the moving pixels around the view, both at the level the
//! canvas presents. The work follows the view, not the document.

use super::super::super::geometry::layer_has_effects;
use super::super::super::image_view::{buffer_to_image, current_buffer};
use super::preview::{moving_group_pixels, moving_layer_pixels};
use cxx_qt_lib::QImage;
use pictura_core::{
    BlendMode, Channel, Document, Knockout, Layer, LayerStack, PixelBuffer, Plane, PsdRect,
};
use pictura_render::planar::into_rgba_frame;
use pictura_render::{CompositeRequest, ContentRoute, FilterProxy, PyramidLevel};

/// Content above this many pixels is previewed from the view. Below it the
/// whole-content patch stays cheap and keeps full resolution.
pub(in crate::cxxqt_object) const VIEW_PREVIEW_PIXELS: i64 = 4_000_000;

/// The deepest level a view preview is built at; deeper levels do not exist.
pub(super) const MAX_LEVEL: u32 = 16;

const EMPTY: PsdRect = PsdRect {
    top: 0,
    left: 0,
    bottom: 0,
    right: 0,
};

/// What a view preview was built for and what it covers.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub(in crate::cxxqt_object) struct MoveView {
    pub(in crate::cxxqt_object) level: u32,
    /// The document rect the canvas presents, clamped to the canvas.
    pub(in crate::cxxqt_object) visible: PsdRect,
    /// The document rect the moving image covers; empty when none of the
    /// layer is near the view.
    pub(in crate::cxxqt_object) region: PsdRect,
    /// The moving layer's content bounds, which the marching ants box.
    pub(in crate::cxxqt_object) content: PsdRect,
}

impl MoveView {
    /// Document pixels per preview pixel.
    pub(in crate::cxxqt_object) fn scale(&self) -> i32 {
        1 << self.level
    }
}

pub(super) struct ViewPreview {
    /// The backdrop under the layer's on-screen part; null when none of the
    /// layer is on screen.
    pub(super) base: QImage,
    pub(super) base_origin: (i32, i32),
    /// The layer over the view's region; null when the region is empty.
    pub(super) layer: QImage,
    pub(super) view: MoveView,
    /// The straight sRGB pixels of `base` and `layer`.
    pub(super) pixels: MoveViewPixels,
}

/// A view preview's images as straight sRGB pixels at its level, which a lazy
/// Move commit paints into the stale display tiles as their stand-in.
#[derive(Clone, Debug, Default)]
pub(in crate::cxxqt_object) struct MoveViewPixels {
    pub(in crate::cxxqt_object) base: Option<PixelBuffer>,
    pub(in crate::cxxqt_object) layer: Option<PixelBuffer>,
}

/// The view preview of the move group at `paths` with the canvas presenting
/// `level` over `visible`, or `None` when the whole-content preview should run:
/// a member that is type, a smart object, a group, or adjustment content,
/// content under [`VIEW_PREVIEW_PIXELS`], or no presented view.
#[cfg(test)]
pub(super) fn view_preview(
    doc: &Document,
    paths: &[String],
    level: i32,
    visible: PsdRect,
    gpu_compute: bool,
) -> Option<ViewPreview> {
    view_preview_cached(doc, paths, level, visible, gpu_compute, &mut None)
}

/// [`view_preview`], storing the baked backdrop document (when one was built)
/// in `baked` so [`above_patch_with_baked`] can reuse it.
pub(super) fn view_preview_cached(
    doc: &Document,
    paths: &[String],
    level: i32,
    visible: PsdRect,
    gpu_compute: bool,
    baked: &mut Option<Document>,
) -> Option<ViewPreview> {
    let content = group_content(doc, paths)?;
    if area(content) <= VIEW_PREVIEW_PIXELS {
        return None;
    }
    let level = u32::try_from(level)
        .ok()
        .filter(|&level| level <= MAX_LEVEL)?;
    let visible = visible.intersect(canvas(doc))?;
    let scale = 1i32 << level;
    let (base, base_origin) = match content.intersect(visible) {
        Some(patch) => {
            let patch = align(patch, scale).intersect(canvas(doc))?;
            let base = backdrop_pixels_cached(doc, paths, level, patch, gpu_compute, baked)?;
            (Some(base), (patch.left, patch.top))
        }
        None => (None, (0, 0)),
    };
    // A layer far off screen starts with no moving image; [`follow`] builds
    // one when a drag brings it into view.
    let (layer, region) = match moving_region(content, visible, scale) {
        Some(region) => (
            Some(moving_pixels(doc, paths, region, level, gpu_compute)?),
            region,
        ),
        None => (None, EMPTY),
    };
    let image = |pixels: &Option<PixelBuffer>| {
        pixels
            .as_ref()
            .map_or_else(QImage::default, buffer_to_image)
    };
    Some(ViewPreview {
        base: image(&base),
        base_origin,
        layer: image(&layer),
        pixels: MoveViewPixels { base, layer },
        view: MoveView {
            level,
            visible,
            region,
            content,
        },
    })
}

/// The union of the members' reach, or `None` when a member does not resolve,
/// is type, a smart object, a group, or adjustment content, or none has
/// content. A shape's or styled layer's reach is what it paints, past its
/// pixels; any other layer's is its pixel content.
fn group_content(doc: &Document, paths: &[String]) -> Option<PsdRect> {
    let mut content: Option<PsdRect> = None;
    for path in paths {
        let layer = pictura_render::resolve_path(doc, path)?;
        let shape = pictura_render::is_shape_layer(layer);
        if layer.is_group()
            || layer.is_type()
            || layer.smart_object().is_some()
            || (!shape && layer.has_adjustment_content())
        {
            return None;
        }
        let reach = if shape || layer_has_effects(layer) {
            pictura_render::damage::content_influence(doc, path)
                .or_else(|| pictura_render::layer_paint_bounds(doc, path))
                .or_else(|| pictura_render::content_rect(doc, path))
        } else {
            pictura_render::content_rect(doc, path)
        };
        if let Some(reach) = reach {
            content = Some(content.map_or(reach, |content| content.union(reach)));
        }
    }
    content
}

/// The moving image of the group over `region` at `level`: one layer alone,
/// or several composited together.
fn moving_pixels(
    doc: &Document,
    paths: &[String],
    region: PsdRect,
    level: u32,
    gpu_compute: bool,
) -> Option<PixelBuffer> {
    match paths {
        [path] => moving_layer_pixels(doc, path, region, level, gpu_compute),
        _ => moving_group_pixels(doc, paths, region, level, gpu_compute),
    }
}

/// The moving image's pixels again for a drag that has carried the view `(dx, dy)`
/// across the group, when the part of its content now on screen leaves the
/// region it covers; `None` while the current image still covers it.
pub(super) fn follow(
    doc: &Document,
    paths: &[String],
    view: MoveView,
    dx: i32,
    dy: i32,
    gpu_compute: bool,
) -> Option<(PixelBuffer, MoveView)> {
    let shown = offset(view.visible, -dx, -dy);
    // The moving image covers the content, not the layers' rects: a shape's
    // rect would always contain the view and never rebuild.
    let needed = shown.intersect(view.content)?;
    if contains(view.region, needed) {
        return None;
    }
    let region = moving_region(view.content, shown, view.scale())?;
    let pixels = moving_pixels(doc, paths, region, view.level, gpu_compute)?;
    Some((pixels, MoveView { region, ..view }))
}

/// The document without the layers at `paths`, composited over `patch` at
/// `level` (see [`level_pixels`]).
pub(super) fn backdrop(
    doc: &Document,
    paths: &[String],
    level: u32,
    patch: PsdRect,
    gpu_compute: bool,
) -> Option<QImage> {
    backdrop_pixels(doc, paths, level, patch, gpu_compute).map(|pixels| buffer_to_image(&pixels))
}

/// [`backdrop`]'s straight sRGB pixels.
fn backdrop_pixels(
    doc: &Document,
    paths: &[String],
    level: u32,
    patch: PsdRect,
    gpu_compute: bool,
) -> Option<PixelBuffer> {
    backdrop_pixels_cached(doc, paths, level, patch, gpu_compute, &mut None)
}

fn backdrop_pixels_cached(
    doc: &Document,
    paths: &[String],
    level: u32,
    patch: PsdRect,
    gpu_compute: bool,
    baked: &mut Option<Document>,
) -> Option<PixelBuffer> {
    let mut hidden = doc.clone();
    for path in paths {
        let target = pictura_render::resolve_path_mut(&mut hidden, path)?;
        target.visible = false;
        // A hidden layer draws nothing; without its planes the reduction skips it.
        target.channels_mut().clear();
    }
    level_pixels_cached(&hidden, patch, level, gpu_compute, baked)
}

/// `doc` composited over `rect` (on the level grid, clamped to the canvas) at
/// `level`, as straight sRGB. Level 0 composites the rect exactly. A deeper
/// level composites a reduced copy when it draws faithfully, and otherwise
/// bakes each unfaithful layer to a raster over its own reach and reduces that
/// copy (#1933). The baked reduction is approximate where an effect or blend
/// reads the layers below and at antialiased edges; when a layer cannot be
/// baked, the rect is composited at full resolution and halved as the display
/// pyramid does (#1101), which is exact for any content and costs the rect.
fn level_pixels(
    doc: &Document,
    rect: PsdRect,
    level: u32,
    gpu_compute: bool,
) -> Option<PixelBuffer> {
    level_pixels_cached(doc, rect, level, gpu_compute, &mut None)
}

fn level_pixels_cached(
    doc: &Document,
    rect: PsdRect,
    level: u32,
    gpu_compute: bool,
    baked: &mut Option<Document>,
) -> Option<PixelBuffer> {
    if level == 0 {
        let (buffer, _) =
            pictura_render::composite(CompositeRequest::region(doc, rect, gpu_compute));
        return Some(pictura_codec::display_to_srgb(doc, &buffer).into_owned());
    }
    if FilterProxy::reduces_faithfully(doc) {
        return reduce_level(doc, rect, level, gpu_compute);
    }
    if baked.is_none() {
        *baked = baked_unfaithful(doc, gpu_compute);
    }
    if let Some(baked) = baked.as_ref() {
        if let Some(pixels) = reduce_level(baked, rect, level, gpu_compute) {
            return Some(pixels);
        }
    }
    exact_level_pixels(doc, rect, level)
}

/// The faithful reduced copy of `doc` over `rect` at `level`.
fn reduce_level(
    doc: &Document,
    rect: PsdRect,
    level: u32,
    gpu_compute: bool,
) -> Option<PixelBuffer> {
    let scale = 1i32 << level;
    let reduced = FilterProxy::new(doc, None, rect, 1.0 / f64::from(scale))?.into_document();
    let buffer = current_buffer(&reduced, gpu_compute);
    Some(pictura_codec::display_to_srgb(&reduced, &buffer).into_owned())
}

/// The exact display-pyramid composite of `doc` over `rect` at `level`.
fn exact_level_pixels(doc: &Document, rect: PsdRect, level: u32) -> Option<PixelBuffer> {
    let scale = 1i32 << level;
    let at_level = PsdRect {
        top: rect.top.div_euclid(scale),
        left: rect.left.div_euclid(scale),
        bottom: ceil_to(rect.bottom, scale) / scale,
        right: ceil_to(rect.right, scale) / scale,
    };
    let frame = pictura_render::composite_region_level(doc, at_level, level as usize, &|chunk| {
        into_rgba_frame(pictura_codec::display_to_srgb(doc, &chunk).into_owned())
    });
    Some(straight_planar(&frame))
}

/// A copy of `doc` with each visible unfaithful leaf layer replaced by its
/// full-resolution raster over its own reach, or `None` when nothing needs
/// baking or a visible unfaithful group cannot be baked.
// ponytail: approximate where an effect or blend reads the layers below,
// because each unfaithful layer renders alone over transparency, and at
// antialiased edges because the reduced copy averages straight channels; the
// display tiles rebuild the exact pyramid.
fn baked_unfaithful(doc: &Document, gpu_compute: bool) -> Option<Document> {
    let mut paths = Vec::new();
    if !collect_unfaithful(doc.layers.as_slice(), "", &mut paths) || paths.is_empty() {
        return None;
    }
    let mut baked = doc.clone();
    let mut scratch = doc.clone();
    for path in paths {
        let layer = pictura_render::resolve_path(doc, &path)?;
        let replacement = baked_layer(doc, &path, layer, &mut scratch, gpu_compute)?;
        *pictura_render::resolve_path_mut(&mut baked, &path)? = replacement;
    }
    FilterProxy::reduces_faithfully(&baked).then_some(baked)
}

/// The panel paths of the visible leaf layers a reduced copy would misdraw.
/// `false` when a visible group itself carries effects, which this does not
/// bake.
fn collect_unfaithful(layers: &[Layer], prefix: &str, out: &mut Vec<String>) -> bool {
    for (index, layer) in layers.iter().enumerate() {
        if !layer.visible {
            continue;
        }
        let path = if prefix.is_empty() {
            index.to_string()
        } else {
            format!("{prefix}/{index}")
        };
        if layer.is_group() {
            if pictura_render::has_layer_style(layer) {
                return false;
            }
            if !collect_unfaithful(layer.children().as_slice(), &path, out) {
                return false;
            }
        } else if layer_needs_bake(layer) {
            out.push(path);
        }
    }
    true
}

/// Whether a visible leaf layer is one `FilterProxy::reduces_faithfully`
/// rejects.
fn layer_needs_bake(layer: &Layer) -> bool {
    if pictura_render::has_layer_style(layer) {
        return true;
    }
    match pictura_render::content_route(layer) {
        ContentRoute::PassThroughGroup
        | ContentRoute::IsolatedGroup
        | ContentRoute::Adjustment(_)
        | ContentRoute::UndecodedAdjustment
        | ContentRoute::Pixels => false,
        ContentRoute::Fill(_) => pictura_render::is_fill_content_layer(layer),
        ContentRoute::SmartFiltered
        | ContentRoute::SmartSource
        | ContentRoute::TypeSource
        | ContentRoute::UndecodedVectorFill => true,
    }
}

/// The plain pixel layer that replaces `layer` in the baked document: its
/// appearance rendered over `reach` at full resolution, keeping the blending
/// attributes that read the backdrop.
fn baked_layer(
    doc: &Document,
    path: &str,
    layer: &Layer,
    scratch: &mut Document,
    gpu_compute: bool,
) -> Option<Layer> {
    let reach = unfaithful_reach(doc, path, layer);
    let channels = match reach {
        Some(reach) => {
            let mut rendered = layer.clone();
            rendered.visible = true;
            rendered.opacity = 255;
            rendered.fill = 255;
            rendered.blend = BlendMode::Normal;
            rendered.blend_key = None;
            rendered.blend_if = None;
            rendered.blending_ranges = Plane::default();
            rendered.knockout = Knockout::None;
            rendered.clipping = false;
            rendered.restricted_channels.clear();
            scratch.layers = LayerStack::from_layers(vec![rendered]);
            let (buffer, _) =
                pictura_render::composite(CompositeRequest::region(scratch, reach, gpu_compute));
            if buffer.width != reach.width().max(0) as u32
                || buffer.height != reach.height().max(0) as u32
            {
                return None;
            }
            channels_from_buffer(&buffer)
        }
        None => Vec::new(),
    };
    let mut baked = Layer::default();
    baked.name = layer.name.clone();
    baked.rect = reach.unwrap_or(EMPTY);
    baked.blend = layer.blend;
    baked.opacity = layer.opacity;
    baked.fill = layer.fill;
    baked.lock = layer.lock;
    baked.color = layer.color;
    baked.clipping = layer.clipping;
    baked.visible = true;
    baked.background = layer.background;
    baked.blending_ranges = layer.blending_ranges.clone();
    baked.knockout = layer.knockout;
    baked.blend_clipping = layer.blend_clipping;
    baked.blend_interior = layer.blend_interior;
    baked.transparency_shapes = layer.transparency_shapes;
    baked.restricted_channels = layer.restricted_channels.clone();
    baked.blend_if = layer.blend_if.clone();
    baked.set_channels(channels);
    Some(baked)
}

/// The document rect `layer` can paint inside the canvas. A type layer with a
/// raster uses its ink plus effect pad; every other layer uses its paint
/// bounds.
fn unfaithful_reach(doc: &Document, path: &str, layer: &Layer) -> Option<PsdRect> {
    let reach = if layer.is_type() && layer.channels().iter().any(|channel| channel.id == -1) {
        pictura_render::damage::type_ink_influence(doc, path)
    } else {
        pictura_render::layer_paint_bounds(doc, path)
    }?;
    reach.clip_to(doc.width, doc.height)
}

/// A rendered straight RGBA buffer as the four layer channels of a pixel
/// layer.
fn channels_from_buffer(buffer: &PixelBuffer) -> Vec<Channel> {
    let plane = buffer.width as usize * buffer.height as usize;
    if plane == 0 || buffer.channels < 4 {
        return Vec::new();
    }
    [0i16, 1, 2, -1]
        .into_iter()
        .enumerate()
        .map(|(index, id)| Channel {
            id,
            data: buffer.data[index * plane..(index + 1) * plane]
                .to_vec()
                .into(),
        })
        .collect()
}

/// A premultiplied interleaved RGBA pyramid region as a straight planar RGBA
/// buffer, the form the preview images and the lazy commit's stand-in take.
fn straight_planar(level: &PyramidLevel) -> PixelBuffer {
    let (width, height) = (level.width(), level.height());
    let plane = width as usize * height as usize;
    let mut buffer = PixelBuffer::new(width, height, 4);
    let out = buffer.data.as_mut_slice();
    for (i, px) in level.data().as_chunks::<4>().0.iter().enumerate() {
        let a = px[3];
        let unpremultiply = |c: u8| match a {
            0 => 0,
            255 => c,
            _ => ((u32::from(c) * 255 + u32::from(a) / 2) / u32::from(a)).min(255) as u8,
        };
        out[i] = unpremultiply(px[0]);
        out[plane + i] = unpremultiply(px[1]);
        out[2 * plane + i] = unpremultiply(px[2]);
        out[3 * plane + i] = a;
    }
    buffer
}

/// The layers above the moving group at `paths`, composited over transparency
/// over `visible` at `level`, so the preview can draw them back over the moving
/// image and keep the document's stacking order (#1250). `None` when the
/// topmost moving layer is already the topmost layer.
pub(super) fn above_patch(
    doc: &Document,
    paths: &[String],
    level: u32,
    visible: PsdRect,
    gpu_compute: bool,
) -> Option<(QImage, (i32, i32))> {
    above_patch_with_baked(doc, None, paths, level, visible, gpu_compute)
}

/// [`above_patch`], reusing the backdrop's baked document when `baked` is
/// present so its unfaithful layers are not rendered again.
pub(super) fn above_patch_with_baked(
    doc: &Document,
    baked: Option<&Document>,
    paths: &[String],
    level: u32,
    visible: PsdRect,
    gpu_compute: bool,
) -> Option<(QImage, (i32, i32))> {
    let rows = pictura_render::flatten_rows(doc);
    let topmost = paths
        .iter()
        .filter_map(|path| rows.iter().position(|(candidate, _)| candidate == path))
        .min()?;
    if topmost == 0 {
        return None;
    }
    // Hiding every layer at or below the topmost moving member leaves exactly
    // the layers above the group, through their own groups and clipping runs.
    // A hidden layer draws nothing; without its planes a reduction skips it.
    let mut above = baked.unwrap_or(doc).clone();
    for (path, _) in &rows[topmost..] {
        if let Some(layer) = pictura_render::resolve_path_mut(&mut above, path) {
            layer.visible = false;
            layer.channels_mut().clear();
        }
    }
    let visible = visible.intersect(canvas(doc))?;
    let level = level.min(MAX_LEVEL);
    let rect = align(visible, 1i32 << level).intersect(canvas(doc))?;
    let pixels = level_pixels(&above, rect, level, gpu_compute)?;
    Some((buffer_to_image(&pixels), (rect.left, rect.top)))
}

/// The part of `layer_rect` within a quarter view of `visible`, on the level
/// grid. The margin lets a drag run a quarter view before [`follow`] rebuilds.
fn moving_region(layer_rect: PsdRect, visible: PsdRect, scale: i32) -> Option<PsdRect> {
    let (mx, my) = (visible.width() / 4, visible.height() / 4);
    let grown = PsdRect {
        top: visible.top.saturating_sub(my),
        left: visible.left.saturating_sub(mx),
        bottom: visible.bottom.saturating_add(my),
        right: visible.right.saturating_add(mx),
    };
    align(grown.intersect(layer_rect)?, scale).intersect(inner_aligned(layer_rect, scale))
}

/// `layer_rect` aligned inside itself to the level grid, so each preview pixel
/// is a whole footprint; the rect itself when that leaves nothing.
pub(super) fn inner_aligned(layer_rect: PsdRect, scale: i32) -> PsdRect {
    let inner = PsdRect {
        top: ceil_to(layer_rect.top, scale),
        left: ceil_to(layer_rect.left, scale),
        bottom: floor_to(layer_rect.bottom, scale),
        right: floor_to(layer_rect.right, scale),
    };
    if inner.width() > 0 && inner.height() > 0 {
        inner
    } else {
        layer_rect
    }
}

pub(super) fn align(rect: PsdRect, scale: i32) -> PsdRect {
    PsdRect {
        top: floor_to(rect.top, scale),
        left: floor_to(rect.left, scale),
        bottom: ceil_to(rect.bottom, scale),
        right: ceil_to(rect.right, scale),
    }
}

fn floor_to(v: i32, scale: i32) -> i32 {
    v.div_euclid(scale) * scale
}

fn ceil_to(v: i32, scale: i32) -> i32 {
    -(-v).div_euclid(scale) * scale
}

pub(super) fn canvas(doc: &Document) -> PsdRect {
    PsdRect {
        top: 0,
        left: 0,
        bottom: i32::try_from(doc.height).unwrap_or(i32::MAX),
        right: i32::try_from(doc.width).unwrap_or(i32::MAX),
    }
}

pub(super) fn area(rect: PsdRect) -> i64 {
    i64::from(rect.width().max(0)) * i64::from(rect.height().max(0))
}

fn offset(rect: PsdRect, dx: i32, dy: i32) -> PsdRect {
    PsdRect {
        top: rect.top + dy,
        left: rect.left + dx,
        bottom: rect.bottom + dy,
        right: rect.right + dx,
    }
}

fn contains(outer: PsdRect, inner: PsdRect) -> bool {
    inner.left >= outer.left
        && inner.top >= outer.top
        && inner.right <= outer.right
        && inner.bottom <= outer.bottom
}

#[cfg(test)]
#[path = "view_preview_tests.rs"]
mod tests;
