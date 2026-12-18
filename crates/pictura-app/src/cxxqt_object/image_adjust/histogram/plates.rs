//! Source-mode (CMYK and Lab) plates for the Histogram panel.

use std::sync::{Mutex, OnceLock};

use pictura_codec::{
    cmyk_to_rgb, cmyk_to_rgb_with_profile, document_cmyk_profile, lab_to_rgb, rgb_to_cmyk,
    rgb_to_cmyk_with_profile, rgb_to_lab, ConversionOptions,
};
use pictura_core::{ColorMode, Document, Samples};

use super::compute::{reduce_plane, Bins};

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

pub(in crate::cxxqt_object) fn source_channels(mode: ColorMode) -> usize {
    match mode {
        ColorMode::Cmyk => 4,
        ColorMode::Lab => 3,
        _ => 3,
    }
}

/// Add one pixel's source planes in histogram plane order: the mode's color
/// plates followed by CMYK luminosity when present.
pub(in crate::cxxqt_object) fn add_source_pixel(
    bins: &mut Bins,
    mode: ColorMode,
    plates: [usize; 4],
    luma: usize,
) {
    let colors = source_channels(mode);
    let mut levels = [0usize; 5];
    levels[..colors].copy_from_slice(&plates[..colors]);
    let count = if mode == ColorMode::Cmyk {
        levels[4] = luma;
        5
    } else {
        colors
    };
    bins.add_levels(&levels[..count]);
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

#[derive(Clone, Copy, PartialEq, Eq)]
struct RetainedKey {
    composite: u64,
    source: u64,
    resources: u64,
    mode: ColorMode,
    width: u32,
    height: u32,
}

fn samples_ident(samples: &Samples) -> u64 {
    match samples {
        Samples::U8(plane) => plane.ident(),
        Samples::U16(plane) => plane.ident(),
        Samples::F32(plane) => plane.ident(),
    }
}

fn retained_cache() -> &'static Mutex<Vec<(RetainedKey, bool)>> {
    static CACHE: OnceLock<Mutex<Vec<(RetainedKey, bool)>>> = OnceLock::new();
    CACHE.get_or_init(|| Mutex::new(Vec::new()))
}

fn cached_verdict(key: RetainedKey) -> Option<bool> {
    retained_cache().lock().ok().and_then(|cache| {
        cache
            .iter()
            .find(|(entry, _)| *entry == key)
            .map(|(_, ok)| *ok)
    })
}

fn remember_verdict(key: RetainedKey, current: bool) {
    if let Ok(mut cache) = retained_cache().lock() {
        if cache.iter().any(|(entry, _)| *entry == key) {
            return;
        }
        if cache.len() == 8 {
            cache.remove(0);
        }
        cache.push((key, current));
    }
}

/// Whether the retained source planes still decode to the working RGB
/// composite, matching the save writer's staleness rule (exact forward
/// conversion). The verdict is cached by the immutable plane idents so a
/// refresh over the same edit generation does not repeat the full-size decode.
pub(in crate::cxxqt_object) fn retained_current(doc: &Document, mode: ColorMode) -> bool {
    let Some((plane, channels)) = store_plane(doc, mode) else {
        return false;
    };
    let Some(store) = doc.source.planes().as_ref() else {
        return false;
    };
    let composite = &doc.composite;
    if composite.width != doc.width
        || composite.height != doc.height
        || composite.channels < 3
        || composite.data.len() < 3 * plane
    {
        return false;
    }
    let key = RetainedKey {
        composite: composite.data.ident(),
        source: samples_ident(&store.samples),
        resources: doc.image_resources.ident(),
        mode,
        width: doc.width,
        height: doc.height,
    };
    if let Some(current) = cached_verdict(key) {
        return current;
    }
    let narrowed = store.samples.narrow_to_u8();
    let current = narrowed.len() >= channels * plane
        && decode_rgb(mode, doc, &narrowed[..channels * plane], false)
            == composite.data.as_slice()[..3 * plane];
    remember_verdict(key, current);
    current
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
