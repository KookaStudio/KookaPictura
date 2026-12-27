//! A placed or pasted RGBA raster follows the document's colour mode (#806, #1960).

use super::*;
use crate::{composite_rgba, convert_mode, save_view};

pub(super) const RED: [u8; 4] = [255, 0, 0, 255];

fn doc_in(mode: ColorMode) -> Document {
    let mut doc = Document::from_rgba("Layer 1", 2, 2, &[[90, 90, 90, 255]; 4].concat());
    if mode != ColorMode::Rgb {
        convert_mode(&mut doc, mode).expect("converts");
    }
    doc
}

fn plane(layer: &Layer, id: i16) -> Vec<u8> {
    layer
        .channels()
        .iter()
        .find(|c| c.id == id)
        .map(|c| c.data.to_vec())
        .expect("channel")
}

fn ids(layer: &Layer) -> Vec<i16> {
    let mut ids: Vec<i16> = layer.channels().iter().map(|c| c.id).collect();
    ids.sort();
    ids
}

/// The first pixel's RGB in the planar composite.
pub(super) fn shown_rgb(doc: &Document) -> [u8; 3] {
    let shown = composite_rgba(doc);
    let n = shown.width as usize * shown.height as usize;
    [shown.data[0], shown.data[n], shown.data[2 * n]]
}

fn roundtrip(doc: &Document) -> Document {
    let bytes = pictura_codec::write_psd(&save_view(doc)).expect("writes");
    pictura_codec::read_psd(&bytes).expect("reads")
}

#[test]
fn placed_colour_in_grayscale_is_luma() {
    let mut doc = doc_in(ColorMode::Grayscale);
    let path = add_raster_layer_from_rgba(&mut doc, "red", 2, 2, &RED.repeat(4));
    assert_eq!(path, "1");
    let layer = &doc.layers[1];
    assert_eq!(ids(layer), vec![-1, 0], "one gray plane plus alpha");
    assert_eq!(plane(layer, 0), vec![76; 4], "Rec. 601 luma of red");
    assert_eq!(plane(layer, -1), vec![255; 4]);
    assert_eq!(
        shown_rgb(&doc),
        [76, 76, 76],
        "renders luminance, not red-as-gray"
    );
}

#[test]
fn placed_gray_values_survive_grayscale() {
    let mut doc = doc_in(ColorMode::Grayscale);
    let rgba: Vec<u8> = [0u8, 1, 128, 255]
        .iter()
        .flat_map(|&v| [v, v, v, 255])
        .collect();
    add_raster_layer_from_rgba(&mut doc, "neutral", 2, 2, &rgba);
    assert_eq!(plane(&doc.layers[1], 0), vec![0, 1, 128, 255]);
}

#[test]
fn placed_colour_in_rgb_keeps_rgb_planes() {
    let mut doc = doc_in(ColorMode::Rgb);
    let rgba = [10, 20, 30, 40].repeat(4);
    add_raster_layer_from_rgba(&mut doc, "rgb", 2, 2, &rgba);
    let layer = &doc.layers[1];
    assert_eq!(ids(layer), vec![-1, 0, 1, 2]);
    assert_eq!(plane(layer, 0), vec![10; 4]);
    assert_eq!(plane(layer, 1), vec![20; 4]);
    assert_eq!(plane(layer, 2), vec![30; 4]);
    assert_eq!(plane(layer, -1), vec![40; 4]);
}

#[test]
fn grayscale_smart_object_payload_embeds_luma() {
    let payload = raster_smart_object_payload(
        ColorMode::Grayscale,
        BitDepth::Eight,
        "red",
        2,
        2,
        &RED.repeat(4),
    )
    .expect("payload");
    let embedded = pictura_codec::read_psd(&payload).expect("reads");
    assert_eq!(embedded.mode, ColorMode::Grayscale);
    assert_eq!(plane(&embedded.layers[0], 0), vec![76; 4]);
    assert_eq!(&embedded.composite.data[..4], &[76; 4]);
}

#[test]
fn placed_colour_in_grayscale_saves_luma() {
    let mut doc = doc_in(ColorMode::Grayscale);
    add_raster_layer_from_rgba(&mut doc, "red", 2, 2, &RED.repeat(4));
    let reopened = roundtrip(&doc);
    assert_eq!(reopened.mode, ColorMode::Grayscale);
    assert_eq!(plane(&reopened.layers[1], 0), vec![76; 4]);
}

/// CMYK and Lab layers keep RGB working planes, so a placed colour shows as
/// itself and is encoded into the document's plates at save.
fn assert_encoded_mode_places_colour(mode: ColorMode) {
    let mut doc = doc_in(mode);
    add_raster_layer_from_rgba(&mut doc, "red", 2, 2, &RED.repeat(4));
    let layer = &doc.layers[1];
    assert_eq!(ids(layer), vec![-1, 0, 1, 2], "{mode:?} working planes");
    assert_eq!(
        shown_rgb(&doc),
        [255, 0, 0],
        "{mode:?} shows the placed colour"
    );

    let reopened = roundtrip(&doc);
    assert_eq!(
        reopened.source.mode(),
        Some(mode),
        "{mode:?} reopens in its mode"
    );
    let placed = &reopened.layers[1];
    let decoded = [
        plane(placed, 0)[0],
        plane(placed, 1)[0],
        plane(placed, 2)[0],
    ];
    assert!(
        decoded[0] > 200 && decoded[1] < 60 && decoded[2] < 60,
        "{mode:?} plates decode to red, got {decoded:?}"
    );
}

#[test]
fn placed_colour_in_cmyk_encodes_on_save() {
    assert_encoded_mode_places_colour(ColorMode::Cmyk);
}

#[test]
fn placed_colour_in_lab_encodes_on_save() {
    assert_encoded_mode_places_colour(ColorMode::Lab);
}

/// The conversion options the Place mapping uses: no dither.
pub(super) fn no_dither() -> pictura_codec::ConversionOptions {
    pictura_codec::ConversionOptions {
        dither: false,
        ..Default::default()
    }
}

fn coated_document() -> Document {
    let profile = pictura_codec::Profile::coated_cmyk();
    let mut doc = Document::from_rgba("Layer 1", 2, 2, &[[255, 255, 255, 255]; 4].concat());
    crate::convert_mode_with_profiles(
        &mut doc,
        ColorMode::Cmyk,
        Some(&profile),
        None,
        Default::default(),
    )
    .expect("converts");
    doc
}

/// File > Place into a document converted to CMYK with the coated profile (#1958).
pub(super) fn cmyk_place(rgba: &[u8]) -> Document {
    let mut doc = coated_document();
    crate::record_placed_cmyk(&mut doc, rgba);
    let payload =
        raster_smart_object_payload(doc.mode, doc.depth, "red", 2, 2, rgba).expect("payload");
    let path = crate::place_embedded_raster(&mut doc, "red", 2, 2, payload).expect("places");
    crate::fit_smart_object_to_canvas(&mut doc, &path);
    doc
}

/// Pure red's colour through the coated profile, as the mode conversion maps it.
pub(super) fn coated_red() -> [u8; 3] {
    let mut doc = Document::from_rgba("red", 1, 1, &RED);
    crate::convert_mode_with_profiles(
        &mut doc,
        ColorMode::Cmyk,
        Some(&pictura_codec::Profile::coated_cmyk()),
        None,
        no_dither(),
    )
    .expect("converts");
    shown_rgb(&doc)
}

// [pcg_cmyk_mapped]
#[test]
fn placed_red_in_cmyk_shows_the_profile_colour() {
    let doc = cmyk_place(&RED.repeat(4));
    let expected = coated_red();
    assert_ne!(expected, [255, 0, 0], "pure red is out of the coated gamut");
    assert_eq!(shown_rgb(&doc), expected);
    let shown = composite_rgba(&doc);
    let n = shown.width as usize * shown.height as usize;
    assert_eq!(&shown.data[3 * n..4 * n], &[255; 4], "alpha unchanged");
    let payload = crate::smart_object_source_bytes(&doc, "1").expect("payload");
    let embedded = pictura_codec::read_psd(&payload).expect("reads");
    assert_eq!(
        [
            embedded.composite.data[0],
            embedded.composite.data[4],
            embedded.composite.data[8]
        ],
        [255, 0, 0],
        "the embedded pixels keep the placed colour (#1964)"
    );
}

/// Save `doc` as PSD the way the app does and read it back without dither.
pub(super) fn save_and_reopen(doc: &Document) -> Document {
    let mut doc = doc.clone();
    doc.composite
        .replace(composite_rgba(&doc))
        .expect("valid composite");
    let bytes = pictura_codec::write_psd(&save_view(&doc)).expect("writes");
    let options = pictura_codec::OpenOptions {
        conversion: no_dither(),
        ..Default::default()
    };
    let reopened = pictura_codec::read_psd_with_options(&bytes, &options).expect("reads");
    assert_eq!(reopened.source.mode(), Some(ColorMode::Cmyk));
    reopened
}

/// The first pixel of the composite the file stored.
pub(super) fn stored_rgb(doc: &Document) -> [u8; 3] {
    let n = (doc.width * doc.height) as usize;
    [
        doc.composite.data[0],
        doc.composite.data[n],
        doc.composite.data[2 * n],
    ]
}

// [pcg_cmyk_reopen]
#[test]
fn placed_cmyk_colour_survives_reopen() {
    let doc = cmyk_place(&RED.repeat(4));
    let before = shown_rgb(&doc);
    assert!(
        !doc.source.cmyk_encodings().is_empty(),
        "the mapping is recorded"
    );
    let reopened = save_and_reopen(&doc);
    assert_eq!(shown_rgb(&reopened), before, "a fresh composite matches");
    assert_eq!(
        stored_rgb(&reopened),
        before,
        "the stored composite matches"
    );
}

// [pcg_cmyk_resave]
#[test]
fn placed_cmyk_colour_survives_a_second_save() {
    let doc = cmyk_place(&RED.repeat(4));
    let before = shown_rgb(&doc);
    let twice = save_and_reopen(&save_and_reopen(&doc));
    assert_eq!(stored_rgb(&twice), before);
    assert_eq!(shown_rgb(&twice), before);
}

// [pcg_other_modes]
#[test]
fn placed_red_outside_cmyk_is_unchanged() {
    for mode in [ColorMode::Rgb, ColorMode::Lab] {
        let mut doc = doc_in(mode);
        crate::record_placed_cmyk(&mut doc, &RED.repeat(4));
        assert!(
            doc.source.cmyk_encodings().is_empty(),
            "{mode:?} records nothing"
        );
        let payload = raster_smart_object_payload(doc.mode, doc.depth, "red", 2, 2, &RED.repeat(4))
            .expect("payload");
        crate::place_embedded_raster(&mut doc, "red", 2, 2, payload).expect("places");
        assert_eq!(shown_rgb(&doc), [255, 0, 0], "{mode:?}");
    }
}

/// A full-coverage clip of `rgba` at the canvas origin.
fn clip(rgba: &[u8]) -> crate::Clip {
    crate::Clip::from_rgba(2, 2, rgba.to_vec()).expect("clip")
}

#[test]
fn pasted_colour_in_grayscale_is_luma() {
    let mut doc = doc_in(ColorMode::Grayscale);
    let path = crate::paste_clip(
        &mut doc,
        "0",
        &clip(&RED.repeat(4)),
        (0, 0),
        crate::PasteMode::Plain,
        None,
    );
    assert_eq!(path, "1");
    let layer = &doc.layers[1];
    assert_eq!(ids(layer), vec![-1, 0], "one gray plane plus alpha");
    assert_eq!(plane(layer, 0), vec![76; 4], "Rec. 601 luma of red");
    assert_eq!(plane(layer, -1), vec![255; 4]);
    assert_eq!(
        shown_rgb(&doc),
        [76, 76, 76],
        "renders luminance, not red-as-gray"
    );
}

#[test]
fn grayscale_copy_and_paste_keeps_its_values() {
    let mut doc = doc_in(ColorMode::Grayscale);
    let copied = crate::copy_layer(&doc, "0", None).expect("copies");
    crate::paste_clip(
        &mut doc,
        "0",
        &copied,
        (0, 0),
        crate::PasteMode::Plain,
        None,
    );
    assert_eq!(ids(&doc.layers[1]), vec![-1, 0]);
    assert_eq!(plane(&doc.layers[1], 0), plane(&doc.layers[0], 0));
}

#[test]
fn paste_into_grayscale_keeps_the_selection_mask() {
    let mut doc = doc_in(ColorMode::Grayscale);
    let sel: pictura_core::Plane<u8> = vec![255, 0, 0, 0].into();
    let coverage = pictura_core::Coverage::for_canvas(&sel, 2, 2).expect("coverage");
    let path = crate::paste_clip(
        &mut doc,
        "0",
        &clip(&RED.repeat(4)),
        (0, 0),
        crate::PasteMode::Into,
        Some(&coverage),
    );
    assert_eq!(path, "1");
    let layer = &doc.layers[1];
    assert_eq!(ids(layer), vec![-1, 0]);
    assert_eq!(plane(layer, 0), vec![76; 4]);
    let mask = layer.mask.as_ref().expect("mask");
    assert_eq!(mask.data.as_deref(), Some(&sel[..]));
}

#[test]
fn pasted_colour_in_rgb_keeps_rgb_planes() {
    let mut doc = doc_in(ColorMode::Rgb);
    crate::paste_clip(
        &mut doc,
        "0",
        &clip(&[10, 20, 30, 40].repeat(4)),
        (0, 0),
        crate::PasteMode::Plain,
        None,
    );
    let layer = &doc.layers[1];
    assert_eq!(ids(layer), vec![-1, 0, 1, 2]);
    assert_eq!(plane(layer, 0), vec![10; 4]);
    assert_eq!(plane(layer, 1), vec![20; 4]);
    assert_eq!(plane(layer, 2), vec![30; 4]);
    assert_eq!(plane(layer, -1), vec![40; 4]);
}

// [paste_cmyk_reopen]
#[test]
fn pasted_cmyk_colour_survives_reopen() {
    let mut doc = coated_document();
    let expected = coated_red();
    assert_ne!(expected, [255, 0, 0]);
    let path = crate::paste_clip(
        &mut doc,
        "0",
        &clip(&RED.repeat(4)),
        (0, 0),
        crate::PasteMode::Plain,
        None,
    );
    assert_eq!(path, "1");
    assert_eq!(shown_rgb(&doc), expected);
    assert!(doc.source.cmyk_encodings().get(expected).is_some());
    let reopened = save_and_reopen(&doc);
    assert_eq!(shown_rgb(&reopened), expected);
    assert_eq!(stored_rgb(&reopened), expected);
}

// [paste_cmyk_masks]
#[test]
fn pasted_cmyk_preserves_alpha_and_masks() {
    let mut copied = clip(&[255, 0, 0, 128].repeat(4));
    copied.mask = vec![255, 128, 0, 255];
    let sel: pictura_core::Plane<u8> = vec![255, 0, 0, 0].into();
    let coverage = pictura_core::Coverage::for_canvas(&sel, 2, 2).expect("coverage");
    let expected = coated_red();
    for (mode, mask) in [
        (crate::PasteMode::Into, [255, 0, 0, 0]),
        (crate::PasteMode::Outside, [0, 255, 255, 255]),
    ] {
        let mut doc = coated_document();
        let path = crate::paste_clip(&mut doc, "0", &copied, (0, 0), mode, Some(&coverage));
        assert_eq!(path, "1");
        let layer = &doc.layers[1];
        for (id, value) in expected.into_iter().enumerate() {
            assert_eq!(plane(layer, id as i16), vec![value; 4]);
        }
        assert_eq!(plane(layer, -1), vec![128, 64, 0, 128]);
        let actual = layer.mask.as_ref().expect("mask");
        assert_eq!(actual.data.as_deref(), Some(&mask[..]));
    }
}

// [paste_cmyk_other]
#[test]
fn pasted_red_outside_cmyk_is_unchanged() {
    for mode in [ColorMode::Rgb, ColorMode::Lab] {
        let mut doc = doc_in(mode);
        let path = crate::paste_clip(
            &mut doc,
            "0",
            &clip(&RED.repeat(4)),
            (0, 0),
            crate::PasteMode::Plain,
            None,
        );
        assert_eq!(path, "1");
        assert_eq!(shown_rgb(&doc), [255, 0, 0], "{mode:?}");
        assert!(doc.source.cmyk_encodings().is_empty());
    }
}

fn paste_at_origin(doc: &mut Document, path: &str, clip: &crate::Clip) -> String {
    let created = crate::paste_clip(doc, path, clip, (0, 0), crate::PasteMode::Plain, None);
    assert!(!created.is_empty());
    created
}

// [paste_cmyk_same]
#[test]
fn matching_cmyk_copies_keep_colour_and_plates() {
    let mut doc = coated_document();
    let mut path = paste_at_origin(&mut doc, "0", &clip(&RED.repeat(4)));
    let expected = coated_red();
    let plates = doc.source.cmyk_encodings().get(expected).unwrap();
    for _ in 0..2 {
        let copied = crate::copy_layer(&doc, &path, None).unwrap();
        path = paste_at_origin(&mut doc, &path, &copied);
        assert_eq!(shown_rgb(&doc), expected);
    }
    for copied in [
        crate::copy_layer(&doc, &path, None).unwrap(),
        crate::copy_merged(&doc, &composite_rgba(&doc), None).unwrap(),
        crate::copy_merged_region(&doc, None, |_| composite_rgba(&doc)).unwrap(),
    ] {
        let mut destination = coated_document();
        paste_at_origin(&mut destination, "0", &copied);
        assert_eq!(shown_rgb(&destination), expected);
        assert_eq!(
            destination.source.cmyk_encodings().get(expected),
            Some(plates)
        );
        let reopened = save_and_reopen(&destination);
        assert_eq!(shown_rgb(&reopened), expected);
        assert_eq!(stored_rgb(&reopened), expected);
    }
}

// [paste_cmyk_same]
#[test]
fn matching_cmyk_copy_crops_retained_plates() {
    let mut doc = coated_document();
    let mut rgba = [255; 16];
    rgba[12..].copy_from_slice(&RED);
    paste_at_origin(&mut doc, "0", &clip(&rgba));
    let source = save_and_reopen(&doc);
    let selection = pictura_core::Plane::from(vec![0, 0, 0, 255]);
    let coverage = pictura_core::Coverage::for_canvas(&selection, 2, 2).unwrap();
    let copied = crate::copy_layer(&source, "1", Some(&coverage)).unwrap();
    let mut destination = coated_document();
    paste_at_origin(&mut destination, "0", &copied);
    let expected = coated_red();
    assert_eq!(shown_rgb(&destination), expected);
    let reopened = save_and_reopen(&destination);
    assert_eq!(shown_rgb(&reopened), expected);
    assert_eq!(stored_rgb(&reopened), expected);
    let original = source.layers[1].source_channels.as_ref().unwrap();
    let pasted = reopened.layers[1].source_channels.as_ref().unwrap();
    for id in 0..4 {
        let plate = |store: &pictura_core::SourceChannels| {
            store
                .retained_channel(store.rect, store.depth, id)
                .unwrap()
                .narrow_to_u8()
        };
        assert_eq!(plate(pasted), [plate(original)[3]]);
    }
}

// [paste_cmyk_cross]
#[test]
fn different_cmyk_profiles_map_to_destination() {
    let mut source = doc_in(ColorMode::Cmyk);
    let path = paste_at_origin(&mut source, "0", &clip(&RED.repeat(4)));
    assert_eq!(shown_rgb(&source), [255, 0, 0]);
    let copied = crate::copy_layer(&source, &path, None).unwrap();
    let mut destination = coated_document();
    paste_at_origin(&mut destination, "0", &copied);
    let expected = coated_red();
    assert_eq!(shown_rgb(&destination), expected);
    assert!(destination.source.cmyk_encodings().get(expected).is_some());
    assert_eq!(shown_rgb(&save_and_reopen(&destination)), expected);
}
