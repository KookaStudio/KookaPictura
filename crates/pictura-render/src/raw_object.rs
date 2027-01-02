//! Smart Objects that embed a camera raw file (#1466).
//!
//! The payload is the raw file itself. Its marked Camera Raw smart filter
//! ([`pictura_codec::raw_develop_filter`]) holds the develop settings, which the
//! source decode reads; the filter chain skips that filter.
//!
//! ponytail: each source-cache miss decodes and demosaics the raw again, so a
//! develop larger than the cache budget repeats it per composite. A
//! spill-backed source is the upgrade path.

use pictura_codec::{
    decode_pictura_raw_settings, is_raw_develop_filter, is_raw_smart_object, raw_develop_filter,
    ImageBudget, RawSource,
};
use pictura_core::{
    BitDepth, ColorMode, Document, Layer, LayerParts, PicturaRawSettings, PixelBuffer, PsdRect,
    RawTools, SmartFilter, SmartObject, SmartObjectKind,
};

use crate::document_ops::{record_source_cmyk, resolve_path, resolve_path_mut};
use crate::raw_develop::{develop_pixels, developed_size, to8};

/// The filter holding the develop settings, whether or not it is enabled.
pub(crate) fn develop_filter(so: &SmartObject) -> Option<&SmartFilter> {
    so.smart_filters.iter().find(|f| is_raw_develop_filter(f))
}

/// Whether the develop filter's settings apply: it and the stack are shown.
pub(crate) fn develop_enabled(so: &SmartObject, filter: &SmartFilter) -> bool {
    so.smart_filters_enabled && filter.enabled
}

/// The settings the source develops with. A hidden filter keeps its crop and
/// rotation, which the layer's rectangle was sized for.
fn develop_settings(so: &SmartObject) -> PicturaRawSettings {
    let Some(filter) = develop_filter(so) else {
        return PicturaRawSettings::default();
    };
    let settings = decode_pictura_raw_settings(&filter.options);
    if develop_enabled(so, filter) {
        return settings;
    }
    PicturaRawSettings {
        tools: RawTools {
            flip_x: settings.tools.flip_x,
            flip_y: settings.tools.flip_y,
            rotation: settings.tools.rotation,
            crop: settings.tools.crop,
            ..Default::default()
        },
        ..Default::default()
    }
}

/// Whether `layer` is an imported raw Smart Object to show as its baked
/// pixels: its settings are not ones this engine develops with, so a redevelop
/// would lose them.
pub fn keeps_baked_pixels(layer: &Layer) -> bool {
    crate::channel_plane(layer, 0).is_some()
        && layer
            .smart_object()
            .is_some_and(|so| is_raw_smart_object(so) && develop_filter(so).is_none())
}

/// Decode and develop the embedded raw as straight-alpha planar RGBA.
pub(crate) fn develop_source(so: &SmartObject) -> Option<PixelBuffer> {
    develop_buffer(decode(so)?, &develop_settings(so)).ok()
}

fn decode(so: &SmartObject) -> Option<RawSource> {
    pictura_codec::decode_raw_source(so.payload()?, &ImageBudget::default()).ok()
}

fn develop_buffer(source: RawSource, settings: &PicturaRawSettings) -> Result<PixelBuffer, String> {
    let developed = develop_pixels(source.camera, &source.look, source.as_shot, settings)?;
    let plane = developed.width * developed.height;
    let size = |v: usize| u32::try_from(v).map_err(|_| "the raw image is too large".to_string());
    if plane == 0 || developed.rgb.len() != plane * 3 {
        return Err("the developed image is empty".to_string());
    }
    let mut data = vec![255u8; plane * 4];
    for (i, px) in developed.rgb.as_chunks::<3>().0.iter().enumerate() {
        for c in 0..3 {
            data[c * plane + i] = to8(px[c]);
        }
    }
    Ok(PixelBuffer {
        width: size(developed.width)?,
        height: size(developed.height)?,
        channels: 4,
        data: data.into(),
    })
}

/// A new 8-bit RGB document holding the raw file `bytes`, already decoded as
/// `source`, as one Smart Object layer developed with `settings`.
pub fn open_raw_smart_object(
    name: &str,
    filename: &str,
    bytes: Vec<u8>,
    source: RawSource,
    settings: &PicturaRawSettings,
) -> Result<Document, String> {
    // The filter codec rounds some controls: develop what it stores, so a
    // reopened file renders the same pixels.
    let filter = raw_develop_filter(settings);
    let pixels = develop_buffer(source, &decode_pictura_raw_settings(&filter.options))?;
    let mut object = SmartObject::default();
    object.kind = SmartObjectKind::Embedded;
    object.filename = filename.to_string();
    object.filetype = *b"    ";
    object.creator = *b"8BIM";
    object.smart_filters = vec![filter];
    let mut doc = Document::new(pixels.width, pixels.height, ColorMode::Rgb, BitDepth::Eight);
    let layer = pictura_codec::layer_from_parts(LayerParts {
        name: name.to_string(),
        rect: PsdRect {
            top: 0,
            left: 0,
            bottom: pixels.height as i32,
            right: pixels.width as i32,
        },
        opacity: 255,
        fill: 255,
        visible: true,
        smart_object: Some(object.with_payload(bytes)),
        ..Default::default()
    });
    doc.layers = pictura_core::LayerStack::from_layers(vec![layer]);
    warm(&doc, "0", pixels);
    Ok(doc)
}

fn warm(doc: &Document, path: &str, pixels: PixelBuffer) {
    if let Some(so) = resolve_path(doc, path).and_then(Layer::smart_object) {
        crate::layer_source::warm_raw_source(so, doc, pixels);
    }
}

/// Store `settings` as the develop settings of the raw Smart Object at `path`
/// and redevelop it, showing the smart filters again if the group was hidden.
/// `false`, without mutating, when the layer does not embed a raw file, keeps
/// its baked pixels, or does not decode.
pub(crate) fn edit_develop_settings(
    doc: &mut Document,
    path: &str,
    settings: &PicturaRawSettings,
) -> bool {
    if resolve_path(doc, path).is_some_and(keeps_baked_pixels) {
        return false;
    }
    redevelop(doc, path, |layer| {
        let filter = raw_develop_filter(settings);
        let stored = layer.smart_object().and_then(|so| {
            so.smart_filters
                .iter()
                .position(|f| f.filter_id == filter.filter_id)
        });
        let edited = match stored {
            // Replaced whole, not merged as an attach is, so a control that was
            // reset does not linger in a preserved descriptor.
            Some(index) => {
                pictura_codec::replace_smart_filter(layer, index, filter).is_ok()
                    && pictura_codec::set_smart_filter_enabled(layer, index, true).is_ok()
            }
            None => pictura_codec::attach_smart_filter(layer, filter, None).is_ok(),
        };
        edited && pictura_codec::set_smart_filters_enabled(layer, true).is_ok()
    })
}

/// Apply `edit`, which changes or removes the develop filter of the raw Smart
/// Object at `path`, then redevelop the source and fit the layer to its new
/// size, keeping the layer's scale and centre. Baked pixels are dropped.
pub(crate) fn redevelop(
    doc: &mut Document,
    path: &str,
    edit: impl FnOnce(&mut Layer) -> bool,
) -> bool {
    let Some(layer) = resolve_path(doc, path).filter(|layer| {
        !layer.is_group() && !layer.rect.is_empty() && layer.smart_object().is_some()
    }) else {
        return false;
    };
    let so = layer.smart_object().expect("filtered above");
    if !is_raw_smart_object(so) {
        return false;
    }
    let Some(source) = decode(so) else {
        return false;
    };
    let size = |settings: &PicturaRawSettings| {
        let (width, height) = developed_size(&source.look, &source.camera);
        crate::raw_geometry_size(width, height, &settings.tools)
    };
    let before = size(&develop_settings(so));
    let mut next = layer.clone();
    if !edit(&mut next) {
        return false;
    }
    let settings = match next.smart_object() {
        Some(so) => develop_settings(so),
        None => return false,
    };
    next.rect = refit(next.rect, before, size(&settings));
    let Ok(pixels) = develop_buffer(source, &settings) else {
        return false;
    };
    if !next.channels().is_empty() {
        next.channels_mut().clear();
    }
    *resolve_path_mut(doc, path).expect("resolved above") = next;
    record_source_cmyk(doc, &pixels);
    warm(doc, path, pixels);
    true
}

fn refit(rect: PsdRect, before: (usize, usize), after: (usize, usize)) -> PsdRect {
    let axis = |start: i32, end: i32, before: usize, after: usize| {
        if before == after {
            return (start, end);
        }
        let length = f64::from(end - start) * after as f64 / before.max(1) as f64;
        let centre = (f64::from(start) + f64::from(end)) / 2.0;
        let start = (centre - length / 2.0).round() as i32;
        (start, start + (length.round() as i32).max(1))
    };
    let (left, right) = axis(rect.left, rect.right, before.0, after.0);
    let (top, bottom) = axis(rect.top, rect.bottom, before.1, after.1);
    PsdRect {
        top,
        left,
        bottom,
        right,
    }
}

#[cfg(test)]
mod tests;
