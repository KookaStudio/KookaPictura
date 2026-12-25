//! Duotone/Multichannel write-back: decide whether a document read from a
//! Duotone or 1/3-channel Multichannel PSD can be re-emitted as that header
//! mode with its retained plates. Split from `write.rs` for the file-size cap.

use pictura_core::{BitDepth, ColorMode, Document, Samples};

use crate::common::{MODE_DUOTONE, MODE_MULTICHANNEL};
use crate::source_planes::composite_retained;

/// `Some((mode_code, out_color_channels, retained color planes))` when `doc`
/// can be written back flat as Duotone (mode 8, one gray plate) or
/// Multichannel (mode 7, one or three plates): the matching `source_mode`, an
/// 8-bit source with no recorded source depth (or `Eight`), a 3-channel working
/// composite with no layers, and retained plates that still forward-convert
/// to the current merged RGB. Duotone also preserves valid extra channels.
/// Pixel edits outside the retained mode fall back to the working RGB.
pub(crate) fn flat_source_mode(
    doc: &Document,
    depth: u16,
    plane: usize,
) -> Option<(u16, usize, Vec<u8>)> {
    let mode = doc.source.mode()?;
    if !matches!(mode, ColorMode::Duotone | ColorMode::Multichannel)
        || depth != 8
        || !matches!(doc.source.depth(), None | Some(BitDepth::Eight))
        || doc.composite.channels != 3
        || !doc.composite.merged_output()
        || !doc.layers.is_empty()
    {
        return None;
    }
    if mode == ColorMode::Duotone {
        let Samples::U8(gray) = composite_retained(doc, depth, 0)? else {
            return None;
        };
        let settings = crate::decode_ado(&doc.color_mode_data);
        if !crate::matches_duotone_preview(
            doc.width,
            doc.height,
            &gray,
            &doc.composite.data,
            settings.as_ref(),
        ) {
            return None;
        }
        return Some((MODE_DUOTONE, 1, gray.to_vec()));
    }
    // Legacy Multichannel's plate count is header-authoritative. The retained
    // store must contain only its one or three color plates.
    if !doc.channels.is_empty() {
        return None;
    }
    let store = doc.source.planes().as_ref()?;
    if plane == 0 || store.samples.len() % plane != 0 {
        return None;
    }
    let n = store.samples.len() / plane;
    if n != 1 && n != 3 {
        return None;
    }
    let retained: Vec<Vec<u8>> = (0..n)
        .map(|i| composite_retained(doc, depth, i).map(|s| s.to_bytes()))
        .collect::<Option<_>>()?;
    // `get` rather than a slice: a short `composite.data` must fall back to
    // RGB, not panic before the length validation in `write_container`.
    let current = doc.composite.data.get(..3 * plane)?;
    let ok = match n {
        1 => crate::color_mode::gray_to_rgb(&retained[0]).as_slice() == current,
        _ => crate::color_mode::cmy_to_rgb(&retained.concat()).as_slice() == current,
    };
    if !ok {
        return None;
    }
    Some((MODE_MULTICHANNEL, n, retained.concat()))
}
