//! Copy layers between documents of different color modes or bit depths: the
//! copied nodes are converted in a scratch document by the `Image > Mode`
//! conversions, so a copy converts exactly as the layer would in place
//! (`color/image-mode-conversion`, "Layers copied between documents are
//! converted"). Also builds the one-layer source a Move-tool drag of selected
//! pixels carries into another document.

use std::borrow::Cow;

use pictura_adjust::ExposureGamma;
use pictura_codec::{ConversionOptions, Profile};
use pictura_core::layer_bounds::shrink_layer_to;
use pictura_core::{
    BitDepth, BlendMode, Channel, ColorMode, Coverage, Document, Layer, LayerParts, LayerStack,
    PsdRect, Samples,
};
use pictura_ops::OpsError;

use super::move_content::{content_rect, trim_to_content};
use super::paths::resolve_path;
use crate::document_ops::{
    convert_bit_depth, convert_depth_exposure_gamma, convert_mode_with_profiles,
    document_bit_depth, document_color_mode,
};

/// Nodes ready to copy into a destination: the document to read them from and
/// one path per requested path, in the same order. Several requested paths can
/// map to one path when a 32-bit tone map merged them.
#[derive(Debug)]
pub struct TransferSource<'a> {
    pub doc: Cow<'a, Document>,
    pub paths: Vec<String>,
}

/// Whether a copy from `src` into `dst` is refused because `dst` is in a mode
/// that holds no ordinary layer stack (Bitmap, Indexed, Duotone, Multichannel)
/// and the two modes differ. `Some(mode)` names the destination mode.
pub fn transfer_refusal(src: &Document, dst: &Document) -> Option<ColorMode> {
    let to = document_color_mode(dst);
    let layered = matches!(
        to,
        ColorMode::Grayscale | ColorMode::Rgb | ColorMode::Cmyk | ColorMode::Lab
    );
    (!layered && to != document_color_mode(src)).then_some(to)
}

/// `src`'s nodes at `paths` in `dst`'s color mode and bit depth. Borrows `src`
/// unchanged when both already match. Otherwise clones the nodes into a
/// scratch document (`src` with only them, at the root, in the order given:
/// `paths` topmost first, as the Layers panel lists them) and converts it:
/// a 32-bit source going lower is tone-mapped first (Exposure & Gamma, neutral,
/// which flattens), then the mode (a Bitmap through Grayscale, an unjoined pair
/// through RGB), then the remaining depth. `Err` for an unknown path, a
/// [`transfer_refusal`], or a conversion the engine refuses; `src` never changes.
//
// ponytail: CS6 keeps several 32-bit layers apart when it lowers their depth;
// the only 32 -> 16/8 conversion here flattens, so they merge into one layer.
pub fn conform_for_transfer<'a>(
    src: &'a Document,
    paths: &[String],
    dst: &Document,
    working_cmyk: Option<&Profile>,
    options: ConversionOptions,
) -> Result<TransferSource<'a>, OpsError> {
    if paths.iter().any(|path| resolve_path(src, path).is_none()) {
        return Err(OpsError::InvalidParams("unknown layer path".into()));
    }
    if let Some(mode) = transfer_refusal(src, dst) {
        return Err(OpsError::Unsupported(format!(
            "a {mode:?} document holds no layers of another mode"
        )));
    }
    let (mode, depth) = (document_color_mode(dst), document_bit_depth(dst));
    if document_color_mode(src) == mode && document_bit_depth(src) == depth {
        return Ok(TransferSource {
            doc: Cow::Borrowed(src),
            paths: paths.to_vec(),
        });
    }
    let nodes = paths
        .iter()
        .rev()
        .filter_map(|path| resolve_path(src, path).cloned())
        .collect();
    let mut scratch = scratch_with(src, nodes);
    convert_scratch(&mut scratch, mode, depth, working_cmyk, options)?;
    let count = scratch.layers.len();
    let paths = (0..paths.len())
        .map(|i| count.saturating_sub(1 + i).to_string())
        .collect();
    Ok(TransferSource {
        doc: Cow::Owned(scratch),
        paths,
    })
}

/// The pixels `coverage` selects on the layer at `path` of `src`, as a scratch
/// document in `src`'s mode and depth holding one plain layer at `"0"`,
/// trimmed to those pixels. Every channel the layer keeps is cropped, its
/// native-depth or source-mode store with them (so a CMYK layer keeps its ink
/// planes and a 16-bit one its precision), and the selection coverage and the
/// layer mask are folded into its transparency. `None` for an unknown path, a
/// group or other channel-less layer, or a selection over no visible pixel.
//
// ponytail: a vector mask is not folded in, so pixels it hides cross visible.
pub fn selection_transfer_source(
    src: &Document,
    path: &str,
    coverage: &Coverage,
) -> Option<Document> {
    let layer = resolve_path(src, path)?;
    if layer.is_group()
        || layer.has_adjustment_content()
        || !layer.channels().iter().any(|c| c.id == 0)
    {
        return None;
    }
    let canvas = PsdRect {
        left: 0,
        top: 0,
        right: src.width as i32,
        bottom: src.height as i32,
    };
    let bounds = layer
        .rect
        .intersect(canvas)?
        .intersect(coverage.covered_bounds(canvas)?)?;
    let mut cropped = layer.clone();
    shrink_layer_to(&mut cropped, bounds);
    let keep: Vec<u8> = (bounds.top..bounds.bottom)
        .flat_map(|y| (bounds.left..bounds.right).map(move |x| (x, y)))
        .map(|(x, y)| {
            let mask = layer
                .mask
                .as_ref()
                .map_or(255, |mask| crate::composite::mask_value(mask, x, y));
            scale(coverage.sample(x, y), mask)
        })
        .collect();
    let mut channels: Vec<Channel> = cropped
        .channels()
        .iter()
        .filter(|c| c.id >= -1)
        .cloned()
        .collect();
    if !channels.iter().any(|c| c.id == -1) {
        channels.push(Channel {
            id: -1,
            data: vec![255u8; keep.len()].into(),
        });
    }
    for channel in channels.iter_mut().filter(|c| c.id == -1) {
        let alpha: Vec<u8> = channel
            .data
            .iter()
            .zip(&keep)
            .map(|(a, k)| scale(*a, *k))
            .collect();
        channel.data = alpha.into();
    }
    // A store the crop could not re-anchor no longer lines up with the pixels.
    let store = cropped
        .source_channels
        .take()
        .filter(|store| store.rect == bounds)
        .map(|mut store| {
            store.planes.retain(|(id, _)| *id >= -1);
            for (_, samples) in store.planes.iter_mut().filter(|(id, _)| *id == -1) {
                *samples = scale_samples(samples, &keep);
            }
            store
        });
    let copy = pictura_codec::layer_from_parts(LayerParts {
        name: layer.name.clone(),
        rect: bounds,
        blend: BlendMode::Normal,
        opacity: 255,
        fill: 255,
        visible: true,
        channels,
        source_channels: store,
        ..Default::default()
    });
    let mut scratch = scratch_with(src, vec![copy]);
    content_rect(&scratch, "0")?;
    trim_to_content(&mut scratch, "0");
    Some(scratch)
}

/// `round(value * keep / 255)`.
fn scale(value: u8, keep: u8) -> u8 {
    ((u32::from(value) * u32::from(keep) + 127) / 255) as u8
}

/// A native transparency plane scaled by `keep` (0-255 per pixel).
fn scale_samples(samples: &Samples, keep: &[u8]) -> Samples {
    let k = |i: usize| f64::from(keep.get(i).copied().unwrap_or(0)) / 255.0;
    match samples {
        Samples::U8(plane) => Samples::U8(
            plane
                .iter()
                .enumerate()
                .map(|(i, v)| (f64::from(*v) * k(i)).round() as u8)
                .collect::<Vec<_>>()
                .into(),
        ),
        Samples::U16(plane) => Samples::U16(
            plane
                .iter()
                .enumerate()
                .map(|(i, v)| (f64::from(*v) * k(i)).round() as u16)
                .collect::<Vec<_>>()
                .into(),
        ),
        Samples::F32(plane) => Samples::F32(
            plane
                .iter()
                .enumerate()
                .map(|(i, v)| (f64::from(*v) * k(i)) as f32)
                .collect::<Vec<_>>()
                .into(),
        ),
    }
}

/// `src` holding only `nodes` (bottom first) at its root.
fn scratch_with(src: &Document, nodes: Vec<Layer>) -> Document {
    let mut scratch = src.clone();
    scratch.layers = LayerStack::from_layers(nodes);
    scratch
}

fn convert_scratch(
    doc: &mut Document,
    mode: ColorMode,
    depth: BitDepth,
    working_cmyk: Option<&Profile>,
    options: ConversionOptions,
) -> Result<(), OpsError> {
    if document_bit_depth(doc) == BitDepth::ThirtyTwo && depth != BitDepth::ThirtyTwo {
        // The tone map reads the retained store only while it matches the
        // composite; a fresh composite of the copied nodes makes it read them,
        // not the whole source image.
        doc.composite
            .replace(crate::composite_tiled(doc))
            .expect("valid composite");
        convert_depth_exposure_gamma(doc, depth, ExposureGamma::default())?;
    }
    let convert = |doc: &mut Document, to: ColorMode| {
        convert_mode_with_profiles(doc, to, working_cmyk, None, options)
    };
    if document_color_mode(doc) == ColorMode::Bitmap {
        convert(doc, ColorMode::Grayscale)?;
    }
    let from = document_color_mode(doc);
    if from != mode {
        if !crate::can_convert_mode(doc, mode) && from != ColorMode::Rgb {
            convert(doc, ColorMode::Rgb)?;
        }
        convert(doc, mode)?;
    }
    if document_bit_depth(doc) != depth {
        convert_bit_depth(doc, depth)?;
    }
    Ok(())
}
