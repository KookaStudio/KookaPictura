//! An embedded smart-object source renders through a CMYK document's profile (#1964).

use super::placed_mode::{
    cmyk_place, coated_red, no_dither, save_and_reopen, shown_rgb, stored_rgb, RED,
};
use super::*;

/// A 2×2 RGB PSD of opaque pure red.
fn red_psd() -> Vec<u8> {
    pictura_codec::write_psd(&Document::from_rgba("red", 2, 2, &RED.repeat(4))).expect("writes")
}

/// A white 2×2 document, converted to CMYK with the coated profile when `cmyk`.
fn white_doc(cmyk: bool) -> Document {
    let mut doc = Document::from_rgba("Layer 1", 2, 2, &[[255, 255, 255, 255]; 4].concat());
    if cmyk {
        convert_to_coated(&mut doc);
    }
    doc
}

fn convert_to_coated(doc: &mut Document) {
    crate::convert_mode_with_profiles(
        doc,
        ColorMode::Cmyk,
        Some(&pictura_codec::Profile::coated_cmyk()),
        None,
        no_dither(),
    )
    .expect("converts");
}

/// Place the red PSD the way File > Place's native branch does.
fn place_red_psd(doc: &mut Document) -> String {
    let path = crate::place_smart_object(doc, "red", &red_psd()).expect("places");
    crate::fit_smart_object_to_canvas(doc, &path);
    path
}

// [pcg_psd_mapped]
#[test]
fn placed_psd_in_cmyk_shows_the_profile_colour() {
    let mut doc = white_doc(true);
    let path = place_red_psd(&mut doc);
    assert_eq!(shown_rgb(&doc), coated_red());
    assert_eq!(
        shown_rgb(&doc),
        shown_rgb(&cmyk_place(&RED.repeat(4))),
        "a PSD shows what the same raster shows"
    );
    assert_eq!(
        crate::smart_object_source_bytes(&doc, &path).expect("payload"),
        red_psd(),
        "the embedded bytes are the file's"
    );
}

// [pcg_psd_reopen]
#[test]
fn placed_cmyk_psd_survives_reopen() {
    let mut doc = white_doc(true);
    place_red_psd(&mut doc);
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

// [pcg_convert_maps_source]
#[test]
fn cmyk_conversion_maps_an_existing_smart_source() {
    let mut doc = white_doc(false);
    place_red_psd(&mut doc);
    assert_eq!(shown_rgb(&doc), [255, 0, 0], "RGB shows the source colour");
    convert_to_coated(&mut doc);
    assert_eq!(shown_rgb(&doc), coated_red());
}

// [pcg_profile_change]
#[test]
fn a_cmyk_profile_change_rerenders_the_source() {
    let mut doc = white_doc(true);
    place_red_psd(&mut doc);
    assert_eq!(shown_rgb(&doc), coated_red());
    pictura_codec::remove_document_profile(&mut doc);
    let naive = {
        let mut reference = Document::from_rgba("red", 1, 1, &RED);
        crate::convert_mode(&mut reference, ColorMode::Cmyk).expect("converts");
        shown_rgb(&reference)
    };
    assert_ne!(
        naive,
        coated_red(),
        "the naive rule differs from the profile"
    );
    assert_eq!(shown_rgb(&doc), naive);
}

// [pcg_native_match]
#[test]
fn matching_cmyk_psd_keeps_open_colour() {
    let mut red = Document::from_rgba("red", 2, 2, &RED.repeat(4));
    convert_to_coated(&mut red);
    let bytes = pictura_codec::write_psd(&crate::save_view(&red)).unwrap();
    let options = pictura_codec::OpenOptions {
        conversion: no_dither(),
        ..Default::default()
    };
    let opened = pictura_codec::read_psd_with_options(&bytes, &options).unwrap();
    let expected = shown_rgb(&opened);
    assert_eq!(stored_rgb(&opened), expected);

    let mut host = white_doc(true);
    let path = crate::place_smart_object(&mut host, "red", &bytes).unwrap();
    crate::fit_smart_object_to_canvas(&mut host, &path);
    assert_eq!(shown_rgb(&host), expected);
    assert_eq!(
        crate::smart_object_source_bytes(&host, &path).unwrap(),
        bytes
    );
    for _ in 0..2 {
        host = save_and_reopen(&host);
        assert_eq!(
            crate::smart_object_source_bytes(&host, &path).unwrap(),
            bytes
        );
        assert_eq!(shown_rgb(&host), expected);
        assert_eq!(stored_rgb(&host), expected);
    }
}

// [pcg_native_cross]
#[test]
fn untagged_cmyk_psd_maps_to_coated_host() {
    let mut red = Document::from_rgba("red", 2, 2, &RED.repeat(4));
    crate::convert_mode(&mut red, ColorMode::Cmyk).unwrap();
    let bytes = pictura_codec::write_psd(&crate::save_view(&red)).unwrap();
    let mut host = white_doc(true);
    crate::place_smart_object(&mut host, "red", &bytes).unwrap();
    let expected = coated_red();
    assert_eq!(shown_rgb(&host), expected);
    let reopened = save_and_reopen(&host);
    assert_eq!(shown_rgb(&reopened), expected);
    assert_eq!(stored_rgb(&reopened), expected);
}
