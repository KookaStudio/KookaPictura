//! Pictura Raw document ops: the non-destructive smart-object apply and the
//! destructive raster apply, plus the dialog's preview.
//!
//! `apply_pictura_raw` renders a smart-object layer's embedded source into its
//! `rect`, filters it, writes the result back into the layer color channels (the
//! proxy), and attaches the settings so they round-trip on save.
//! `apply_pictura_raw_destructive` filters a plain raster layer's own color
//! channels in place, creating no smart object and retaining no settings.
//! `preview_pictura_raw` renders a downscaled copy of either for the dialog.
//! ponytail: group/nested smart objects are not recursed into.

use pictura_core::{
    layer_pixel_locked, Channel, ColorMode, Document, FilterMask, Layer, PicturaRawSettings,
    PixelBuffer, PsdRect, RawTools, SmartObjectKind,
};

use super::layer_ops::{resolve_path, resolve_path_mut};

/// Apply the Pictura Raw Basic controls to the smart-object layer at `path`.
///
/// Returns `false` without mutating for a missing path, a non-smart-object, a
/// group, an adjustment layer, a non-embedded object, an empty/undecodable
/// payload, or an unrenderable rect. On success the layer's color channels hold
/// the filtered source at the layer rect, alpha is preserved, and the settings
/// are attached to the camera-raw smart filter. An object that embeds a camera
/// raw file is redeveloped with the settings instead (#1466).
pub fn apply_pictura_raw(
    doc: &mut Document,
    path: &str,
    settings: &PicturaRawSettings,
    selection: Option<FilterMask>,
) -> bool {
    let embeds_raw = resolve_path(doc, path)
        .and_then(|layer| layer.smart_object())
        .is_some_and(pictura_codec::is_raw_smart_object);
    if embeds_raw {
        return crate::raw_object::edit_develop_settings(doc, path, settings);
    }
    apply_with_raw_geometry(doc, path, settings, selection, apply_smart_pixels)
}

fn apply_smart_pixels(
    doc: &mut Document,
    path: &str,
    settings: &PicturaRawSettings,
    selection: Option<FilterMask>,
) -> bool {
    let Some(layer) = resolve_path(doc, path) else {
        return false;
    };
    if layer.is_group() || layer.has_adjustment_content() {
        return false;
    }
    let Some(so) = layer.smart_object() else {
        return false;
    };
    if so.kind != SmartObjectKind::Embedded {
        return false;
    }
    let rect = layer.rect;
    if rect.width() <= 0 || rect.height() <= 0 {
        return false;
    }
    let Some(src) = crate::composite::render_smart_source(so, doc, rect, rect) else {
        return false;
    };
    let Ok(filtered) = pictura_adjust::render_pictura_raw(&src, settings) else {
        return false;
    };
    let color_channels = doc.mode.color_channels() as usize;

    let layer = resolve_path_mut(doc, path).expect("resolved above");
    if pictura_codec::attach_pictura_raw_filter(layer, settings, selection).is_err() {
        return false;
    }
    write_proxy(layer, &filtered, color_channels);
    true
}

fn apply_with_raw_geometry(
    doc: &mut Document,
    path: &str,
    settings: &PicturaRawSettings,
    selection: Option<FilterMask>,
    apply_pixels: impl FnOnce(&mut Document, &str, &PicturaRawSettings, Option<FilterMask>) -> bool,
) -> bool {
    let tools = &settings.tools;
    if !tools.has_geometry() {
        return apply_pixels(doc, path, settings, selection);
    }
    let Some(before) = resolve_path(doc, path).map(|layer| layer.rect) else {
        return false;
    };
    let mut next = doc.clone();
    if before.is_empty() || !apply_pictura_raw_geometry(&mut next, tools) {
        return false;
    }
    let Some(after) = resolve_path(&next, path).map(|layer| layer.rect) else {
        return false;
    };
    if after.is_empty() {
        return false;
    }
    let mut pixel_settings = settings.clone();
    pixel_settings.tools.clear_geometry();
    if let Some(crop) = &tools.crop {
        reframe_local_edits(&mut pixel_settings.tools, tools, crop, before, after);
    }
    let selection = if let Some(mask) = selection {
        let Some(mask) = reframe_selection(doc, tools, mask) else {
            return false;
        };
        Some(mask)
    } else {
        None
    };
    if !apply_pixels(&mut next, path, &pixel_settings, selection) {
        return false;
    }
    *doc = next;
    true
}

/// Use the same rect offsets and sampling as a document layer mask. The
/// scratch document contains only the coverage plane.
fn reframe_selection(doc: &Document, tools: &RawTools, mask: FilterMask) -> Option<FilterMask> {
    let mut carrier = Layer::default();
    carrier.mask = Some(pictura_core::LayerMask {
        rect: mask.rect,
        data: Some(mask.data),
        default_color: 0,
        disabled: false,
        flags: 0,
        extra: Default::default(),
        density: 255,
        feather_bits: 0,
    });
    let mut frame = Document {
        width: doc.width,
        height: doc.height,
        layers: pictura_core::LayerStack::from_layers(vec![carrier]),
        ..Default::default()
    };
    if !apply_pictura_raw_geometry(&mut frame, tools) {
        return None;
    }
    let mask = frame.layers.pop()?.mask?;
    Some(FilterMask {
        rect: mask.rect,
        data: mask.data?,
    })
}

// Cropping shifts layers while retaining their off-canvas pixels. Expand the
// crop-relative gestures back into the complete transformed layer.
fn reframe_local_edits(
    pixels: &mut RawTools,
    tools: &RawTools,
    crop: &pictura_core::RawCrop,
    before: PsdRect,
    after: PsdRect,
) {
    let (src_w, src_h) = (before.width() as usize, before.height() as usize);
    let straighten = RawTools {
        rotation: tools.rotation,
        crop: Some(pictura_core::RawCrop {
            x: 0.0,
            y: 0.0,
            width: 1.0,
            height: 1.0,
            angle_deg: crop.angle_deg,
        }),
        ..Default::default()
    };
    let (frame_w, frame_h) = pictura_adjust::raw_geometry_size(src_w, src_h, &straighten);
    let (crop_w, crop_h) = pictura_adjust::raw_geometry_size(src_w, src_h, tools);
    let (layer_w, layer_h) = (after.width() as usize, after.height() as usize);
    let crop_start = |offset: f64, frame: usize, layer: usize| {
        let start = (offset.clamp(0.0, 1.0) * frame as f64).round() as usize;
        layer.saturating_sub(frame) / 2 + start.min(frame - 1)
    };
    let left = crop_start(crop.x, frame_w, layer_w);
    let top = crop_start(crop.y, frame_h, layer_h);
    let normalized = |v: f64, start: usize, span: usize, full: usize| {
        (start as f64 + v * (span - 1) as f64) / (full - 1).max(1) as f64
    };
    let radius_scale = crop_w.min(crop_h) as f64 / layer_w.min(layer_h) as f64;
    for spot in &mut pixels.spots {
        spot.x = normalized(spot.x, left, crop_w, layer_w);
        spot.y = normalized(spot.y, top, crop_h, layer_h);
        spot.radius *= radius_scale;
        if spot.source_x >= 0.0 && spot.source_y >= 0.0 {
            spot.source_x = normalized(spot.source_x, left, crop_w, layer_w);
            spot.source_y = normalized(spot.source_y, top, crop_h, layer_h);
        }
        for [x, y] in &mut spot.path {
            *x = normalized(*x, left, crop_w, layer_w);
            *y = normalized(*y, top, crop_h, layer_h);
        }
    }
    for eye in &mut pixels.red_eyes {
        eye.x = (left as f64 + eye.x * crop_w as f64) / layer_w as f64;
        eye.y = (top as f64 + eye.y * crop_h as f64) / layer_h as f64;
        eye.width *= crop_w as f64 / layer_w as f64;
        eye.height *= crop_h as f64 / layer_h as f64;
    }
    for local in &mut pixels.locals {
        for [x, y] in &mut local.points {
            *x = normalized(*x, left, crop_w, layer_w);
            *y = normalized(*y, top, crop_h, layer_h);
        }
        local.radius *= radius_scale;
        for stroke in &mut local.strokes {
            stroke.radius *= radius_scale;
            for [x, y] in &mut stroke.points {
                *x = normalized(*x, left, crop_w, layer_w);
                *y = normalized(*y, top, crop_h, layer_h);
            }
        }
    }
}

/// Apply the tool state's rotate/crop/straighten geometry to the whole
/// document, matching the pixel transform used by the dialog previews.
/// Returns whether the document changed.
pub fn apply_pictura_raw_geometry(doc: &mut Document, tools: &RawTools) -> bool {
    if !tools.has_geometry() {
        return false;
    }
    let turns = tools.rotation.unwrap_or(0).rem_euclid(4) as u8;
    if turns != 0 && super::rotate_document(doc, turns).is_err() {
        return false;
    }
    if (tools.flip_x && super::flip_document(doc, true).is_err())
        || (tools.flip_y && super::flip_document(doc, false).is_err())
    {
        return false;
    }

    if let Some(crop) = &tools.crop {
        if crop.angle_deg.abs() > 1e-6 && crop.angle_deg.abs() < 89.0 {
            let w = doc.width;
            let h = doc.height;
            let rad = crop.angle_deg.to_radians();
            let (sin, cos) = (rad.sin().abs(), rad.cos().abs());
            let scale = (w as f64 / (w as f64 * cos + h as f64 * sin))
                .min(h as f64 / (w as f64 * sin + h as f64 * cos));
            let ow = ((w as f64 * scale).round() as u32).max(1);
            let oh = ((h as f64 * scale).round() as u32).max(1);
            if !super::rotate_document_in_with(
                doc,
                crop.angle_deg,
                (w as f64 / 2.0, h as f64 / 2.0),
                super::Interpolation::Bicubic,
            ) {
                return false;
            }
            let x = (doc.width as i32 - ow as i32) / 2;
            let y = (doc.height as i32 - oh as i32) / 2;
            if !super::crop_document(doc, x, y, ow, oh) {
                return false;
            }
        }
        let w = doc.width as f64;
        let h = doc.height as f64;
        let x0 = (crop.x.clamp(0.0, 1.0) * w)
            .round()
            .clamp(0.0, (doc.width.saturating_sub(1)) as f64) as i32;
        let y0 = (crop.y.clamp(0.0, 1.0) * h)
            .round()
            .clamp(0.0, (doc.height.saturating_sub(1)) as f64) as i32;
        let cw = (crop.width.clamp(0.01, 1.0) * w)
            .round()
            .clamp(1.0, (doc.width as i32 - x0) as f64) as u32;
        let ch = (crop.height.clamp(0.01, 1.0) * h)
            .round()
            .clamp(1.0, (doc.height as i32 - y0) as f64) as u32;
        return super::crop_document(doc, x0, y0, cw, ch);
    }
    true
}

/// Whether [`apply_pictura_raw_destructive`] will accept `path`: an RGB or
/// Grayscale document, a raster leaf layer (not a group, adjustment, smart
/// object, or pixel-locked layer), a positive rect, and color channels long
/// enough to filter. Cheap enough for menu-enablement checks and shared with the
/// op so the two never drift.
pub fn can_apply_pictura_raw_destructive(doc: &Document, path: &str) -> bool {
    if !matches!(
        super::document_color_mode(doc),
        ColorMode::Rgb | ColorMode::Grayscale
    ) {
        return false;
    }
    let Some(layer) = resolve_path(doc, path) else {
        return false;
    };
    if layer.is_group()
        || layer.has_adjustment_content()
        || layer.smart_object().is_some()
        || layer_pixel_locked(layer)
        || layer.rect.width() <= 0
        || layer.rect.height() <= 0
    {
        return false;
    }
    has_color_channels(layer, doc.mode.color_channels() as usize)
}

/// Whether `layer` carries the color planes the destructive op reads, each at
/// least `rect`-sized: channel 0 only for Grayscale, channels 0/1/2 for RGB.
fn has_color_channels(layer: &Layer, color_channels: usize) -> bool {
    let plane = layer.rect.width() as usize * layer.rect.height() as usize;
    let ok = |id: i16| {
        layer
            .channels()
            .iter()
            .find(|c| c.id == id)
            .is_some_and(|c| c.data.len() >= plane)
    };
    if color_channels <= 1 {
        ok(0)
    } else {
        ok(0) && ok(1) && ok(2)
    }
}

/// Apply the Pictura Raw pipeline destructively to the layer's own pixels at
/// `path`.
///
/// Returns `false` without mutating unless [`can_apply_pictura_raw_destructive`]
/// accepts `path`. On success the layer's color channels hold the filtered pixels
/// over the layer rect, while its alpha, channel set, rect and Background
/// identity are preserved during filtering. A geometry edit also transforms the
/// document. The operation retains no settings and creates no smart object.
///
/// The engine always edits the 8-bit working planes; a 16/32-bit document
/// re-widens them on save (`codec/write.rs` `native_plane`), so no retained-store
/// bookkeeping is needed here. ponytail: groups/nested layers are not recursed.
pub fn apply_pictura_raw_destructive(
    doc: &mut Document,
    path: &str,
    settings: &PicturaRawSettings,
) -> bool {
    if !can_apply_pictura_raw_destructive(doc, path) {
        return false;
    }
    apply_with_raw_geometry(doc, path, settings, None, |doc, path, settings, _| {
        apply_raster_pixels(doc, path, settings)
    })
}

fn apply_raster_pixels(doc: &mut Document, path: &str, settings: &PicturaRawSettings) -> bool {
    let color_channels = doc.mode.color_channels() as usize;
    let layer = resolve_path(doc, path).expect("eligibility checked above");
    let Some(src) = raster_source(layer, color_channels) else {
        return false;
    };
    let Ok(filtered) = pictura_adjust::render_pictura_raw(&src, settings) else {
        return false;
    };
    let layer = resolve_path_mut(doc, path).expect("resolved above");
    write_color_channels(layer, &filtered, color_channels);
    true
}

/// The layer's own color channels over its rect as a 3-channel RGB buffer, for
/// the destructive apply. A Grayscale layer replicates channel 0 into RGB.
/// `None` when a needed channel is missing or shorter than the layer rect.
fn raster_source(layer: &Layer, color_channels: usize) -> Option<PixelBuffer> {
    let w = layer.rect.width() as usize;
    let h = layer.rect.height() as usize;
    let plane = w.checked_mul(h)?;
    let read = |id: i16| -> Option<&[u8]> {
        layer
            .channels()
            .iter()
            .find(|c| c.id == id)
            .map(|c| c.data.as_slice())
    };
    let red = read(0).filter(|d| d.len() >= plane)?;
    let mut data = vec![0u8; plane * 3];
    if color_channels <= 1 {
        data[..plane].copy_from_slice(&red[..plane]);
        data[plane..plane * 2].copy_from_slice(&red[..plane]);
        data[plane * 2..plane * 3].copy_from_slice(&red[..plane]);
    } else {
        let green = read(1).filter(|d| d.len() >= plane)?;
        let blue = read(2).filter(|d| d.len() >= plane)?;
        data[..plane].copy_from_slice(&red[..plane]);
        data[plane..plane * 2].copy_from_slice(&green[..plane]);
        data[plane * 2..plane * 3].copy_from_slice(&blue[..plane]);
    }
    Some(PixelBuffer {
        width: w as u32,
        height: h as u32,
        channels: 3,
        data: data.into(),
    })
}

/// Overwrite the layer's color channels from `src` (a 3-channel buffer over the
/// layer rect), leaving alpha and every other channel untouched. A Grayscale
/// layer takes only plane 0.
fn write_color_channels(layer: &mut Layer, src: &PixelBuffer, color_channels: usize) {
    let plane = src.width as usize * src.height as usize;
    let planes: i16 = if color_channels <= 1 { 1 } else { 3 };
    for id in 0..planes {
        let Some(channel) = layer.channels_mut().iter_mut().find(|c| c.id == id) else {
            continue;
        };
        let n = plane.min(channel.data.len());
        channel.data[..n].copy_from_slice(&src.data[id as usize * plane..id as usize * plane + n]);
    }
}

/// Replace the layer's color channels from `src`, keeping an existing alpha
/// channel or materializing the rendered one.
pub(super) fn write_proxy(layer: &mut Layer, src: &PixelBuffer, color_channels: usize) {
    let plane = src.width as usize * src.height as usize;
    let existing_alpha = layer
        .channels()
        .iter()
        .find(|c| c.id == -1)
        .map(|c| c.data.to_vec());
    let mut channels: Vec<Channel> = (0..color_channels)
        .map(|c| Channel {
            id: c as i16,
            data: src.data[c * plane..(c + 1) * plane].to_vec().into(),
        })
        .collect();
    let alpha = existing_alpha
        .unwrap_or_else(|| {
            if src.channels >= 4 {
                src.data[3 * plane..4 * plane].to_vec()
            } else {
                vec![255; plane]
            }
        })
        .into();
    channels.push(Channel {
        id: -1,
        data: alpha,
    });
    layer.set_channels(channels);
}

/// Render a downscaled preview of the layer at `path` with `settings` applied,
/// without mutating the document. `max_dim` caps the long side (clamped to at
/// least 1). Returns `None` for a missing/ineligible target or an unrenderable
/// rect. The source is rendered/scaled straight to the preview size, so the cost
/// does not grow with the full layer. The layer is never converted, so this is a
/// pure read.
/// ponytail: channel bytes are treated as 8-bit; a 16-bit document previews as
/// truncated, matching the apply path's ceiling.
pub fn preview_pictura_raw(
    doc: &Document,
    path: &str,
    settings: &PicturaRawSettings,
    max_dim: i32,
) -> Option<PixelBuffer> {
    let layer = resolve_path(doc, path)?;
    if layer.is_group() || layer.has_adjustment_content() {
        return None;
    }
    let rect = layer.rect;
    if rect.width() <= 0 || rect.height() <= 0 {
        return None;
    }
    let (pw, ph) = raw_layer_preview_size(
        rect.width() as u32,
        rect.height() as u32,
        max_dim.max(1) as u32,
    );

    preview_layer_window(
        doc,
        layer,
        settings,
        (pw, ph),
        PsdRect {
            left: 0,
            top: 0,
            right: pw as i32,
            bottom: ph as i32,
        },
    )
}

fn preview_layer_window(
    doc: &Document,
    layer: &Layer,
    settings: &PicturaRawSettings,
    size: (u32, u32),
    rect: PsdRect,
) -> Option<PixelBuffer> {
    let src = match layer
        .smart_object()
        .filter(|so| so.kind == SmartObjectKind::Embedded)
    {
        Some(so) => {
            let preview = PsdRect {
                left: 0,
                top: 0,
                right: size.0 as i32,
                bottom: size.1 as i32,
            };
            crate::composite::render_smart_source(so, doc, preview, rect)?
        }
        None => raster_preview_buffer(doc, layer, size, rect)?,
    };
    pictura_adjust::render_pictura_raw(&src, settings).ok()
}

/// The long side of a `max_dim`-capped copy of a `w`x`h` image.
pub fn raw_layer_preview_size(w: u32, h: u32, max_dim: u32) -> (u32, u32) {
    let (w, h) = (w.max(1), h.max(1));
    if w <= max_dim && h <= max_dim {
        return (w, h);
    }
    let scale = max_dim as f64 / w.max(h) as f64;
    (
        ((w as f64 * scale).round() as u32).max(1),
        ((h as f64 * scale).round() as u32).max(1),
    )
}

/// The layer's raster channels sampled into a `pw`x`ph` RGBA buffer (grayscale
/// replicated to RGB, alpha kept when present), for a not-yet-smart pixel layer.
fn raster_preview_buffer(
    doc: &Document,
    layer: &Layer,
    (level_w, level_h): (u32, u32),
    rect: PsdRect,
) -> Option<PixelBuffer> {
    let (pw, ph) = (rect.width() as u32, rect.height() as u32);
    let w = layer.rect.width().max(0) as usize;
    let h = layer.rect.height().max(0) as usize;
    let color = doc.mode.color_channels() as usize;
    let read = |id: i16| -> Option<&pictura_core::Plane<u8>> {
        layer
            .channels()
            .iter()
            .find(|c| c.id == id)
            .map(|c| &c.data)
    };
    let (red, green, blue) = (read(0), read(1), read(2));
    let alpha = read(-1);
    let plane = pw as usize * ph as usize;
    let mut data = vec![0u8; plane * 4];
    let token = pictura_core::job::current();
    for y in 0..ph as usize {
        if token.as_ref().is_some_and(|job| job.cancelled()) {
            return None;
        }
        let sy = ((y + rect.top as usize) * h / level_h as usize).min(h.saturating_sub(1));
        for x in 0..pw as usize {
            let sx = ((x + rect.left as usize) * w / level_w as usize).min(w.saturating_sub(1));
            let si = sy * w + sx;
            let di = y * pw as usize + x;
            let (r, g, b) = if color == 1 {
                let v = red.and_then(|d| d.sample(si)).unwrap_or(0);
                (v, v, v)
            } else {
                (
                    red.and_then(|d| d.sample(si)).unwrap_or(0),
                    green.and_then(|d| d.sample(si)).unwrap_or(0),
                    blue.and_then(|d| d.sample(si)).unwrap_or(0),
                )
            };
            data[di] = r;
            data[plane + di] = g;
            data[2 * plane + di] = b;
            data[3 * plane + di] = alpha.and_then(|d| d.sample(si)).unwrap_or(255);
        }
    }
    Some(PixelBuffer {
        width: pw,
        height: ph,
        channels: 4,
        data: data.into(),
    })
}

/// Sample a layer using full-level coordinates. Raster channels read in place
/// and embedded objects reuse the renderer's decoded source.
pub fn preview_raw_layer_region(
    doc: &Document,
    path: &str,
    settings: &PicturaRawSettings,
    size: (u32, u32),
    rect: PsdRect,
) -> Option<PixelBuffer> {
    let layer = resolve_path(doc, path)?;
    if layer.is_group()
        || layer.has_adjustment_content()
        || layer.rect.is_empty()
        || size.0 > layer.rect.width() as u32
        || size.1 > layer.rect.height() as u32
        || rect.is_empty()
        || rect.clip_to(size.0, size.1) != Some(rect)
        || rect.width().max(rect.height()) > 4096
    {
        return None;
    }
    preview_layer_window(doc, layer, settings, size, rect)
}

#[cfg(test)]
mod geometry_tests;

#[cfg(test)]
mod tests {
    use super::*;
    use pictura_core::{
        AdjustmentData, BitDepth, ColorMode, CrsSettings, LockFlags, PsdRect, Samples, SmartObject,
        SourceChannels,
    };

    pub(super) fn rgb_settings() -> PicturaRawSettings {
        PicturaRawSettings {
            basic: CrsSettings {
                exposure: Some(1.5),
                ..Default::default()
            },
            ..Default::default()
        }
    }

    pub(super) fn raster_layer(alpha: Option<u8>) -> Layer {
        let mut layer = pictura_codec::layer_from_parts(pictura_core::LayerParts {
            name: "Layer".to_string(),
            rect: PsdRect {
                top: 0,
                left: 0,
                bottom: 2,
                right: 2,
            },
            ..Default::default()
        });
        for id in 0..3i16 {
            layer.channels_mut().push(Channel {
                id,
                data: vec![128u8; 4].into(),
            });
        }
        if let Some(a) = alpha {
            layer.channels_mut().push(Channel {
                id: -1,
                data: vec![a; 4].into(),
            });
        }
        layer
    }

    fn preview_alpha(alpha: Option<u8>) -> (u8, u8) {
        let mut doc = Document::new(2, 2, ColorMode::Rgb, BitDepth::Eight);
        doc.layers = pictura_core::LayerStack::from_layers(vec![raster_layer(alpha)]);
        let buffer = preview_pictura_raw(&doc, "0", &PicturaRawSettings::default(), 16).unwrap();
        assert_eq!(buffer.channels, 4);
        (buffer.data[0], buffer.data[3 * 4])
    }

    #[test]
    fn raster_preview_keeps_the_layer_alpha() {
        assert_eq!(preview_alpha(Some(64)), (128, 64));
    }

    #[test]
    fn raster_preview_is_opaque_without_an_alpha_channel() {
        assert_eq!(preview_alpha(None), (128, 255));
    }

    #[test]
    fn preview_is_capped_at_max_dim() {
        let mut layer = raster_layer(None);
        layer.rect = PsdRect {
            top: 0,
            left: 0,
            bottom: 40,
            right: 80,
        };
        layer.set_channels(
            (0..3)
                .map(|id| Channel {
                    id,
                    data: vec![10u8; 80 * 40].into(),
                })
                .collect(),
        );
        let mut doc = Document::new(80, 40, ColorMode::Rgb, BitDepth::Eight);
        doc.layers = pictura_core::LayerStack::from_layers(vec![layer]);
        let buffer = preview_pictura_raw(&doc, "0", &PicturaRawSettings::default(), 16).unwrap();
        assert_eq!((buffer.width, buffer.height), (16, 8));
    }

    fn destructive_doc(alpha: Option<u8>) -> Document {
        let mut doc = Document::new(2, 2, ColorMode::Rgb, BitDepth::Eight);
        doc.layers = pictura_core::LayerStack::from_layers(vec![raster_layer(alpha)]);
        doc
    }

    pub(super) fn channel_of(doc: &Document, id: i16) -> Vec<u8> {
        doc.layers[0]
            .channels()
            .iter()
            .find(|c| c.id == id)
            .map(|c| c.data.to_vec())
            .unwrap_or_default()
    }

    #[test]
    fn destructive_apply_changes_pixels_without_a_smart_object() {
        let mut doc = destructive_doc(Some(200));
        let before = channel_of(&doc, 0);
        assert!(apply_pictura_raw_destructive(
            &mut doc,
            "0",
            &rgb_settings()
        ));
        assert_ne!(channel_of(&doc, 0), before, "pixels change");
        assert!(doc.layers[0].smart_object().is_none(), "no smart object");
        assert_eq!(channel_of(&doc, -1), vec![200u8; 4], "alpha preserved");
    }

    #[test]
    fn destructive_apply_refuses_ineligible_targets() {
        let settings = rgb_settings();

        let mut missing = destructive_doc(None);
        assert!(!apply_pictura_raw_destructive(&mut missing, "9", &settings));

        let mut group = Document::new(2, 2, ColorMode::Rgb, BitDepth::Eight);
        group.layers =
            pictura_core::LayerStack::from_layers(vec![pictura_codec::layer_from_parts(
                pictura_core::LayerParts {
                    name: "g".into(),
                    rect: PsdRect {
                        top: 0,
                        left: 0,
                        bottom: 2,
                        right: 2,
                    },
                    is_group: true,
                    ..Default::default()
                },
            )]);
        assert!(!apply_pictura_raw_destructive(&mut group, "0", &settings));

        let mut smart = destructive_doc(None);
        pictura_codec::edit_layer(smart.layers[0].as_mut(), |parts| {
            parts.smart_object = Some({
                let mut so = SmartObject::default();
                so.kind = SmartObjectKind::Embedded;
                so
            })
        });
        assert!(!apply_pictura_raw_destructive(&mut smart, "0", &settings));

        let mut locked = destructive_doc(None);
        locked.layers[0].lock = LockFlags::default().with(LockFlags::PIXELS, true);
        assert!(!apply_pictura_raw_destructive(&mut locked, "0", &settings));

        let mut cmyk = Document::new(2, 2, ColorMode::Cmyk, BitDepth::Eight);
        cmyk.layers = pictura_core::LayerStack::from_layers(vec![raster_layer(None)]);
        assert!(!apply_pictura_raw_destructive(&mut cmyk, "0", &settings));

        let mut adjustment = destructive_doc(None);
        pictura_codec::edit_layer(adjustment.layers[0].as_mut(), |parts| {
            parts.adjustment = Some(AdjustmentData {
                key: *b"adj?",
                data: Vec::new().into(),
            })
        });
        assert!(!apply_pictura_raw_destructive(
            &mut adjustment,
            "0",
            &settings
        ));

        // The shared eligibility check is false for a channel-less layer and for
        // a layer whose color plane is shorter than its rect, matching the op.
        let mut empty = destructive_doc(None);
        empty.layers[0].channels_mut().clear();
        assert!(!can_apply_pictura_raw_destructive(&empty, "0"));
        assert!(!apply_pictura_raw_destructive(&mut empty, "0", &settings));

        let mut short = destructive_doc(None);
        short.layers[0].channels_mut().retain(|c| c.id != 0);
        assert!(!can_apply_pictura_raw_destructive(&short, "0"));
    }

    #[test]
    fn destructive_apply_keeps_background_identity() {
        let mut doc = destructive_doc(None);
        doc.layers[0].background = true;
        assert!(apply_pictura_raw_destructive(
            &mut doc,
            "0",
            &rgb_settings()
        ));
        assert!(doc.layers[0].background, "still the Background");
        assert!(
            doc.layers[0].channels().iter().all(|c| c.id != -1),
            "no alpha added"
        );
    }

    #[test]
    fn destructive_apply_handles_grayscale() {
        let mut doc = Document::new(2, 2, ColorMode::Grayscale, BitDepth::Eight);
        doc.layers = pictura_core::LayerStack::from_layers(vec![pictura_codec::layer_from_parts(
            pictura_core::LayerParts {
                name: "L".into(),
                rect: PsdRect {
                    top: 0,
                    left: 0,
                    bottom: 2,
                    right: 2,
                },
                channels: vec![Channel {
                    id: 0,
                    data: vec![128u8; 4].into(),
                }],
                ..Default::default()
            },
        )]);
        assert!(apply_pictura_raw_destructive(
            &mut doc,
            "0",
            &rgb_settings()
        ));
        assert_ne!(channel_of(&doc, 0), vec![128u8; 4]);
        assert_eq!(
            doc.layers[0]
                .channels()
                .iter()
                .filter(|c| c.id >= 0)
                .count(),
            1,
            "no color channels added"
        );
    }

    #[test]
    fn destructive_apply_survives_a_16_bit_save() {
        let mut layer = raster_layer(Some(255));
        let rect = layer.rect;
        let native = Samples::widen_from_u8(&[128u8; 4], BitDepth::Sixteen);
        layer.source_channels = Some(SourceChannels::new(
            BitDepth::Sixteen,
            rect,
            (0..3).map(|id| (id as i16, native.clone())).collect(),
        ));
        let mut doc = Document::new(2, 2, ColorMode::Rgb, BitDepth::Eight);
        doc.source
            .set_native(Some(BitDepth::Sixteen), doc.source.planes().clone())
            .expect("valid source depth");
        doc.layers = pictura_core::LayerStack::from_layers(vec![layer]);

        assert!(apply_pictura_raw_destructive(
            &mut doc,
            "0",
            &rgb_settings()
        ));
        let edited = channel_of(&doc, 0);
        assert_ne!(edited, vec![128u8; 4]);

        let back = pictura_codec::read_psd(&pictura_codec::write_psd(&doc).expect("writes"))
            .expect("re-reads");
        assert_eq!(
            channel_of(&back, 0),
            edited,
            "the save re-widens the edited plane, not the stale native"
        );
    }

    #[test]
    fn geometry_transform_rotates_and_crops_document() {
        let mut doc = Document::new(4, 2, ColorMode::Rgb, BitDepth::Eight);
        doc.layers = pictura_core::LayerStack::from_layers(vec![raster_layer(None)]);
        let mut tools = RawTools {
            rotation: Some(1),
            ..Default::default()
        };
        assert!(apply_pictura_raw_geometry(&mut doc, &tools));
        assert_eq!((doc.width, doc.height), (2, 4));
        tools.rotation = None;
        tools.crop = Some(pictura_core::RawCrop {
            x: 0.0,
            y: 0.0,
            width: 0.5,
            height: 0.5,
            angle_deg: 0.0,
        });
        assert!(apply_pictura_raw_geometry(&mut doc, &tools));
        assert_eq!((doc.width, doc.height), (1, 2));
    }
}
