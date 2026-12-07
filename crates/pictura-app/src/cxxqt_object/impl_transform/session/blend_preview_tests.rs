use super::*;
use crate::cxxqt_object::helpers_composite::buffer_to_image;
use crate::cxxqt_object::tests::pixel_layer;
use pictura_core::{BitDepth, ColorMode, Document, LayerStack, PsdRect};

fn rect(top: i32, left: i32, bottom: i32, right: i32) -> PsdRect {
    PsdRect {
        top,
        left,
        bottom,
        right,
    }
}

/// A mid-grey backdrop under a Multiply layer at (5, 5)-(15, 15).
fn document() -> Document {
    let mut doc = Document::new(40, 30, ColorMode::Rgb, BitDepth::Eight);
    let mut top = pixel_layer("top", 10, 10, (200, 100, 50));
    top.rect = rect(5, 5, 15, 15);
    top.blend = BlendMode::Multiply;
    top.opacity = 200;
    doc.layers = LayerStack::from_layers(vec![pixel_layer("base", 40, 30, (128, 128, 128)), top]);
    // The preview derives its backdrop from the authoritative composite.
    doc.composite
        .replace(pictura_render::composite_rgba(&doc))
        .expect("valid composite");
    doc
}
/// The compositor's result for the layer translated by `(dx, dy)`: the ground
/// truth the preview's destination rectangle must reproduce.
fn oracle(doc: &Document, dx: i32, dy: i32) -> QImage {
    let mut moved = doc.clone();
    assert!(pictura_render::translate_layer_path(
        &mut moved, "1", dx, dy
    ));
    let (buffer, _) =
        pictura_render::composite(pictura_render::CompositeRequest::whole(&moved, false));
    buffer_to_image(&pictura_codec::buffer_to_srgb(&moved, &buffer))
}

fn same_pixels(image: &QImage, full: &QImage, x: i32, y: i32) {
    for py in 0..image.height() {
        for px in 0..image.width() {
            let got = image.pixel_color(px, py);
            let want = full.pixel_color(x + px, y + py);
            assert_eq!(
                (got.red(), got.green(), got.blue(), got.alpha()),
                (want.red(), want.green(), want.blue(), want.alpha()),
                "pixel ({px}, {py}) at document ({}, {})",
                x + px,
                y + py
            );
        }
    }
}

// [mvp_blend]
#[test]
fn a_multiply_layer_previews_over_the_backdrop_at_the_drag_offset() {
    let doc = document();
    let mut preview = BlendPreview::new(&doc, "1", false).expect("blend preview");
    let (image, x, y) = preview.render(7, 3, false).expect("frame");
    // The returned origin is relative to the drag delta, so the caller keeps
    // drawing at `origin + delta`; the image itself sits at the destination.
    assert_eq!((x, y), (5, 5));
    same_pixels(&image, &oracle(&doc, 7, 3), 5 + 7, 5 + 3);
}

// [mvp_blend]
#[test]
fn the_first_frame_matches_the_unmoved_composite() {
    let doc = document();
    let mut preview = BlendPreview::new(&doc, "1", false).expect("blend preview");
    let (image, x, y) = preview.render(0, 0, false).expect("frame");
    assert_eq!((x, y), (5, 5));
    same_pixels(&image, &oracle(&doc, 0, 0), x, y);
}

#[test]
fn a_normal_layer_has_no_blend_preview() {
    let mut doc = document();
    doc.layers[1].blend = BlendMode::Normal;
    assert!(BlendPreview::new(&doc, "1", false).is_none());
}

#[test]
fn a_layer_dragged_off_the_canvas_clips_to_the_document() {
    let doc = document();
    let mut preview = BlendPreview::new(&doc, "1", false).expect("blend preview");
    let (image, x, y) = preview.render(-10, 0, false).expect("clipped frame");
    // (5, 5)-(15, 15) moved to (-5, 5)-(5, 15), clamped to (0, 5)-(5, 15); the
    // origin stays relative to the drag delta, so the caller draws it at 0.
    assert_eq!((x, y), (10, 5));
    assert_eq!((image.width(), image.height()), (5, 10));
    same_pixels(&image, &oracle(&doc, -10, 0), 0, 5);
}
