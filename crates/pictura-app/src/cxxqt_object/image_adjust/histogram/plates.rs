//! Source-mode (CMYK and Lab) plates for the Histogram panel.

use pictura_codec::{
    cmyk_to_rgb, cmyk_to_rgb_with_profile, document_cmyk_profile, lab_to_rgb, rgb_to_cmyk,
    rgb_to_cmyk_with_profile, rgb_to_lab, ConversionOptions,
};
use pictura_core::{ColorMode, Document, Samples};

use super::compute::reduce_plane;

pub(in crate::cxxqt_object) const RGB_PLANES: usize = 4;
pub(in crate::cxxqt_object) const CMYK_PLANES: usize = 5;
pub(in crate::cxxqt_object) const LAB_PLANES: usize = 3;

/// The number of color planes in a histogram for `mode`: RGB/Gray keep the
/// working red, green, blue, luminosity planes; CMYK adds a luminosity plane
/// after its four inks; Lab has its three components.
pub(in crate::cxxqt_object) fn color_planes(mode: ColorMode) -> usize {
    match mode {
        ColorMode::Cmyk => CMYK_PLANES,
        ColorMode::Lab => LAB_PLANES,
        _ => RGB_PLANES,
    }
}

/// The source mode whose plates the histogram bins, when the document was
/// converted from CMYK or Lab.
pub(in crate::cxxqt_object) fn source_mode(doc: &Document) -> Option<ColorMode> {
    doc.source
        .mode()
        .filter(|mode| matches!(mode, ColorMode::Cmyk | ColorMode::Lab))
}

fn source_channels(mode: ColorMode) -> usize {
    match mode {
        ColorMode::Cmyk => 4,
        ColorMode::Lab => 3,
        _ => 3,
    }
}

fn options(dither: bool) -> ConversionOptions {
    ConversionOptions {
        dither,
        ..ConversionOptions::default()
    }
}

/// Encode planar working RGB into planar source-mode plates for `mode`.
pub(in crate::cxxqt_object) fn encode_rgb(mode: ColorMode, doc: &Document, rgb: &[u8]) -> Vec<u8> {
    match mode {
        ColorMode::Cmyk => document_cmyk_profile(doc)
            .and_then(|profile| rgb_to_cmyk_with_profile(rgb, &profile, options(false)))
            .unwrap_or_else(|| rgb_to_cmyk(rgb)),
        ColorMode::Lab => rgb_to_lab(rgb),
        _ => rgb.to_vec(),
    }
}

/// Decode planar source-mode plates back to planar working RGB.
fn decode_rgb(mode: ColorMode, doc: &Document, plates: &[u8], dither: bool) -> Vec<u8> {
    match mode {
        ColorMode::Cmyk => document_cmyk_profile(doc)
            .and_then(|profile| cmyk_to_rgb_with_profile(plates, &profile, options(dither)))
            .unwrap_or_else(|| cmyk_to_rgb(plates)),
        ColorMode::Lab => lab_to_rgb(plates),
        _ => plates.to_vec(),
    }
}

fn store_plane(doc: &Document, mode: ColorMode) -> Option<(usize, usize)> {
    let store = doc.source.planes().as_ref()?;
    if store.width != doc.width || store.height != doc.height {
        return None;
    }
    let plane = doc.width as usize * doc.height as usize;
    let channels = source_channels(mode);
    (store.samples.len() >= channels * plane).then_some((plane, channels))
}

/// Whether the retained source planes still decode to the working RGB
/// composite, matching the save writer's staleness rule.
pub(in crate::cxxqt_object) fn retained_current(doc: &Document, mode: ColorMode) -> bool {
    let Some((plane, channels)) = store_plane(doc, mode) else {
        return false;
    };
    let Some(store) = doc.source.planes().as_ref() else {
        return false;
    };
    let narrowed = store.samples.narrow_to_u8();
    if narrowed.len() < channels * plane {
        return false;
    }
    let composite = &doc.composite;
    if composite.width != doc.width
        || composite.height != doc.height
        || composite.channels < 3
        || composite.data.len() < 3 * plane
    {
        return false;
    }
    let current = &composite.data.as_slice()[..3 * plane];
    let plates = &narrowed[..channels * plane];
    let decoded = decode_rgb(mode, doc, plates, false);
    decoded.len() == current.len()
        && decoded
            .iter()
            .zip(current)
            .all(|(&a, &b)| a.abs_diff(b) <= 8)
}

/// The retained source-mode color planes narrowed to 8-bit and reduced by
/// `level` view-pyramid steps, concatenated plane by plane.
pub(in crate::cxxqt_object) fn retained_u8(
    doc: &Document,
    mode: ColorMode,
    level: usize,
) -> Option<Vec<u8>> {
    let (plane, channels) = store_plane(doc, mode)?;
    let store = doc.source.planes().as_ref()?;
    let narrowed = store.samples.narrow_to_u8();
    if narrowed.len() < channels * plane {
        return None;
    }
    let width = doc.width as usize;
    let height = doc.height as usize;
    let mut out = Vec::new();
    for c in 0..channels {
        let plane = &narrowed[c * plane..(c + 1) * plane];
        if level == 0 {
            out.extend_from_slice(plane);
        } else {
            out.extend_from_slice(&reduce_plane(plane, width, height, level));
        }
    }
    Some(out)
}

/// The retained 8-bit source-mode color planes at native resolution.
pub(in crate::cxxqt_object) fn retained_planes_u8(
    doc: &Document,
    mode: ColorMode,
) -> Option<Vec<&[u8]>> {
    let (plane, channels) = store_plane(doc, mode)?;
    let Samples::U8(values) = &doc.source.planes().as_ref()?.samples else {
        return None;
    };
    let bytes = values.as_slice();
    if bytes.len() < channels * plane {
        return None;
    }
    Some(
        (0..channels)
            .map(|c| &bytes[c * plane..(c + 1) * plane])
            .collect(),
    )
}

/// The retained 16-bit source-mode color planes at native resolution.
pub(in crate::cxxqt_object) fn retained_planes_u16(
    doc: &Document,
    mode: ColorMode,
) -> Option<Vec<&[u16]>> {
    let (plane, channels) = store_plane(doc, mode)?;
    let Samples::U16(values) = &doc.source.planes().as_ref()?.samples else {
        return None;
    };
    let samples = values.as_slice();
    if samples.len() < channels * plane {
        return None;
    }
    Some(
        (0..channels)
            .map(|c| &samples[c * plane..(c + 1) * plane])
            .collect(),
    )
}
