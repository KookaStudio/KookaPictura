//! A placed RGBA raster follows the document's colour mode (#806).

use super::*;
use crate::{composite_rgba, convert_mode, save_view};

const RED: [u8; 4] = [255, 0, 0, 255];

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
fn shown_rgb(doc: &Document) -> [u8; 3] {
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
