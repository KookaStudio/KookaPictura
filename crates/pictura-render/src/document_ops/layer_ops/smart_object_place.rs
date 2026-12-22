//! Place a decoded raster straight into an embedded smart object (#1722).
//!
//! `Convert to Smart Object` and Place share [`embedded_source_payload`]. Place
//! builds the raster layer only to author the payload and inserts a
//! channel-less layer, so no full-size raster proxy is appended and released.

use pictura_core::{
    BitDepth, Channel, ColorMode, Document, Layer, PsdRect, SmartObject, SmartObjectKind,
};

use super::paths::format_segments;

/// Serialize the embedded source of a smart object made from `source`: a
/// document of `source`'s size in `mode` and `depth` whose composite holds its
/// colour channels and, as a merged extra plane, its straight alpha, with
/// `copy` as its one layer at the origin. `None` when `write_psd` refuses.
pub(super) fn embedded_source_payload(
    mode: ColorMode,
    depth: BitDepth,
    source: &Layer,
    mut copy: Layer,
) -> Option<Vec<u8>> {
    let w = source.rect.width() as u32;
    let h = source.rect.height() as u32;
    let mut embedded = Document::new(w, h, mode, depth);
    let plane = w as usize * h as usize;
    for c in 0..mode.color_channels() as usize {
        if let Some(channel) = source.channels().iter().find(|ch| ch.id == c as i16) {
            let n = plane.min(channel.data.len());
            embedded
                .composite
                .edit_data(|data| {
                    data[c * plane..c * plane + n].copy_from_slice(&channel.data[..n]);
                })
                .expect("pixel edit preserves geometry");
        }
    }
    // The merged extra plane restores the source's straight alpha on read
    // (`with_merged_alpha`); without it a converted transparent raster
    // would render as an opaque rectangle.
    if let Some(alpha) = source.channels().iter().find(|channel| channel.id == -1) {
        if alpha.data.len() == plane {
            embedded.channels.push(Channel {
                id: 0,
                data: alpha.data.clone(),
            });
        }
    }
    copy.rect = PsdRect {
        top: 0,
        left: 0,
        bottom: h as i32,
        right: w as i32,
    };
    embedded.layers = pictura_core::LayerStack::from_layers(vec![copy]);
    pictura_codec::write_psd(&embedded).ok()
}

/// The embedded source Place gives packed RGBA8888 pixels in a `mode`/`depth`
/// document: what `Convert to Smart Object` would author from the same pixels
/// appended as a raster layer named `name`. `None` for a zero dimension, a
/// non-8-bit document (`write_psd` is 8-bit only), or a refused write. Needs no
/// document, so it runs on a worker.
pub fn raster_smart_object_payload(
    mode: ColorMode,
    depth: BitDepth,
    name: &str,
    width: u32,
    height: u32,
    rgba: &[u8],
) -> Option<Vec<u8>> {
    if depth != BitDepth::Eight {
        return None;
    }
    let layer = super::create::raster_layer_from_rgba(mode, name, width, height, rgba)?;
    embedded_source_payload(mode, depth, &layer, layer.clone())
}

/// Append a topmost channel-less embedded smart object of `width` × `height`
/// at the origin, named `name`, carrying `payload` from
/// [`raster_smart_object_payload`]. Returns the new layer's path, or `None`
/// for a zero dimension or a refused insert.
pub fn place_embedded_raster(
    doc: &mut Document,
    name: &str,
    width: u32,
    height: u32,
    payload: Vec<u8>,
) -> Option<String> {
    if width == 0 || height == 0 {
        return None;
    }
    let layer = pictura_codec::layer_from_parts(pictura_core::LayerParts {
        name: name.to_string(),
        rect: PsdRect {
            top: 0,
            left: 0,
            bottom: height as i32,
            right: width as i32,
        },
        smart_object: Some(
            {
                let mut so = SmartObject::default();
                so.kind = SmartObjectKind::Embedded;
                so.filename = format!("{name}.psd");
                so.filetype = *b"8BPB";
                so.creator = *b"8BIM";
                so
            }
            .with_payload(payload),
        ),
        ..Default::default()
    });
    let index = doc.layers.len();
    doc.layers.push(layer).ok()?;
    Some(format_segments(&[index]))
}
