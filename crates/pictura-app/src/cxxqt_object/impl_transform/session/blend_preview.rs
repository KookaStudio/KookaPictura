//! The Move preview of a layer whose blend mode is not Normal (#832).
//!
//! A Normal layer is drawn source-over the backdrop, so the cached base plus
//! the layer image is exact. Any other blend reads the backdrop per pixel, and
//! the moving pixels land on a different backdrop each frame. This module
//! caches the document with the moving layer hidden and, per drag frame,
//! composites the moved layer over it with the engine's own blend formulas in
//! the document's working colour space. The result is the whole destination
//! rectangle, drawn with source composition over the live canvas.

use super::preview;
use crate::cxxqt_object::helpers_composite::buffer_to_image;
use cxx_qt_lib::QImage;
use pictura_core::{
    BlendMode, Channel, ColorLabel, Document, Layer, LayerParts, LayerStack, LockFlags,
    PixelBuffer, PsdRect,
};

/// The layer's own reach in the canvas: a shape's paint bounds, else its
/// content rect, clipped to the document.
fn source_rect(doc: &Document, path: &str) -> Option<PsdRect> {
    let layer = pictura_render::resolve_path(doc, path)?;
    let rect = if pictura_render::is_shape_layer(layer) {
        pictura_render::layer_paint_bounds(doc, path)
            .and_then(|bounds| bounds.intersect(layer.rect))
            .unwrap_or(layer.rect)
    } else {
        super::super::move_content_rect(doc, &[path.to_string()])?.0
    };
    let canvas = PsdRect {
        top: 0,
        left: 0,
        bottom: doc.height as i32,
        right: doc.width as i32,
    };
    rect.intersect(canvas)
}

/// A pixel layer over `rect` from a planar working-space buffer, with `blend`
/// and `opacity` applied when the compositor blends it.
fn layer_from_buffer(
    name: &str,
    rect: PsdRect,
    buffer: &PixelBuffer,
    blend: BlendMode,
    opacity: u8,
) -> Option<Layer> {
    let (w, h) = (rect.width().max(0) as usize, rect.height().max(0) as usize);
    if w == 0 || h == 0 || buffer.width as usize != w || buffer.height as usize != h {
        return None;
    }
    let n = w * h;
    let plane = |index: usize, id: i16| Channel {
        id,
        data: buffer.data[index * n..(index + 1) * n].to_vec().into(),
    };
    let channels = match buffer.channels {
        1 => vec![plane(0, 0)],
        2 => vec![plane(0, 0), plane(1, -1)],
        3 => vec![plane(0, 0), plane(1, 1), plane(2, 2)],
        4 => vec![plane(0, 0), plane(1, 1), plane(2, 2), plane(3, -1)],
        _ => return None,
    };
    Some(pictura_codec::layer_from_parts(LayerParts {
        name: name.to_string(),
        rect,
        blend,
        opacity,
        fill: 255,
        lock: LockFlags::default(),
        color: ColorLabel::None,
        clipping: false,
        visible: true,
        channels,
        ..Default::default()
    }))
}

/// A blend-mode Move preview's cached inputs: the document with the moving
/// layer hidden, the moving layer alone, and a document that carries the real
/// document's colour settings for the compositor.
pub(in crate::cxxqt_object) struct BlendPreview {
    base: Layer,
    source: Layer,
    source_rect: PsdRect,
    scratch: Document,
}

impl BlendPreview {
    /// `None` for a Normal layer, a layer with no reach, or one the preview
    /// cannot bound.
    pub(super) fn new(doc: &Document, path: &str, gpu_compute: bool) -> Option<Self> {
        let layer = pictura_render::resolve_path(doc, path)?;
        if layer.blend == BlendMode::Normal {
            return None;
        }
        let rect = source_rect(doc, path)?;
        let buffer = preview::moving_layer_buffer(doc, path, rect, 0, gpu_compute)?;
        let source = layer_from_buffer("Move source", rect, &buffer, layer.blend, layer.opacity)?;
        let base_buffer = preview::hidden_composite_buffer(doc, &[path.to_string()], gpu_compute)?;
        let canvas = PsdRect {
            top: 0,
            left: 0,
            bottom: doc.height as i32,
            right: doc.width as i32,
        };
        let base = layer_from_buffer("Move base", canvas, &base_buffer, BlendMode::Normal, 255)?;
        // The scratch keeps the real document's mode, depth, profile, and
        // patterns; only its layer stack is replaced per frame.
        let mut scratch = doc.clone();
        scratch.layers = LayerStack::default();
        Some(Self {
            base,
            source,
            source_rect: rect,
            scratch,
        })
    }

    /// The moved layer composited over the hidden backdrop over the destination
    /// rectangle, as a display image, its document origin relative to the drag
    /// delta, and that origin. The origin is `region - (dx, dy)` so the caller
    /// keeps drawing at `origin + delta`.
    pub(super) fn render(
        &mut self,
        dx: i32,
        dy: i32,
        gpu_compute: bool,
    ) -> Option<(QImage, i32, i32)> {
        let dest = PsdRect {
            top: self.source_rect.top + dy,
            left: self.source_rect.left + dx,
            bottom: self.source_rect.bottom + dy,
            right: self.source_rect.right + dx,
        };
        let canvas = PsdRect {
            top: 0,
            left: 0,
            bottom: self.scratch.height as i32,
            right: self.scratch.width as i32,
        };
        let region = dest.intersect(canvas)?;
        let mut source = self.source.clone();
        source.rect = dest;
        self.scratch.layers = LayerStack::from_layers(vec![self.base.clone(), source]);
        let (buffer, _) = pictura_render::composite(pictura_render::CompositeRequest::region(
            &self.scratch,
            region,
            gpu_compute,
        ));
        let image = buffer_to_image(&pictura_codec::buffer_to_srgb(&self.scratch, &buffer));
        Some((image, region.left - dx, region.top - dy))
    }
}

#[cfg(test)]
#[path = "blend_preview_tests.rs"]
mod tests;
