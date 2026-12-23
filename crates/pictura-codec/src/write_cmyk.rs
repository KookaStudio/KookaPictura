//! Profile-aware CMYK composite and layer plane emission.

use std::collections::HashMap;

use pictura_color::ConversionOptions;
use pictura_core::{Document, Layer};

/// The CMYK bytes to emit for a CMYK output's composite color planes: the four
/// retained source planes exactly when their forward RGB conversion still matches
/// the working composite; otherwise, per pixel, the retained CMYK when it still
/// decodes to the working pixel, else the recorded [`exact_encodings`] entry for
/// that colour, else the working RGB re-encoded through the document CMYK
/// profile (or the exact profile-free [`crate::color_mode::rgb_to_cmyk`]
/// right-inverse). The document is never mutated. The retained plane is the
/// 8-bit CMYK read store at depth 8, or the native store narrowed to 8-bit at
/// 16/32; for an RGB/Grayscale document there is none.
pub(crate) fn cmyk_composite_planes(doc: &Document, depth: u16, plane: usize) -> Vec<u8> {
    let color_channels = doc.composite.channels as usize;
    // The working composite can be RGBA (the app's display buffer). The colour
    // planes are R, G, B; the alpha plane is not a CMYK plate.
    let rgb_channels = color_channels.min(3);
    let current = &doc.composite.data[..rgb_channels * plane];
    let profile = crate::icc::cmyk_profile_from_resources(doc);
    let options = no_dither();
    let retained: Option<Vec<u8>> = (0..4)
        .map(|c| crate::color_mode::composite_retained_8(doc, depth, c))
        .collect::<Option<Vec<_>>>()
        .map(|planes| planes.concat())
        .filter(|flat| flat.len() == plane * 4);
    let forward = retained
        .as_ref()
        .map(|retained| decode(retained, profile.as_ref(), options));
    if let (Some(retained), Some(forward)) = (&retained, &forward) {
        if forward.as_slice() == current {
            return retained.clone();
        }
    }
    let known = exact_encodings(doc, profile.as_ref());
    let mut out = encode(current, profile.as_ref(), options, &known);
    if let (Some(retained), Some(forward)) = (&retained, &forward) {
        if rgb_channels == 3 {
            for i in 0..plane {
                if (0..3).all(|c| forward[c * plane + i] == current[c * plane + i]) {
                    for c in 0..4 {
                        out[c * plane + i] = retained[c * plane + i];
                    }
                }
            }
        }
    }
    out
}

/// The recorded CMYK encodings of `doc` that still decode, through `profile`
/// (or the profile-free rule without one), to the RGB they are keyed by, so
/// emitting one is lossless whatever happened to the document since.
pub(crate) fn exact_encodings(
    doc: &Document,
    profile: Option<&pictura_color::Profile>,
) -> HashMap<[u8; 3], [u8; 4]> {
    let recorded = doc.source.cmyk_encodings();
    if recorded.is_empty() {
        return HashMap::new();
    }
    let pairs: Vec<([u8; 3], [u8; 4])> = recorded.iter().collect();
    let n = pairs.len();
    let mut cmyk = vec![0u8; 4 * n];
    for (i, (_, value)) in pairs.iter().enumerate() {
        for c in 0..4 {
            cmyk[c * n + i] = value[c];
        }
    }
    let rgb = decode(&cmyk, profile, no_dither());
    pairs
        .into_iter()
        .enumerate()
        .filter(|(i, (key, _))| (0..3).all(|c| rgb[c * n + i] == key[c]))
        .map(|(_, pair)| pair)
        .collect()
}

/// The four CMYK planes to emit for a layer's color channels, or empty when the
/// layer does not carry exactly three id-0/1/2 color channels of equal length.
/// The retained source planes are re-emitted when their forward conversion still
/// matches the working RGB; an edited layer is re-encoded through the document
/// CMYK profile, or the exact profile-free inverse when none is attached, with
/// each colour that has a `known` exact encoding (see [`exact_encodings`])
/// written as that.
pub(crate) fn cmyk_layer_color_planes(
    layer: &Layer,
    depth: u16,
    profile: Option<&pictura_color::Profile>,
    known: &HashMap<[u8; 3], [u8; 4]>,
) -> Vec<Vec<u8>> {
    let positions: Vec<usize> = layer
        .channels()
        .iter()
        .enumerate()
        .filter(|(_, c)| c.id >= 0 && c.id < 3)
        .map(|(i, _)| i)
        .collect();
    if positions.len() != 3 {
        return Vec::new();
    }
    let plane = layer.channels()[positions[0]].data.len();
    if positions
        .iter()
        .any(|&i| layer.channels()[i].data.len() != plane)
    {
        return Vec::new();
    }
    let mut current = Vec::with_capacity(plane * 3);
    for &i in &positions {
        current.extend_from_slice(&layer.channels()[i].data);
    }
    let options = no_dither();
    let retained: Option<Vec<Vec<u8>>> = (0..4)
        .map(|c| crate::color_mode::layer_retained_8(layer, depth, c))
        .collect();
    if let Some(store) = &layer.source_channels {
        if store.working_idents != [0; 3] {
            let ids = [0i16, 1, 2].map(|id| {
                layer
                    .channels()
                    .iter()
                    .find(|channel| channel.id == id)
                    .map(|channel| channel.data.ident())
                    .unwrap_or(0)
            });
            if store.working_idents == ids {
                if let Some(retained) = &retained {
                    let flat: Vec<u8> = retained.concat();
                    if flat.len() == plane * 4 {
                        return split_planes(flat, plane);
                    }
                }
            } else {
                return split_planes(encode(&current, profile, options, known), plane);
            }
        }
    }
    let flat = match retained.map(|retained| retained.concat()) {
        Some(flat) if flat.len() == plane * 4 => {
            #[cfg(test)]
            FORWARD_CONVERSIONS.fetch_add(1, std::sync::atomic::Ordering::Relaxed);
            if decode(&flat, profile, options) == current {
                flat
            } else {
                encode(&current, profile, options, known)
            }
        }
        _ => encode(&current, profile, options, known),
    };
    split_planes(flat, plane)
}

fn split_planes(flat: Vec<u8>, plane: usize) -> Vec<Vec<u8>> {
    (0..4)
        .map(|c| flat[c * plane..(c + 1) * plane].to_vec())
        .collect()
}

fn no_dither() -> ConversionOptions {
    ConversionOptions {
        dither: false,
        ..ConversionOptions::default()
    }
}

/// Planar CMYK decoded through `profile`, or the profile-free rule without one.
fn decode(
    cmyk: &[u8],
    profile: Option<&pictura_color::Profile>,
    options: ConversionOptions,
) -> Vec<u8> {
    profile
        .and_then(|p| crate::color_mode::cmyk_to_rgb_with_profile(cmyk, p, options))
        .unwrap_or_else(|| crate::color_mode::cmyk_to_rgb(cmyk))
}

/// Planar RGB re-encoded through `profile` (or the exact profile-free inverse),
/// with every pixel whose colour has a `known` exact encoding written as that.
fn encode(
    rgb: &[u8],
    profile: Option<&pictura_color::Profile>,
    options: ConversionOptions,
    known: &HashMap<[u8; 3], [u8; 4]>,
) -> Vec<u8> {
    let mut out = profile
        .and_then(|p| crate::color_mode::rgb_to_cmyk_with_profile(rgb, p, options))
        .unwrap_or_else(|| crate::color_mode::rgb_to_cmyk(rgb));
    let plane = rgb.len() / 3;
    if known.is_empty() || out.len() != plane * 4 {
        return out;
    }
    for i in 0..plane {
        if let Some(cmyk) = known.get(&[rgb[i], rgb[plane + i], rgb[2 * plane + i]]) {
            for (c, value) in cmyk.iter().enumerate() {
                out[c * plane + i] = *value;
            }
        }
    }
    out
}

#[cfg(test)]
pub(crate) static FORWARD_CONVERSIONS: std::sync::atomic::AtomicUsize =
    std::sync::atomic::AtomicUsize::new(0);

#[cfg(test)]
pub(crate) fn reset_forward_conversions() {
    FORWARD_CONVERSIONS.store(0, std::sync::atomic::Ordering::Relaxed);
}

#[cfg(test)]
pub(crate) fn forward_conversions() -> usize {
    FORWARD_CONVERSIONS.load(std::sync::atomic::Ordering::Relaxed)
}

#[cfg(test)]
mod tests {
    use super::*;

    /// The profiled CMYK fixture read without dither, so its working composite
    /// is exactly the forward conversion of its retained plates.
    fn profiled_cmyk() -> (Document, usize, Vec<u8>) {
        let raw = include_bytes!("../tests/fixtures/cmyk_profile.psd");
        let options = crate::OpenOptions {
            conversion: no_dither(),
            ..Default::default()
        };
        let doc = crate::read_psd_with_options(raw, &options).expect("fixture reads");
        let plane = doc.width as usize * doc.height as usize;
        assert!(plane > 2, "the fixture has room for an edit");
        let retained = cmyk_composite_planes(&doc, 8, plane);
        let all_retained: Vec<u8> = (0..4)
            .map(|c| crate::color_mode::composite_retained_8(&doc, 8, c).expect("retained"))
            .collect::<Vec<_>>()
            .concat();
        assert_eq!(retained, all_retained, "an unedited composite re-emits");
        (doc, plane, retained)
    }

    fn set_pixel(doc: &mut Document, plane: usize, i: usize, rgb: [u8; 3]) {
        doc.composite.edit_data_slice(|data| {
            for c in 0..3 {
                data[c * plane + i] = rgb[c];
            }
        });
    }

    fn pixel(cmyk: &[u8], plane: usize, i: usize) -> [u8; 4] {
        [0, 1, 2, 3].map(|c| cmyk[c * plane + i])
    }

    // [pcg_cmyk_untouched]
    #[test]
    fn untouched_composite_pixels_keep_their_plates() {
        let (mut doc, plane, retained) = profiled_cmyk();
        let first = [0, 1, 2].map(|c| doc.composite.data[c * plane]);
        set_pixel(&mut doc, plane, 0, first.map(|v| 255 - v));
        let out = cmyk_composite_planes(&doc, 8, plane);
        assert_ne!(pixel(&out, plane, 0), pixel(&retained, plane, 0));
        for i in 1..plane {
            assert_eq!(
                pixel(&out, plane, i),
                pixel(&retained, plane, i),
                "pixel {i}"
            );
        }
    }

    // [pcg_cmyk_stale]
    #[test]
    fn only_encodings_that_decode_to_their_colour_are_emitted() {
        let (mut doc, plane, _) = profiled_cmyk();
        let profile = crate::icc::cmyk_profile_from_resources(&doc).expect("profiled fixture");
        let red = encode(&[255, 0, 0], Some(&profile), no_dither(), &HashMap::new());
        let valid: [u8; 4] = [red[0], red[1], red[2], red[3]];
        let shown = decode(&valid, Some(&profile), no_dither());
        let shown = [shown[0], shown[1], shown[2]];
        let plain = encode(&shown, Some(&profile), no_dither(), &HashMap::new());
        assert_ne!(&plain[..], &valid, "re-encoding the mapped red drifts");
        let stale_rgb = [10, 200, 30];
        let stale = [1, 2, 3, 4];
        doc.source
            .record_cmyk_encodings([(shown, valid), (stale_rgb, stale)]);
        assert_eq!(
            exact_encodings(&doc, Some(&profile)),
            HashMap::from([(shown, valid)])
        );
        set_pixel(&mut doc, plane, 0, shown);
        set_pixel(&mut doc, plane, 1, stale_rgb);
        let out = cmyk_composite_planes(&doc, 8, plane);
        assert_eq!(pixel(&out, plane, 0), valid);
        let reencoded = encode(&stale_rgb, Some(&profile), no_dither(), &HashMap::new());
        assert_eq!(&pixel(&out, plane, 1)[..], &reencoded[..]);
        assert_ne!(pixel(&out, plane, 1), stale);
    }
}
