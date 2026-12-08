//! Cross-document copies into another mode or depth, drop placement, and the
//! selected-pixels source (#1770).

use std::borrow::Cow;

use super::create::empty_group;
use super::tests::{doc_with, pixel_layer, rect};
use super::transfer::copy_path_to_document;
use super::transfer_convert::{conform_for_transfer, selection_transfer_source, transfer_refusal};
use super::transfer_place::{place_copies, DropPlacement};
use crate::document_ops::{
    convert_bit_depth, convert_mode, document_bit_depth, document_color_mode,
};
use pictura_codec::ConversionOptions;
use pictura_core::{BitDepth, ColorMode, Document, Layer, LayerMask, LayerStack, PsdRect, Samples};

fn red(name: &str) -> Layer {
    let mut layer = pixel_layer(name, 4, 4, 255);
    for channel in layer
        .channels_mut()
        .iter_mut()
        .filter(|c| matches!(c.id, 1 | 2))
    {
        channel.data = vec![0u8; 16].into();
    }
    layer
}

fn options() -> ConversionOptions {
    ConversionOptions {
        dither: false,
        ..Default::default()
    }
}

fn paths(list: &[&str]) -> Vec<String> {
    list.iter().map(|p| p.to_string()).collect()
}

/// Copy `src`'s `path` into `dst` through the conversion, on top.
fn transfer(src: &Document, path: &str, dst: &mut Document) -> String {
    let source =
        conform_for_transfer(src, &paths(&[path]), dst, None, options()).expect("converts");
    copy_path_to_document(&source.doc, &source.paths[0], dst, "").expect("copied")
}

fn channel(layer: &Layer, id: i16) -> Vec<u8> {
    layer
        .channels()
        .iter()
        .find(|c| c.id == id)
        .map(|c| c.data.to_vec())
        .expect("channel")
}

fn top(doc: &Document) -> &Layer {
    &doc.layers[doc.layers.len() - 1]
}

#[test]
fn transfer_same_mode_borrows_the_source() {
    let src = doc_with(vec![red("a")]);
    let dst = doc_with(vec![pixel_layer("b", 4, 4, 1)]);
    let source = conform_for_transfer(&src, &paths(&["0"]), &dst, None, options()).unwrap();
    assert!(matches!(source.doc, Cow::Borrowed(_)));
    assert_eq!(source.paths, paths(&["0"]));
}

#[test]
fn transfer_converts_rgb_into_grayscale() {
    let src = doc_with(vec![pixel_layer("base", 4, 4, 0), red("Red")]);
    let mut expected = src.clone();
    convert_mode(&mut expected, ColorMode::Grayscale).unwrap();
    let mut dst = doc_with(vec![pixel_layer("g", 4, 4, 9)]);
    convert_mode(&mut dst, ColorMode::Grayscale).unwrap();

    transfer(&src, "1", &mut dst);

    assert_eq!(document_color_mode(&dst), ColorMode::Grayscale);
    assert_eq!(dst.layers.len(), 2);
    assert_eq!(channel(top(&dst), 0), channel(&expected.layers[1], 0));
    assert_eq!(src.layers.len(), 2, "the source is untouched");
    assert_eq!(document_color_mode(&src), ColorMode::Rgb);
}

#[test]
fn transfer_converts_rgb_into_cmyk() {
    let src = doc_with(vec![red("Red")]);
    let mut dst = doc_with(vec![pixel_layer("c", 4, 4, 9)]);
    convert_mode(&mut dst, ColorMode::Cmyk).unwrap();

    transfer(&src, "0", &mut dst);

    assert_eq!(document_color_mode(&dst), ColorMode::Cmyk);
    let store = top(&dst).source_channels.as_ref().expect("a CMYK store");
    let colors = store
        .planes
        .iter()
        .filter(|(id, _)| (0..4).contains(id))
        .count();
    assert_eq!(colors, 4, "C, M, Y and K planes");
}

#[test]
fn transfer_widens_eight_bit_into_sixteen() {
    let src = doc_with(vec![pixel_layer("v", 4, 4, 100)]);
    let mut dst = doc_with(vec![pixel_layer("d", 4, 4, 9)]);
    convert_bit_depth(&mut dst, BitDepth::Sixteen).unwrap();

    transfer(&src, "0", &mut dst);

    assert_eq!(document_bit_depth(&dst), BitDepth::Sixteen);
    let store = top(&dst).source_channels.as_ref().expect("a 16-bit store");
    assert_eq!(store.depth, BitDepth::Sixteen);
    let (_, red) = store.planes.iter().find(|(id, _)| *id == 0).expect("red");
    match red {
        Samples::U16(values) => assert_eq!(values.to_vec(), vec![100 * 257; 16]),
        other => panic!("expected 16-bit samples, got {other:?}"),
    }
}

#[test]
fn transfer_tone_maps_thirty_two_bit_layers() {
    let mut src = doc_with(vec![pixel_layer("a", 4, 4, 40), pixel_layer("b", 4, 4, 80)]);
    convert_bit_depth(&mut src, BitDepth::ThirtyTwo).unwrap();
    let dst_before = doc_with(vec![pixel_layer("d", 4, 4, 9)]);
    let mut dst = dst_before.clone();

    let source =
        conform_for_transfer(&src, &paths(&["1", "0"]), &dst, None, options()).expect("converts");
    assert_eq!(source.doc.layers.len(), 1, "the tone map merges the copies");
    assert_eq!(source.paths, paths(&["0", "0"]));
    copy_path_to_document(&source.doc, "0", &mut dst, "").expect("copied");

    assert_eq!(dst.layers.len(), 2);
    assert_eq!(document_bit_depth(&dst), BitDepth::Eight);
    assert_eq!(
        channel(top(&dst), 0),
        vec![80; 16],
        "the opaque top layer shows"
    );
    assert_eq!(document_bit_depth(&src), BitDepth::ThirtyTwo);
}

#[test]
fn transfer_refuses_another_mode_into_indexed() {
    let src = doc_with(vec![red("Red")]);
    let mut dst = doc_with(vec![pixel_layer("i", 4, 4, 9)]);
    dst.source
        .set_encoding(Some(ColorMode::Indexed), Some([0; 768]))
        .unwrap();
    assert_eq!(transfer_refusal(&src, &dst), Some(ColorMode::Indexed));
    assert!(conform_for_transfer(&src, &paths(&["0"]), &dst, None, options()).is_err());
    assert_eq!(
        transfer_refusal(&dst, &dst),
        None,
        "the same mode still copies"
    );
}

fn small(name: &str, left: i32, top: i32) -> Layer {
    let mut layer = pixel_layer(name, 4, 4, 50);
    layer.rect = PsdRect {
        left,
        top,
        right: left + 4,
        bottom: top + 4,
    };
    layer
}

fn big(layers: Vec<Layer>) -> Document {
    let mut doc = Document::new(32, 32, ColorMode::Rgb, BitDepth::Eight);
    doc.layers = LayerStack::from_layers(layers);
    doc
}

#[test]
fn place_offset_moves_every_copied_node() {
    let mut group = empty_group("G");
    group.set_group_children(LayerStack::from_layers(vec![small("child", 1, 1)]));
    let mut doc = big(vec![small("stays", 0, 0), group, small("top", 2, 2)]);

    let moved = place_copies(
        &mut doc,
        &paths(&["1", "2"]),
        DropPlacement::Offset(16, 8),
        (4, 4),
    );

    assert_eq!(moved, (16, 8));
    assert_eq!(
        (
            doc.layers[1].children()[0].rect.left,
            doc.layers[1].children()[0].rect.top
        ),
        (17, 9)
    );
    assert_eq!((doc.layers[2].rect.left, doc.layers[2].rect.top), (18, 10));
    assert_eq!(doc.layers[0].rect.left, 0, "a node not copied stays");
}

#[test]
fn place_centre_centres_the_content_union() {
    let mut doc = big(vec![small("a", 0, 0)]);
    doc.layers[0].lock =
        pictura_core::LockFlags::default().with(pictura_core::LockFlags::POSITION, true);

    assert_eq!(
        place_copies(&mut doc, &paths(&["0"]), DropPlacement::Centre, (4, 4)),
        (14, 14)
    );
    assert_eq!((doc.layers[0].rect.left, doc.layers[0].rect.top), (14, 14));
}

#[test]
fn place_shift_keeps_a_same_size_position() {
    let mut same = big(vec![small("a", 3, 5)]);
    assert_eq!(
        place_copies(
            &mut same,
            &paths(&["0"]),
            DropPlacement::CentreUnlessSameSize,
            (32, 32)
        ),
        (0, 0)
    );
    assert_eq!(same.layers[0].rect.left, 3);
    let mut other = big(vec![small("a", 3, 5)]);
    place_copies(
        &mut other,
        &paths(&["0"]),
        DropPlacement::CentreUnlessSameSize,
        (8, 8),
    );
    assert_eq!(
        (other.layers[0].rect.left, other.layers[0].rect.top),
        (14, 14)
    );
}

fn coverage_over(doc: &Document, keep: impl Fn(usize, usize) -> bool) -> pictura_core::Coverage {
    let (w, h) = (doc.width as usize, doc.height as usize);
    let data: Vec<u8> = (0..w * h)
        .map(|i| if keep(i % w, i / w) { 255 } else { 0 })
        .collect();
    LayerMask {
        rect: rect(w as i32, h as i32),
        data: Some(data.into()),
        ..Default::default()
    }
    .edit_coverage()
    .expect("valid mask geometry")
}

#[test]
fn selection_source_keeps_only_the_selected_pixels() {
    let mut src = big(vec![pixel_layer("Red", 32, 32, 200)]);
    src.layers[0].rect = rect(32, 32);
    let coverage = coverage_over(&src, |x, y| (2..6).contains(&x) && (2..6).contains(&y));

    let scratch = selection_transfer_source(&src, "0", &coverage).expect("pixels selected");

    assert_eq!(scratch.layers.len(), 1);
    let layer = &scratch.layers[0];
    assert_eq!(
        layer.rect,
        PsdRect {
            left: 2,
            top: 2,
            right: 6,
            bottom: 6
        }
    );
    assert_eq!(channel(layer, 0), vec![200; 16]);
    assert_eq!(channel(layer, -1), vec![255; 16]);
    assert_eq!(src.layers[0].rect, rect(32, 32), "the source is untouched");
}

#[test]
fn selection_source_refuses_transparent_pixels() {
    let mut src = big(vec![pixel_layer("Clear", 32, 32, 0)]);
    src.layers[0].rect = rect(32, 32);
    for c in src.layers[0]
        .channels_mut()
        .iter_mut()
        .filter(|c| c.id == -1)
    {
        c.data = vec![0u8; 32 * 32].into();
    }
    let coverage = coverage_over(&src, |x, _| x < 8);
    assert!(selection_transfer_source(&src, "0", &coverage).is_none());
    let mut gray = big(vec![pixel_layer("G", 32, 32, 90)]);
    convert_mode(&mut gray, ColorMode::Grayscale).unwrap();
    let scratch = selection_transfer_source(&gray, "0", &coverage).expect("gray pixels");
    assert!(scratch.layers[0]
        .channels()
        .iter()
        .all(|c| matches!(c.id, 0 | -1)));
}

#[test]
fn selection_source_keeps_a_cmyk_store() {
    let mut src = big(vec![pixel_layer("Ink", 32, 32, 60)]);
    convert_mode(&mut src, ColorMode::Cmyk).unwrap();
    let coverage = coverage_over(&src, |x, y| (2..6).contains(&x) && (2..6).contains(&y));

    let scratch = selection_transfer_source(&src, "0", &coverage).expect("pixels selected");

    let layer = &scratch.layers[0];
    let store = layer
        .source_channels
        .as_ref()
        .expect("the CMYK store crosses");
    assert_eq!(store.rect, layer.rect);
    let inks: Vec<i16> = store
        .planes
        .iter()
        .map(|(id, _)| *id)
        .filter(|id| *id >= 0)
        .collect();
    assert_eq!(inks, vec![0, 1, 2, 3], "C, M, Y and K");
    for (_, plane) in &store.planes {
        assert_eq!(plane.len(), 16, "cropped to the selection");
    }
}

#[test]
fn selection_source_folds_the_layer_mask() {
    let mut src = big(vec![pixel_layer("Masked", 32, 32, 120)]);
    let hide_left: Vec<u8> = (0..32 * 32)
        .map(|i| if i % 32 < 16 { 0 } else { 255 })
        .collect();
    src.layers[0].mask = Some(LayerMask {
        rect: rect(32, 32),
        data: Some(hide_left.into()),
        ..Default::default()
    });
    let coverage = coverage_over(&src, |_, _| true);

    let scratch = selection_transfer_source(&src, "0", &coverage).expect("pixels selected");

    let layer = &scratch.layers[0];
    assert!(layer.mask.is_none(), "the mask is folded into transparency");
    assert_eq!(
        layer.rect,
        PsdRect {
            left: 16,
            top: 0,
            right: 32,
            bottom: 32
        }
    );
}

#[test]
fn selection_source_keeps_sixteen_bit_precision() {
    let mut src = big(vec![pixel_layer("Deep", 32, 32, 100)]);
    convert_bit_depth(&mut src, BitDepth::Sixteen).unwrap();
    let coverage = coverage_over(&src, |x, y| x < 4 && y < 4);

    let scratch = selection_transfer_source(&src, "0", &coverage).expect("pixels selected");

    let store = scratch.layers[0]
        .source_channels
        .as_ref()
        .expect("a 16-bit store");
    assert_eq!(store.depth, BitDepth::Sixteen);
    let (_, red) = store.planes.iter().find(|(id, _)| *id == 0).expect("red");
    assert_eq!(red.len(), 16);
}
