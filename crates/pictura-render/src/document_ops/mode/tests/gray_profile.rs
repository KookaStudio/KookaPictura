//! RGB <-> Grayscale through the working Gray profile.

use super::*;

const PIXELS: [[u8; 3]; 3] = [[255, 0, 0], [10, 200, 30], [128, 128, 128]];

fn options() -> ConversionOptions {
    ConversionOptions {
        dither: false,
        ..Default::default()
    }
}

fn within(actual: &[u8], expected: &[u8], tolerance: i32) {
    assert_eq!(actual.len(), expected.len());
    for (a, e) in actual.iter().zip(expected) {
        assert!(
            (i32::from(*a) - i32::from(*e)).abs() <= tolerance,
            "{actual:?} vs {expected:?}"
        );
    }
}

fn expected_gray(dst: &Profile) -> Vec<u8> {
    let packed: Vec<u8> = PIXELS.iter().flatten().copied().collect();
    let o = options();
    pictura_codec::convert_space(
        &Profile::srgb(),
        dst,
        &packed,
        o.intent,
        o.black_point_compensation,
    )
    .expect("lcms2")
}

fn description(doc: &Document) -> Option<String> {
    Profile::from_icc(doc.source.working_profile().as_deref()?)
        .ok()?
        .description()
}

#[test]
fn grayscale_uses_working_gray_profile() {
    let gray22 = Profile::gray_gamma22();
    let mut doc = rgb_doc(3, 1, &PIXELS);
    convert_mode_with_profiles(
        &mut doc,
        ColorMode::Grayscale,
        None,
        Some(&gray22),
        options(),
    )
    .expect("converts");
    let expected = expected_gray(&gray22);
    within(&layer_plane(&doc, 0), &expected, 1);
    within(&doc.composite.data[..3], &expected, 1);
    assert_ne!(layer_plane(&doc, 0)[1], 124, "not the luma value");
    assert_eq!(description(&doc).as_deref(), Some("Gray Gamma 2.2"));

    let mut deep = rgb_doc(3, 1, &PIXELS);
    convert_bit_depth(&mut deep, BitDepth::Sixteen).expect("16-bit");
    convert_mode_with_profiles(
        &mut deep,
        ColorMode::Grayscale,
        None,
        Some(&gray22),
        options(),
    )
    .expect("converts");
    let wide: Vec<u16> = PIXELS
        .iter()
        .flatten()
        .map(|&v| u16::from(v) * 257)
        .collect();
    let o = options();
    let expected16 = pictura_codec::convert_space_16(
        &Profile::srgb(),
        &gray22,
        &wide,
        o.intent,
        o.black_point_compensation,
    )
    .expect("lcms2 16-bit");
    let store = deep.layers[0]
        .source_channels
        .as_ref()
        .and_then(|store| store.planes.iter().find(|(id, _)| *id == 0))
        .map(|(_, samples)| samples.clone())
        .expect("16-bit gray layer store");
    let Samples::U16(values) = store else {
        panic!("a 16-bit store");
    };
    for (actual, expected) in values.iter().zip(&expected16) {
        assert!((i32::from(*actual) - i32::from(*expected)).abs() <= 257);
    }
}

#[test]
fn gray_to_rgb_converts_through_profile() {
    let gray22 = Profile::gray_gamma22();
    let gray18 = Profile::gray_gamma18();
    let mut doc = rgb_doc(3, 1, &PIXELS);
    convert_mode_with_profiles(
        &mut doc,
        ColorMode::Grayscale,
        None,
        Some(&gray22),
        options(),
    )
    .expect("to gray");
    assert!(pictura_codec::assign_gray_profile(&mut doc, Some(&gray18)));
    let gray = layer_plane(&doc, 0);
    convert_mode_with_profiles(&mut doc, ColorMode::Rgb, None, Some(&gray22), options())
        .expect("to rgb");
    let o = options();
    let packed = pictura_codec::convert_space(
        &gray18,
        &Profile::srgb(),
        &gray,
        o.intent,
        o.black_point_compensation,
    )
    .expect("lcms2");
    for id in 0..3i16 {
        let expected: Vec<u8> = packed.chunks(3).map(|p| p[id as usize]).collect();
        within(&layer_plane(&doc, id), &expected, 1);
    }
    assert_ne!(layer_plane(&doc, 0), gray, "not replication");
    assert!(doc.source.working_profile().is_none());
}

#[test]
fn mode_converted_gray_displays_through_its_profile() {
    // The canvas crops a flat Grayscale document's one-plane stored composite.
    let gray18 = Profile::gray_gamma18();
    let mut doc = rgb_doc(3, 1, &PIXELS);
    convert_mode_with_profiles(
        &mut doc,
        ColorMode::Grayscale,
        None,
        Some(&gray18),
        options(),
    )
    .expect("to gray");
    let stored = doc.composite.buffer();
    assert_eq!(stored.channels, 1);
    let shown = pictura_codec::display_to_srgb(&doc, stored);
    let o = options();
    let expected = pictura_codec::convert_space(
        &gray18,
        &Profile::s_gray(),
        &stored.data[..3],
        o.intent,
        o.black_point_compensation,
    )
    .expect("lcms2");
    within(&shown.data[..3], &expected, 1);
}
