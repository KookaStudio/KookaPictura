//! Gray incoming policy, per-model open policy, Gray Assign/Convert, gray
//! display, and Spot dot-gain tests.

use super::*;

const GRAY: u16 = 1;
const CMYK: u16 = 4;
const VALUES: [u8; 4] = [0, 64, 128, 230];

fn with_icc(psd: Vec<u8>, icc: &[u8]) -> Vec<u8> {
    let color_len = u32::from_be_bytes(psd[26..30].try_into().unwrap()) as usize;
    let at = 30 + color_len;
    let section = encode_image_resources(&[frame_image_resource(ICC_PROFILE, "", icc)]);
    let mut out = psd[..at].to_vec();
    out.extend_from_slice(&(section.len() as u32).to_be_bytes());
    out.extend_from_slice(&section);
    out.extend_from_slice(&psd[at + 4..]);
    out
}

fn conversion() -> ConversionOptions {
    ConversionOptions {
        dither: false,
        ..ConversionOptions::default()
    }
}

fn gray_options(policy: Policy) -> OpenOptions {
    OpenOptions {
        policy: Policy::Convert,
        gray_policy: Some(policy),
        working_gray: Some(Profile::gray_gamma22().to_icc()),
        conversion: conversion(),
        ..OpenOptions::default()
    }
}

fn gray_psd(icc: Option<&[u8]>) -> Vec<u8> {
    let psd = flat_psd(8, GRAY, 1, 4, 1, &[&VALUES]);
    match icc {
        Some(icc) => with_icc(psd, icc),
        None => psd,
    }
}

fn resource_1039(doc: &Document) -> Option<Vec<u8>> {
    decode_image_resources(doc)
        .into_iter()
        .find(|r| r.id == ICC_PROFILE)
        .map(|r| r.data)
}

fn gray_values(doc: &Document) -> Vec<u8> {
    doc.composite.data[..VALUES.len()].to_vec()
}

fn lcms(src: &Profile, dst: &Profile, values: &[u8]) -> Vec<u8> {
    let options = conversion();
    pictura_color::convert_space(
        src,
        dst,
        values,
        options.intent,
        options.black_point_compensation,
    )
    .expect("lcms2 gray conversion")
}

fn within_one(actual: &[u8], expected: &[u8]) {
    assert_eq!(actual.len(), expected.len());
    for (a, e) in actual.iter().zip(expected) {
        assert!(
            (i32::from(*a) - i32::from(*e)).abs() <= 1,
            "{actual:?} vs {expected:?}"
        );
    }
}

fn description(icc: &[u8]) -> Option<String> {
    Profile::from_icc(icc).ok()?.description()
}

#[test]
fn open_cmyk_policy_off_drops_profile() {
    let profile = Profile::coated_cmyk().to_icc();
    let psd = with_icc(
        flat_psd(8, CMYK, 4, 1, 1, &[&[10], &[20], &[30], &[40]]),
        &profile,
    );
    let options = OpenOptions {
        policy: Policy::Preserve,
        cmyk_policy: Some(Policy::Off),
        working_cmyk: Some(profile.clone()),
        conversion: conversion(),
        ..OpenOptions::default()
    };
    let doc = read_psd_with_options(&psd, &options).expect("reads");
    assert_eq!(resource_1039(&doc), None);
    assert!(doc.source.original_profile().is_none());
}

#[test]
fn open_gray_policy_preserve_over_rgb_convert() {
    let icc = Profile::gray_gamma18().to_icc();
    let doc = read_psd_with_options(&gray_psd(Some(&icc)), &gray_options(Policy::Preserve))
        .expect("reads");
    assert_eq!(gray_values(&doc), VALUES);
    assert_eq!(
        doc.source.working_profile().as_deref(),
        Some(icc.as_slice())
    );
}

#[test]
fn open_single_policy_applies_to_gray() {
    let icc = Profile::gray_gamma18().to_icc();
    let options = OpenOptions {
        policy: Policy::Off,
        ..OpenOptions::default()
    };
    let doc = read_psd_with_options(&gray_psd(Some(&icc)), &options).expect("reads");
    assert_eq!(resource_1039(&doc), None);
    assert!(doc.source.working_profile().is_none());
}

#[test]
fn gray_open_preserve_keeps_profile() {
    let icc = Profile::gray_gamma18().to_icc();
    let doc = read_psd_with_options(&gray_psd(Some(&icc)), &gray_options(Policy::Preserve))
        .expect("reads");
    assert_eq!(gray_values(&doc), VALUES);
    assert_eq!(resource_1039(&doc).as_deref(), Some(icc.as_slice()));
    assert!(doc.source.original_profile().is_none());
}

#[test]
fn gray_open_convert_matches_lcms2() {
    let icc = Profile::gray_gamma18().to_icc();
    let doc = read_psd_with_options(&gray_psd(Some(&icc)), &gray_options(Policy::Convert))
        .expect("reads");
    let expected = lcms(&Profile::gray_gamma18(), &Profile::gray_gamma22(), &VALUES);
    within_one(&gray_values(&doc), &expected);
    assert_ne!(gray_values(&doc), VALUES);
    let tagged = doc.source.working_profile().clone().expect("working Gray");
    assert_eq!(description(&tagged).as_deref(), Some("Gray Gamma 2.2"));
    let tag = resource_1039(&doc).expect("1039");
    assert_eq!(description(&tag).as_deref(), Some("Gray Gamma 2.2"));
    assert_eq!(
        doc.source.original_profile().as_deref(),
        Some(icc.as_slice())
    );
}

#[test]
fn gray_open_convert_16_converts_native() {
    let samples: [u16; 4] = [0, 16_384, 32_768, 60_000];
    let bytes: Vec<u8> = samples.iter().flat_map(|v| v.to_be_bytes()).collect();
    let icc = Profile::gray_gamma18().to_icc();
    let psd = with_icc(flat_psd(16, GRAY, 1, 4, 1, &[&bytes]), &icc);
    let doc = read_psd_with_options(&psd, &gray_options(Policy::Convert)).expect("reads");
    let options = conversion();
    let expected = pictura_color::convert_space_16(
        &Profile::gray_gamma18(),
        &Profile::gray_gamma22(),
        &samples,
        options.intent,
        options.black_point_compensation,
    )
    .expect("16-bit conversion");
    let store = doc.source.planes().clone().expect("16-bit store");
    let Samples::U16(values) = &store.samples else {
        panic!("a 16-bit store");
    };
    for (actual, expected) in values[..4].iter().zip(&expected) {
        assert!(
            (i32::from(*actual) - i32::from(*expected)).abs() <= 257,
            "{actual} vs {expected}"
        );
    }
    assert_ne!(values[1], samples[1]);
}

#[test]
fn gray_open_off_drops_profile() {
    let icc = Profile::gray_gamma18().to_icc();
    let doc =
        read_psd_with_options(&gray_psd(Some(&icc)), &gray_options(Policy::Off)).expect("reads");
    assert_eq!(gray_values(&doc), VALUES);
    assert_eq!(resource_1039(&doc), None);
    assert!(doc.source.working_profile().is_none());
    assert!(doc.source.original_profile().is_none());
}

#[test]
fn gray_open_untagged_stays_untagged() {
    let doc =
        read_psd_with_options(&gray_psd(None), &gray_options(Policy::Convert)).expect("reads");
    assert_eq!(gray_values(&doc), VALUES);
    assert_eq!(resource_1039(&doc), None);
    assert!(doc.source.working_profile().is_none());
}

fn tagged_gray_document(icc: &[u8]) -> Document {
    read_psd_with_options(&gray_psd(Some(icc)), &gray_options(Policy::Preserve)).expect("reads")
}

#[test]
fn assign_gray_profile_keeps_pixels() {
    let mut doc = tagged_gray_document(&Profile::gray_gamma22().to_icc());
    let s_gray = Profile::s_gray();
    assert!(crate::assign_gray_profile(&mut doc, Some(&s_gray)));
    assert_eq!(gray_values(&doc), VALUES);
    assert_eq!(
        doc.source.working_profile().as_deref(),
        Some(s_gray.to_icc().as_slice())
    );
    assert_eq!(resource_1039(&doc), Some(s_gray.to_icc()));
    assert!(!crate::assign_gray_profile(
        &mut doc,
        Some(&Profile::srgb())
    ));
    assert!(crate::assign_gray_profile(&mut doc, None));
    assert_eq!(resource_1039(&doc), None);
    assert!(doc.source.working_profile().is_none());
}

#[test]
fn convert_gray_document_matches_lcms2() {
    let icc = Profile::gray_gamma22().to_icc();
    let psd = with_icc(layered_psd(GRAY, 1, &[&[128]], &[(0, &[128])]), &icc);
    let mut doc = read_psd_with_options(&psd, &gray_options(Policy::Preserve)).expect("reads");
    let dst = Profile::gray_gamma18();
    assert!(crate::convert_gray_document_with(
        &mut doc,
        &dst,
        None,
        conversion()
    ));
    let expected = lcms(&Profile::gray_gamma22(), &dst, &[128]);
    within_one(&doc.composite.data[..1], &expected);
    let layer = doc.layers.iter().last().expect("layer");
    let channel = layer.channels().iter().find(|c| c.id == 0).expect("gray");
    within_one(&channel.data, &expected);
    assert_eq!(
        doc.source.working_profile().as_deref(),
        Some(dst.to_icc().as_slice())
    );
}

#[test]
fn convert_gray_refuses_rgb_destination() {
    let mut doc = tagged_gray_document(&Profile::gray_gamma22().to_icc());
    let before = doc.clone();
    assert!(!crate::convert_gray_document_with(
        &mut doc,
        &Profile::srgb(),
        None,
        conversion()
    ));
    assert_eq!(gray_values(&doc), gray_values(&before));
    assert_eq!(
        doc.source.working_profile(),
        before.source.working_profile()
    );
}

fn display_of(doc: &Document, working: Option<&[u8]>) -> Vec<u8> {
    let buf = PixelBuffer {
        width: 4,
        height: 1,
        channels: 3,
        data: VALUES.repeat(3).into(),
    };
    crate::gray_display_buffer(doc, &buf, working).data.to_vec()
}

#[test]
fn gray_display_uses_document_profile() {
    let doc = tagged_gray_document(&Profile::gray_gamma18().to_icc());
    let shown = display_of(&doc, None);
    let expected = lcms(&Profile::gray_gamma18(), &Profile::s_gray(), &VALUES);
    for plane in shown.chunks(4) {
        within_one(plane, &expected);
    }
    assert_ne!(&shown[..4], VALUES);
    assert_eq!(gray_values(&doc), VALUES);
}

#[test]
fn gray_display_uses_registered_working_gray() {
    let doc =
        read_psd_with_options(&gray_psd(None), &gray_options(Policy::Preserve)).expect("reads");
    let working = Profile::gray_gamma18().to_icc();
    let shown = display_of(&doc, Some(&working));
    let expected = lcms(&Profile::gray_gamma18(), &Profile::s_gray(), &VALUES);
    within_one(&shown[..4], &expected);
    assert_eq!(display_of(&doc, None), VALUES.repeat(3));
}

#[test]
fn gray_display_maps_a_flat_gray_plane() {
    // A flat document's stored composite is one gray plane; the canvas crops
    // it directly, so the one-plane buffer must map too.
    let doc = tagged_gray_document(&Profile::gray_gamma18().to_icc());
    let plane = PixelBuffer {
        width: 4,
        height: 1,
        channels: 1,
        data: VALUES.to_vec().into(),
    };
    let shown = crate::display_to_srgb(&doc, &plane);
    let expected = lcms(&Profile::gray_gamma18(), &Profile::s_gray(), &VALUES);
    assert_eq!(shown.channels, 1);
    within_one(&shown.data[..], &expected);
}

#[test]
fn file_srgb_leaves_gray_samples() {
    let doc = tagged_gray_document(&Profile::gray_gamma18().to_icc());
    let plane = PixelBuffer {
        width: 4,
        height: 1,
        channels: 3,
        data: VALUES.repeat(3).into(),
    };
    assert_eq!(
        &crate::buffer_to_srgb(&doc, &plane).data[..],
        &VALUES.repeat(3)[..]
    );
    assert_ne!(&crate::display_to_srgb(&doc, &plane).data[..4], &VALUES[..]);
}

fn plate_document(sample: u8) -> Document {
    let mut doc = Document::new(3, 1, ColorMode::Rgb, BitDepth::Eight);
    doc.channels.push(Channel {
        id: 0,
        data: vec![255, sample, 0].into(),
    });
    set_display_info(
        &mut doc,
        &[ChannelDisplayInfo {
            color_space: 0,
            components: [0; 4],
            opacity: 100,
            mode: SPOT_CHANNEL_MODE,
        }],
    );
    doc
}

#[test]
fn dot_gain_darkens_plate_preview() {
    let doc = plate_document(128);
    let heavy = crate::dot_gain_lookup(&Profile::dot_gain(30.0)).expect("30%");
    let light = crate::dot_gain_lookup(&Profile::dot_gain(10.0)).expect("10%");
    let heavy_preview = crate::multichannel_preview_with(&doc, Some(&heavy));
    let light_preview = crate::multichannel_preview_with(&doc, Some(&light));
    assert!(heavy_preview.data[1] < light_preview.data[1]);
    assert_eq!(heavy_preview.data[0], light_preview.data[0]);
    assert_eq!(heavy_preview.data[2], light_preview.data[2]);
    assert_eq!(doc.channels[0].data.to_vec(), vec![255, 128, 0]);
}

#[test]
fn unregistered_spot_preview_is_identity() {
    let doc = plate_document(128);
    let plain = crate::multichannel_preview_with(&doc, None);
    assert_eq!(plain.data.to_vec()[..3], [255, 128, 0]);
    assert_eq!(crate::registered_dot_gain(), None);
    assert_eq!(crate::multichannel_preview(&doc).data, plain.data);
}
