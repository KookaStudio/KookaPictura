//! `Image > Mode` color-mode and bit-depth conversions (`docs/04-image-ops/
//! image-modes.md` IMG-004, `bit-depth-and-conversion.md` IMG-005,
//! `indexed-color.md` IMG-008). Ported from photorust's `Document::
//! set_color_mode` / `convert_to_indexed` / `set_bit_depth`, re-seated on this
//! engine's model: the working pixels stay 8-bit RGB or Grayscale and the target
//! mode/depth is carried by the `source_mode` / `source_planes` /
//! `source_palette` / `source_depth` stores the PSD writer already re-emits, so
//! a converted document saves in its new mode instead of only being relabelled.
//!
//! ponytail: Grayscale-from-Bitmap's size ratio is not converted. CMYK/Lab are profile-free (no ICC working
//! space); a conversion into CMYK/Lab of a 16-bit document, or out of one,
//! passes through the 8-bit working planes.

mod duotone;
mod flat;
mod gray_map;
mod indexed;
mod multichannel;
mod planes;
mod stream;

pub(crate) use planes::luma_u8;

pub use duotone::{can_edit_duotone, convert_to_duotone, duotone_document_options};
pub use flat::{
    convert_to_bitmap, indexed_exact_available, BitmapMethod, HalftoneScreen, HalftoneShape,
};
pub use indexed::{
    convert_to_indexed, convert_to_indexed_with_forced, indexed_color_table,
    indexed_color_table_minimum, indexed_exact_fits, replace_indexed_color_table,
};

use std::borrow::Cow;

use pictura_codec::{ConversionOptions, Profile};
use pictura_core::{BitDepth, ColorMode, Document, PixelBuffer};
use pictura_ops::OpsError;

/// The mode the document is in for the user: the recorded source mode when one
/// is carried, else the working mode.
pub fn document_color_mode(doc: &Document) -> ColorMode {
    doc.document_color_mode()
}

/// The depth the document is in for the user: 1 for a Bitmap, the retained
/// native depth when a store carries one, else 8.
pub fn document_bit_depth(doc: &Document) -> BitDepth {
    doc.document_bit_depth()
}

/// Whether `Image > Mode > target` is available: the IMG-004 conversion matrix
/// and depth limits (Bitmap and Indexed need 8-bit Grayscale / Grayscale-RGB,
/// CMYK and Lab stop at 16-bit, a Bitmap leaves only through Grayscale).
/// False for the current mode and for the modes this engine does not convert.
pub fn can_convert_mode(doc: &Document, target: ColorMode) -> bool {
    if doc.width == 0 || doc.height == 0 {
        return false;
    }
    let from = document_color_mode(doc);
    let depth = document_bit_depth(doc);
    if doc.source.multichannel_plates() {
        return target == ColorMode::Rgb
            && doc.channels.len() + 3 <= pictura_core::channels::MAX_CHANNELS as usize;
    }
    if from == target {
        return false;
    }
    match target {
        ColorMode::Bitmap => {
            from == ColorMode::Grayscale
                && doc.mode == ColorMode::Grayscale
                && depth == BitDepth::Eight
        }
        ColorMode::Grayscale => true,
        ColorMode::Rgb => from != ColorMode::Bitmap,
        ColorMode::Cmyk | ColorMode::Lab => {
            from != ColorMode::Bitmap && matches!(depth, BitDepth::Eight | BitDepth::Sixteen)
        }
        ColorMode::Indexed => {
            matches!(from, ColorMode::Rgb | ColorMode::Grayscale) && depth == BitDepth::Eight
        }
        ColorMode::Multichannel => multichannel::can_split(doc, from, depth),
        ColorMode::Duotone => false,
    }
}

/// Whether `Image > Mode > <out> Bits/Channel` is available: Grayscale/RGB
/// take any depth, CMYK/Lab 8 or 16, and Bitmap/Indexed/Duotone/Multichannel
/// none. A 32-bit source is allowed here; it converts through
/// [`crate::convert_depth_exposure_gamma`], not [`convert_bit_depth`].
pub fn can_convert_depth(doc: &Document, out: BitDepth) -> bool {
    if doc.width == 0 || doc.height == 0 || document_bit_depth(doc) == out {
        return false;
    }
    match document_color_mode(doc) {
        ColorMode::Grayscale | ColorMode::Rgb => out != BitDepth::One,
        ColorMode::Cmyk | ColorMode::Lab => matches!(out, BitDepth::Eight | BitDepth::Sixteen),
        _ => false,
    }
}

/// Convert `doc` to Grayscale, RGB, CMYK, Lab, or Multichannel (Bitmap and Indexed have their
/// own options: [`convert_to_bitmap`], [`convert_to_indexed`]).
///
/// Grayscale is a Rec. 601 luma of the working RGB (at native depth when a
/// 16/32-bit store is retained); RGB replicates gray or drops the recorded
/// source mode; CMYK and Lab encode each color plane set in the target mode
/// and show the working RGB the encoding decodes to. The document's depth is
/// kept. `Err` without mutating when [`can_convert_mode`] refuses.
pub fn convert_mode(doc: &mut Document, target: ColorMode) -> Result<(), OpsError> {
    convert_mode_with_profiles(
        doc,
        target,
        None,
        None,
        ConversionOptions {
            dither: false,
            ..Default::default()
        },
    )
}

/// [`convert_mode`] with the application's working CMYK and Gray profiles and
/// conversion options. The CMYK profile is attached to resource 1039 after a
/// CMYK conversion. With a working Gray, RGB -> Grayscale converts the
/// document's RGB profile to it and tags it, and Grayscale -> RGB converts the
/// document's Gray profile (or the working Gray) to the untagged sRGB working
/// space; without one, luma and replication are used.
pub fn convert_mode_with_profiles(
    doc: &mut Document,
    target: ColorMode,
    working_cmyk: Option<&Profile>,
    working_gray: Option<&Profile>,
    options: ConversionOptions,
) -> Result<(), OpsError> {
    if !can_convert_mode(doc, target) || matches!(target, ColorMode::Bitmap | ColorMode::Indexed) {
        return Err(OpsError::Unsupported(format!(
            "cannot convert {:?} to {target:?}",
            document_color_mode(doc)
        )));
    }
    if target == ColorMode::Multichannel {
        return multichannel::split(doc, options);
    }
    if doc.source.multichannel_plates() {
        return multichannel::to_rgb(doc);
    }
    if target == ColorMode::Grayscale {
        if let Some(spec) = duotone::duotone_document_options(doc) {
            return duotone::restore_grayscale(doc, &spec);
        }
    }
    let depth = document_bit_depth(doc);
    // A layered RGB document keeps no composite: Grayscale, CMYK and Lab read
    // it band by band into what they build (#1274), computed before any store
    // is reset, where the composite used to be materialized.
    let streamed = stream::streams_source(doc);
    let from_gray = document_color_mode(doc) == ColorMode::Grayscale;
    let gray_map = working_gray.and_then(|working| match target {
        ColorMode::Grayscale if !from_gray => gray_map::GrayMap::to_gray(doc, working, options),
        ColorMode::Grayscale => None,
        _ if from_gray => gray_map::GrayMap::to_rgb(doc, working, options),
        _ => None,
    });
    let (mut gray, mut encoded) = (None, None);
    match target {
        ColorMode::Grayscale if streamed => {
            gray = Some(stream::gray_composite(doc, gray_map.as_ref()))
        }
        ColorMode::Cmyk | ColorMode::Lab if streamed => {
            encoded = Some(stream::encoded_composite(
                doc,
                target,
                working_cmyk,
                options,
            ));
        }
        _ => super::materialize_composite(doc),
    }
    if doc.layers.is_empty()
        && matches!(
            doc.source.mode(),
            Some(ColorMode::Bitmap | ColorMode::Duotone)
        )
    {
        planes::background_from_composite(doc);
    }
    planes::drop_source_state(doc);
    match target {
        ColorMode::Grayscale => {
            planes::reduce_to_gray(doc, gray, gray_map.as_ref());
            if let (Some(_), Some(working)) = (&gray_map, working_gray) {
                pictura_codec::assign_gray_profile(doc, Some(working));
            }
        }
        ColorMode::Rgb => {
            planes::expand_gray(doc, gray_map.as_ref());
            if gray_map.is_some() {
                pictura_codec::strip_document_icc(doc);
            }
        }
        _ => {
            planes::expand_gray(doc, gray_map.as_ref());
            doc.source
                .replace_planes(None)
                .expect("valid source planes");
            planes::drop_layer_stores(doc);
            planes::encode_document(doc, target, working_cmyk, options, encoded);
            if target == ColorMode::Cmyk {
                if let Some(profile) = working_cmyk {
                    pictura_codec::assign_cmyk_profile(doc, profile);
                }
            }
        }
    }
    if depth != BitDepth::Eight && !doc.retains_source_depth() {
        planes::ensure_stores(doc);
        planes::restore_depth(doc, depth);
        doc.source
            .set_native(Some(depth), doc.source.planes().clone())
            .expect("valid source depth");
    }
    Ok(())
}

/// Planar working `rgb` (three planes of `rgb.len() / 3`) as a CMYK source
/// document shows it: the CMYK numbers each colour encodes to through `doc`'s
/// CMYK profile (or the naive GCR rule without one), and the RGB those decode
/// to, the rule [`convert_mode`] applies to existing layers.
fn cmyk_round_trip(doc: &Document, rgb: &[u8]) -> (Vec<u8>, Vec<u8>) {
    let profile = pictura_codec::document_cmyk_profile(doc);
    let options = ConversionOptions {
        dither: false,
        ..Default::default()
    };
    planes::encode_source_mode(ColorMode::Cmyk, rgb, profile.as_ref(), options)
}

/// Record, for File > Place or Replace Contents in a CMYK source document, the
/// CMYK numbers each colour of the packed RGBA8888 `rgba` maps to (#1962), so a
/// save writes back the plates the render shows (#1964). The pixels are not
/// changed: the renderer maps every embedded source. No-op in any other mode.
pub fn record_placed_cmyk(doc: &mut Document, rgba: &[u8]) {
    let _ = record_rgba_cmyk(doc, rgba);
}

/// Paste has no embedded source to map at render time. Store the decoded
/// colour directly in the raster while retaining the same plates as Place.
pub(super) fn map_pasted_cmyk(doc: &mut Document, rgba: &mut [u8]) {
    let Some(shown) = record_rgba_cmyk(doc, rgba) else {
        return;
    };
    let n = shown.len() / 3;
    for (i, px) in rgba.as_chunks_mut::<4>().0.iter_mut().enumerate() {
        px[..3].copy_from_slice(&[shown[i], shown[n + i], shown[2 * n + i]]);
    }
}

fn record_rgba_cmyk(doc: &mut Document, rgba: &[u8]) -> Option<Vec<u8>> {
    if doc.source.mode() != Some(ColorMode::Cmyk) {
        return None;
    }
    let pixels = rgba.as_chunks::<4>().0;
    let n = pixels.len();
    let mut rgb = vec![0u8; 3 * n];
    for (i, px) in pixels.iter().enumerate() {
        rgb[i] = px[0];
        rgb[n + i] = px[1];
        rgb[2 * n + i] = px[2];
    }
    Some(record_round_trip(doc, &rgb))
}

/// [`record_placed_cmyk`] for planar working `rgb`.
fn record_round_trip(doc: &mut Document, rgb: &[u8]) -> Vec<u8> {
    let n = rgb.len() / 3;
    let (encoded, shown) = cmyk_round_trip(doc, rgb);
    doc.source.record_cmyk_encodings((0..n).map(|i| {
        (
            [shown[i], shown[n + i], shown[2 * n + i]],
            [
                encoded[i],
                encoded[n + i],
                encoded[2 * n + i],
                encoded[3 * n + i],
            ],
        )
    }));
    shown
}

/// Record [`record_placed_cmyk`]'s encodings for a decoded embedded source:
/// planar 8-bit, gray (1-2 channels) or RGB (3+ channels).
pub(crate) fn record_source_cmyk(doc: &mut Document, src: &PixelBuffer) {
    if doc.source.mode() != Some(ColorMode::Cmyk) {
        return;
    }
    if let Some(rgb) = source_rgb(src) {
        record_round_trip(doc, &rgb);
    }
}

/// The three working RGB planes of a planar 8-bit source, a gray source
/// replicated; `None` when the buffer is short or has no channel.
fn source_rgb(src: &PixelBuffer) -> Option<Vec<u8>> {
    let n = src.pixel_count();
    let ch = src.channels as usize;
    if ch == 0 || src.data.len() < n * ch {
        return None;
    }
    let mut rgb = vec![0u8; 3 * n];
    for c in 0..3 {
        let from = if ch < 3 { 0 } else { c };
        src.data.read_into(from * n, &mut rgb[c * n..(c + 1) * n]);
    }
    Some(rgb)
}

/// A decoded embedded smart-object source as `doc` shows it (#1964): in a CMYK
/// source document each colour is encoded and decoded through the document's
/// CMYK profile, as existing layers are, and the result is planar RGBA with the
/// source's alpha (opaque without one). Any other mode returns `src` unchanged.
pub(crate) fn source_in_document_mode(doc: &Document, src: PixelBuffer) -> PixelBuffer {
    if doc.source.mode() != Some(ColorMode::Cmyk) {
        return src;
    }
    let Some(rgb) = source_rgb(&src) else {
        return src;
    };
    let n = src.pixel_count();
    let ch = src.channels as usize;
    let (_, shown) = cmyk_round_trip(doc, &rgb);
    let mut out = PixelBuffer::new(src.width, src.height, 4);
    out.data[..3 * n].copy_from_slice(&shown);
    let alpha = &mut out.data[3 * n..4 * n];
    match ch {
        2 => src.data.read_into(n, alpha),
        1 | 3 => alpha.fill(255),
        _ => src.data.read_into(3 * n, alpha),
    }
    out
}

/// Convert `doc` between 8, 16, and 32 bits per channel.
///
/// Up-conversion builds (or widens) the retained stores a save re-emits: 8->16
/// is `v * 257`, 8->32 `v / 255`, 16->32 `v / 65535`. 16->8 narrows with the
/// shared `narrow_to_u8` rule (the high byte) and keeps CMYK/Lab's encoded
/// store at 8-bit. A 32-bit source is refused: it needs the HDR Conversion
/// tone map. `Err` without mutating when [`can_convert_depth`] refuses.
pub fn convert_bit_depth(doc: &mut Document, out: BitDepth) -> Result<(), OpsError> {
    let from = document_bit_depth(doc);
    if !can_convert_depth(doc, out) || from == BitDepth::ThirtyTwo {
        return Err(OpsError::Unsupported(format!(
            "cannot convert {from:?} to {out:?}"
        )));
    }
    if out == BitDepth::Eight {
        if doc.source.mode().is_some() {
            planes::restore_depth(doc, BitDepth::Eight);
        } else {
            doc.source
                .replace_planes(None)
                .expect("valid source planes");
            planes::drop_layer_stores(doc);
        }
        doc.source
            .set_native(None, doc.source.planes().clone())
            .expect("valid source depth");
        return Ok(());
    }
    if stream::streams_source(doc) {
        // The composite and its 8-bit store in one banded pass (#1274).
        let (composite, store) = stream::composite_with_store(doc);
        doc.composite.replace(composite).expect("valid composite");
        doc.source
            .set_native(Some(store.depth), Some(store))
            .expect("valid source planes");
    }
    planes::ensure_stores(doc);
    planes::restore_depth(doc, out);
    doc.source
        .set_native(Some(out), doc.source.planes().clone())
        .expect("valid source depth");
    Ok(())
}

/// `doc` as the PSD writer expects it.
///
/// A document that keeps no stored composite (#1216) gets its merged image
/// composited band by band into tiled planes, so a uniform area costs nothing
/// and no canvas-sized buffer is built for it. The app keeps an RGB composite
/// as RGBA for display, but a document carrying a source mode (CMYK, Lab,
/// Indexed, Bitmap, ...) or document-level extra channels is written from three
/// color planes, so the display alpha plane is dropped unless the source signed
/// it as merged transparency; any other document is borrowed unchanged.
pub fn save_view(doc: &Document) -> Cow<'_, Document> {
    let retains_indexed_alpha = doc.source.mode() == Some(ColorMode::Indexed)
        && pictura_codec::indexed_metadata(doc).1.is_some();
    let drops_alpha = !retains_indexed_alpha
        && !(doc.source.mode().is_none() && doc.channels.is_empty())
        && !doc.composite.signed_merged_alpha()
        && doc.mode == ColorMode::Rgb;
    if doc.composite.merged_output()
        && !doc.composite_is_authoritative()
        && !crate::DocumentComposite::is_stored(doc)
    {
        // The merged image is composited straight into the tiled planes the
        // writer reads, without the alpha it drops (#1320).
        let mut merged = doc.clone();
        merged
            .composite
            .replace(crate::composite_tiled_channels(
                doc,
                if drops_alpha { 3 } else { 4 },
            ))
            .expect("valid composite");
        return Cow::Owned(merged);
    }
    let plane = doc.width as usize * doc.height as usize;
    if !drops_alpha
        || doc.composite.channels != 4
        || doc.composite.width != doc.width
        || doc.composite.height != doc.height
        || doc.composite.data.len() != 4 * plane
    {
        return Cow::Borrowed(doc);
    }
    let mut trimmed = doc.clone();
    trimmed
        .composite
        .replace(crate::keep_channels_tiled(&doc.composite, 3))
        .expect("valid composite");
    // ponytail: the trimmed plane is fresh each save, so the composite cache
    // key (the plane ident) changes and a document with extras re-encodes its
    // merged block every save; keying on the source composite ident is the
    // upgrade if that cost matters.
    Cow::Owned(trimmed)
}

#[cfg(test)]
mod tests;
