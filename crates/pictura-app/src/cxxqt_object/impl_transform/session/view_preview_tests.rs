use super::*;
use crate::cxxqt_object::image_view::{buffer_to_image, current_buffer};
use crate::cxxqt_object::tests::pixel_layer;
use pictura_core::shape::{outline_in_box, ShapeKind, ShapeOptions};
use pictura_core::{BitDepth, ColorMode, Layer, LayerMask, LayerStack};
use pictura_render::planar::into_rgba_frame;
use pictura_render::{ShapeStroke, StrokePosition};

const W: u32 = 2400;
const H: u32 = 2000;
const UNDER: (u8, u8, u8) = (30, 60, 90);
const OVER: (u8, u8, u8) = (200, 100, 50);

fn rect(left: i32, top: i32, right: i32, bottom: i32) -> PsdRect {
    PsdRect {
        top,
        left,
        bottom,
        right,
    }
}

/// A background under a canvas-sized opaque layer: 4.8 MP of content.
fn document() -> Document {
    let mut doc = Document::new(W, H, ColorMode::Rgb, BitDepth::Eight);
    doc.layers = LayerStack::from_layers(vec![
        pixel_layer("under", W, H, UNDER),
        pixel_layer("over", W, H, OVER),
    ]);
    doc
}

fn paths() -> Vec<String> {
    vec!["1".to_string()]
}

/// A background under a large rectangle shape. Its reach is about 4.4 MP, over
/// the view-preview threshold.
fn shape_document(stroke: Option<ShapeStroke>) -> (Document, String) {
    let mut doc = Document::new(W, H, ColorMode::Rgb, BitDepth::Eight);
    doc.layers = LayerStack::from_layers(vec![pixel_layer("under", W, H, UNDER)]);
    let outline = outline_in_box(
        ShapeOptions::new(ShapeKind::Rectangle, 0.0, 3),
        (50.0, 50.0, 2350.0, 1950.0),
    )
    .expect("outline");
    let path =
        pictura_render::add_shape_layer(&mut doc, "", [200, 100, 50, 255], "Shape", &outline, None);
    if let Some(stroke) = stroke {
        let layer = pictura_render::resolve_path_mut(&mut doc, &path).expect("shape");
        assert!(pictura_render::set_shape_stroke(layer, Some(&stroke)));
    }
    (doc, path)
}

fn rgb(image: &QImage, x: i32, y: i32) -> (u8, u8, u8) {
    let c = image.pixel_color(x, y);
    (c.red() as u8, c.green() as u8, c.blue() as u8)
}

// [mvp_view_preview]
#[test]
fn a_large_layer_previews_from_the_view_at_its_level() {
    let doc = document();
    let visible = rect(400, 400, 1200, 1000);
    let preview = view_preview(&doc, &paths(), 2, visible, false).expect("view preview");
    assert_eq!(preview.view.level, 2);
    assert_eq!(preview.view.scale(), 4);
    assert_eq!(preview.view.content, rect(0, 0, W as i32, H as i32));

    // The backdrop covers the layer's on-screen part only, a quarter size.
    assert_eq!(preview.base_origin, (400, 400));
    assert_eq!((preview.base.width(), preview.base.height()), (200, 150));
    assert_eq!(rgb(&preview.base, 100, 75), UNDER, "the layer is hidden");

    // The moving image reaches a quarter view past each edge, on the level grid.
    assert_eq!(preview.view.region, rect(200, 248, 1400, 1152));
    assert_eq!((preview.layer.width(), preview.layer.height()), (300, 226));
    assert_eq!(rgb(&preview.layer, 150, 100), OVER);
}

// [mvp_view_preview]
#[test]
fn level_zero_composites_the_backdrop_exactly() {
    let doc = document();
    let visible = rect(10, 20, 330, 260);
    let preview = view_preview(&doc, &paths(), 0, visible, false).expect("view preview");
    assert_eq!(preview.base_origin, (10, 20));
    assert_eq!((preview.base.width(), preview.base.height()), (320, 240));
    assert_eq!(rgb(&preview.base, 0, 0), UNDER);
    assert_eq!(preview.view.region, rect(0, 0, 410, 320));
}

// [mvp_shape_view]
#[test]
fn a_large_shape_previews_from_the_view_at_its_level() {
    let (doc, path) = shape_document(None);
    let visible = rect(400, 400, 1200, 1000);
    let preview = view_preview(&doc, std::slice::from_ref(&path), 2, visible, false)
        .expect("shape view preview");
    assert_eq!(preview.view.level, 2);
    let reach = pictura_render::damage::content_influence(&doc, &path).expect("a bounded shape");
    assert_eq!(preview.view.content, reach);

    // The backdrop is the background over the on-screen part, a quarter size.
    assert_eq!(preview.base_origin, (400, 400));
    assert_eq!((preview.base.width(), preview.base.height()), (200, 150));
    assert_eq!(rgb(&preview.base, 100, 75), UNDER, "the shape is hidden");

    // The moving image is the shape alone over the view's region at level 2.
    assert_eq!(preview.view.region, rect(200, 248, 1400, 1152));
    assert_eq!((preview.layer.width(), preview.layer.height()), (300, 226));
    assert_eq!(rgb(&preview.layer, 25, 13), OVER);
}

// [mvp_shape_stroke]
#[test]
fn a_stroked_shape_preview_scales_its_effect() {
    let stroke = ShapeStroke::solid([0, 255, 0], 20, StrokePosition::Inside);
    let (doc, path) = shape_document(Some(stroke));
    let visible = rect(0, 0, 800, 600);
    let preview =
        view_preview(&doc, &[path], 2, visible, false).expect("stroked shape view preview");
    assert_eq!(preview.view.level, 2);

    // The 20 px stroke is inside the top edge at document y = 50..70. At level
    // 2 it occupies about five image rows, not the full twenty.
    let column = (500 - preview.view.region.left) / 4;
    let green = (0..preview.layer.height())
        .filter(|&y| {
            let (r, g, _) = rgb(&preview.layer, column, y);
            r < 50 && g > 200
        })
        .count();
    assert!(
        (2..=8).contains(&green),
        "the stroke should be scaled to the level, got {green} rows"
    );
}

// [mvp_shape_follow]
#[test]
fn a_shape_drag_past_the_margin_rebuilds_the_moving_image() {
    let (doc, path) = shape_document(None);
    let visible = rect(400, 400, 1200, 1000);
    let view = view_preview(&doc, std::slice::from_ref(&path), 2, visible, false)
        .expect("shape view preview")
        .view;
    assert!(
        follow(&doc, std::slice::from_ref(&path), view, 100, 80, false).is_none(),
        "inside the margin"
    );

    let (image, moved) =
        follow(&doc, std::slice::from_ref(&path), view, -1000, 0, false).expect("rebuilt");
    let shown = rect(1400, 400, 2200, 1000);
    assert!(
        contains(moved.region, shown),
        "covers the shape's reach now on screen"
    );
    assert_eq!(moved.level, view.level);
    assert_eq!(
        (image.width as i32 * 4, image.height as i32 * 4),
        (moved.region.width(), moved.region.height())
    );
}

// [mvp_exact_fallback]
#[test]
fn small_typed_or_unviewed_moves_keep_the_exact_preview() {
    let doc = document();
    let visible = rect(0, 0, 800, 600);
    assert!(
        view_preview(&doc, &paths(), -1, visible, false).is_none(),
        "no view"
    );
    assert!(
        view_preview(&doc, &paths(), 0, rect(0, 0, 0, 0), false).is_none(),
        "an empty view"
    );

    let mut small = document();
    let mut layer = pixel_layer("small", 1000, 1000, OVER);
    layer.rect = rect(100, 100, 1100, 1100);
    small.layers = LayerStack::from_layers(vec![pixel_layer("under", W, H, UNDER), layer]);
    assert!(
        view_preview(&small, &paths(), 2, visible, false).is_none(),
        "a small layer bakes whole"
    );

    let mut typed = document();
    let spec = pictura_core::TypeSpec::new("Pictura", "Liberation Sans", 20.0);
    let text = pictura_render::add_type_layer(&mut typed, "1", &spec);
    assert!(!text.is_empty(), "a type layer");
    let group = vec![text, "1".to_string()];
    assert!(
        view_preview(&typed, &group, 2, visible, false).is_none(),
        "a group holding type"
    );
}

/// The document with `styled`, a 10 px layer carrying an effects block, under
/// the canvas-sized layer: a reduced copy would misdraw it.
fn document_with_style_below() -> Document {
    let mut doc = document();
    let mut styled: Layer = pixel_layer("styled", 10, 10, UNDER);
    pictura_codec::edit_layer(styled.as_mut(), |parts| {
        parts.extra_blocks.push(pictura_core::LayerBlock {
            key: *b"lfx2",
            data: vec![0u8; 4].into(),
        })
    });
    let mut layers: Vec<Layer> = doc.layers.iter().cloned().collect();
    layers.insert(1, styled);
    doc.layers = LayerStack::from_layers(layers);
    doc
}

// [mvp_unfaithful_backdrop]
#[test]
fn a_backdrop_a_reduction_would_misdraw_is_composited_exactly() {
    let doc = document_with_style_below();
    assert!(!FilterProxy::reduces_faithfully(&doc));
    let moving = vec!["2".to_string()];
    let visible = rect(400, 400, 1200, 1000);
    let preview = view_preview(&doc, &moving, 2, visible, false).expect("view preview");
    assert_eq!(preview.view.level, 2);
    assert_eq!(preview.base_origin, (400, 400));
    let base = preview.pixels.base.as_ref().expect("backdrop pixels");
    assert_eq!((base.width, base.height), (200, 150));

    // The display pyramid of the document without the moving layer, over the
    // same patch at level 2.
    let mut hidden = doc.clone();
    pictura_render::resolve_path_mut(&mut hidden, "2")
        .expect("moving layer")
        .visible = false;
    let frame =
        pictura_render::composite_region_level(&hidden, rect(100, 100, 300, 250), 2, &|chunk| {
            into_rgba_frame(pictura_codec::display_to_srgb(&hidden, &chunk).into_owned())
        });
    assert_eq!(
        straight_planar(&frame).data.as_slice(),
        base.data.as_slice()
    );
    assert_eq!(rgb(&preview.base, 100, 75), UNDER);
}

/// A 2×2 styled layer below the moving layer whose partial alpha makes the
/// baked-raster reduction differ from the exact display pyramid.
fn document_with_alpha_styled_below() -> Document {
    let mut doc = document();
    let mut styled = pixel_layer("styled", 2, 2, (200, 100, 50));
    styled.rect = rect(100, 100, 102, 102);
    for channel in styled.channels_mut() {
        channel.data = match channel.id {
            -1 => vec![255, 0, 0, 0].into(),
            0 => vec![200, 0, 0, 0].into(),
            1 => vec![100, 0, 0, 0].into(),
            2 => vec![50, 0, 0, 0].into(),
            _ => continue,
        };
    }
    pictura_codec::edit_layer(styled.as_mut(), |parts| {
        parts.extra_blocks.push(pictura_core::LayerBlock {
            key: *b"lfx2",
            data: vec![0u8; 4].into(),
        })
    });
    let mut layers: Vec<Layer> = doc.layers.iter().cloned().collect();
    layers.insert(1, styled);
    doc.layers = LayerStack::from_layers(layers);
    doc
}

// [mvp_unfaithful_backdrop]
#[test]
fn a_small_styled_layer_elsewhere_reduces_from_a_baked_raster() {
    let doc = document_with_alpha_styled_below();
    assert!(!FilterProxy::reduces_faithfully(&doc));
    let moving = vec!["2".to_string()];
    let visible = rect(0, 0, 800, 600);
    let preview = view_preview(&doc, &moving, 2, visible, false).expect("view preview");
    assert_eq!(preview.view.level, 2);
    let base = preview.pixels.base.as_ref().expect("backdrop pixels");
    assert_eq!((base.width, base.height), (200, 150));

    // The exact display pyramid differs at the styled layer's partial alpha.
    let mut hidden = doc.clone();
    pictura_render::resolve_path_mut(&mut hidden, "2")
        .expect("moving layer")
        .visible = false;
    let frame =
        pictura_render::composite_region_level(&hidden, rect(0, 0, 200, 150), 2, &|chunk| {
            into_rgba_frame(pictura_codec::display_to_srgb(&hidden, &chunk).into_owned())
        });
    let exact = straight_planar(&frame);
    assert_ne!(base.data.as_slice(), exact.data.as_slice());

    // The expected approximation renders the styled layer alone over its reach
    // and reduces the document with that raster in its place.
    let layer = pictura_render::resolve_path(&hidden, "1")
        .expect("styled layer")
        .clone();
    let reach = rect(100, 100, 102, 102);
    let mut scratch = hidden.clone();
    scratch.layers = LayerStack::from_layers(vec![layer]);
    let (buffer, _) = pictura_render::composite(pictura_render::CompositeRequest::region(
        &scratch, reach, false,
    ));
    let plane = buffer.width as usize * buffer.height as usize;
    let mut replacement = Layer::default();
    replacement.rect = reach;
    replacement.set_channels(
        [0i16, 1, 2, -1]
            .into_iter()
            .enumerate()
            .map(|(index, id)| Channel {
                id,
                data: buffer.data[index * plane..(index + 1) * plane]
                    .to_vec()
                    .into(),
            })
            .collect(),
    );
    let mut baked = hidden.clone();
    *pictura_render::resolve_path_mut(&mut baked, "1").expect("styled layer") = replacement;
    let reduced = FilterProxy::new(&baked, None, rect(0, 0, 800, 600), 0.25)
        .expect("reduced document")
        .into_document();
    let rendered = current_buffer(&reduced, false);
    let want = pictura_codec::display_to_srgb(&reduced, &rendered);
    assert_eq!(base.data.as_slice(), want.data.as_slice());
}

// [mvp_unfaithful_backdrop]
#[test]
fn the_baked_backdrop_is_reused_for_the_above_patch() {
    let mut doc = document();
    let mut styled = pixel_layer("styled", 2, 2, UNDER);
    styled.rect = rect(100, 100, 102, 102);
    pictura_codec::edit_layer(styled.as_mut(), |parts| {
        parts.extra_blocks.push(pictura_core::LayerBlock {
            key: *b"lfx2",
            data: vec![0u8; 4].into(),
        })
    });
    let mut layers: Vec<Layer> = doc.layers.iter().cloned().collect();
    layers.push(styled);
    doc.layers = LayerStack::from_layers(layers);
    assert!(!FilterProxy::reduces_faithfully(&doc));

    let moving = vec!["1".to_string()];
    let visible = rect(0, 0, 800, 600);
    let mut baked = None;
    let _preview =
        view_preview_cached(&doc, &moving, 2, visible, false, &mut baked).expect("view preview");
    assert!(baked.is_some(), "the styled layer above was baked");
    let shared = above_patch_with_baked(&doc, baked.as_ref(), &moving, 2, visible, false)
        .expect("shared above patch");
    let fresh = above_patch(&doc, &moving, 2, visible, false).expect("fresh above patch");
    assert_eq!(shared.1, fresh.1);
    assert_eq!(shared.0, fresh.0);
}

// [mvp_unfaithful_fallback]
#[test]
fn an_unbounded_unfaithful_layer_keeps_the_exact_backdrop() {
    let mut doc = document();
    let child = pixel_layer("child", 10, 10, UNDER);
    let mut group = pictura_codec::layer_from_parts(pictura_core::LayerParts {
        name: "group".into(),
        is_group: true,
        children: LayerStack::from_layers(vec![child]),
        ..Default::default()
    });
    pictura_codec::edit_layer(group.as_mut(), |parts| {
        parts.extra_blocks.push(pictura_core::LayerBlock {
            key: *b"lfx2",
            data: vec![0u8; 4].into(),
        })
    });
    let mut layers: Vec<Layer> = doc.layers.iter().cloned().collect();
    layers.insert(1, group);
    doc.layers = LayerStack::from_layers(layers);
    assert!(!FilterProxy::reduces_faithfully(&doc));

    let moving = vec!["2".to_string()];
    let visible = rect(400, 400, 1200, 1000);
    let preview = view_preview(&doc, &moving, 2, visible, false).expect("view preview");
    let base = preview.pixels.base.as_ref().expect("backdrop pixels");
    let mut hidden = doc.clone();
    pictura_render::resolve_path_mut(&mut hidden, "2")
        .expect("moving layer")
        .visible = false;
    let frame =
        pictura_render::composite_region_level(&hidden, rect(100, 100, 300, 250), 2, &|chunk| {
            into_rgba_frame(pictura_codec::display_to_srgb(&hidden, &chunk).into_owned())
        });
    assert_eq!(
        straight_planar(&frame).data.as_slice(),
        base.data.as_slice()
    );
}

/// A background under a half-opaque canvas-sized layer and an opaque blue
/// layer over the right half of the canvas.
fn group_document() -> (Document, Vec<String>) {
    let mut doc = document();
    doc.layers[1].opacity = 128;
    let mut blue = pixel_layer("blue", W / 2, H, (0, 0, 255));
    blue.rect = rect(W as i32 / 2, 0, W as i32, H as i32);
    let layers: Vec<Layer> = doc.layers.iter().cloned().chain([blue]).collect();
    doc.layers = LayerStack::from_layers(layers);
    (doc, vec!["2".to_string(), "1".to_string()])
}

// [mvp_group_view]
#[test]
fn a_move_group_previews_from_the_view() {
    let (doc, group) = group_document();
    let visible = rect(800, 400, 1600, 1000);
    let preview = view_preview(&doc, &group, 2, visible, false).expect("group view preview");
    assert_eq!(preview.view.level, 2);
    assert_eq!(preview.view.content, rect(0, 0, W as i32, H as i32));

    assert_eq!(preview.base_origin, (800, 400));
    assert_eq!((preview.base.width(), preview.base.height()), (200, 150));
    assert_eq!(rgb(&preview.base, 50, 75), UNDER, "both members are hidden");
    assert_eq!(rgb(&preview.base, 150, 75), UNDER);

    assert_eq!(preview.view.region, rect(600, 248, 1800, 1152));
    let half = preview.layer.pixel_color(100, 88);
    assert_eq!(rgb(&preview.layer, 100, 88), OVER);
    assert!(
        (126..=130).contains(&half.alpha()),
        "the member's opacity is baked in, got {}",
        half.alpha()
    );
    assert_eq!(rgb(&preview.layer, 200, 88), (0, 0, 255));
    assert_eq!(preview.layer.pixel_color(200, 88).alpha(), 255);
}

// [mvp_group_follow]
#[test]
fn a_move_group_drag_past_the_margin_rebuilds_both_layers() {
    let (doc, group) = group_document();
    let visible = rect(800, 400, 1600, 1000);
    let view = view_preview(&doc, &group, 2, visible, false)
        .expect("group view preview")
        .view;
    assert!(follow(&doc, &group, view, 100, 80, false).is_none());

    let (pixels, moved) = follow(&doc, &group, view, -500, 0, false).expect("rebuilt");
    assert!(contains(moved.region, rect(1300, 400, 2100, 1000)));
    let image = buffer_to_image(&pixels);
    let at = |x: i32| ((x - moved.region.left) / 4, 88);
    let (hx, hy) = at(1100);
    assert_eq!(rgb(&image, hx, hy), OVER, "the half-opaque member");
    assert!(image.pixel_color(hx, hy).alpha() < 255);
    let (bx, by) = at(1400);
    assert_eq!(rgb(&image, bx, by), (0, 0, 255), "the blue member");
}

// [mvp_effects_view]
#[test]
fn a_styled_layer_previews_from_the_view_at_its_level() {
    let mut doc = document();
    // 3.96 MP of pixels: under the threshold until the stroke's reach is added.
    let mut layer = pixel_layer("styled", 2200, 1800, OVER);
    layer.rect = rect(100, 100, 2300, 1900);
    for (key, value) in [
        ("stroke.on", 1.0),
        ("stroke.size", 20.0),
        ("stroke.color", f64::from(0x00ff00)),
    ] {
        assert!(pictura_render::set_layer_style_value(
            &mut layer, key, value
        ));
    }
    doc.layers = LayerStack::from_layers(vec![pixel_layer("under", W, H, UNDER), layer]);
    let reach = pictura_render::damage::content_influence(&doc, "1").expect("a bounded reach");
    assert!(
        area(reach) > VIEW_PREVIEW_PIXELS,
        "the stroke widens the reach"
    );

    let visible = rect(0, 0, 800, 600);
    let preview = view_preview(&doc, &paths(), 2, visible, false).expect("styled view preview");
    assert_eq!(preview.view.level, 2);
    assert_eq!(preview.view.content, reach);
    assert_eq!(rgb(&preview.base, 25, 25), UNDER, "the layer is hidden");

    // The 20 px stroke is about five image rows at level 2.
    let column = (500 - preview.view.region.left) / 4;
    let green = (0..preview.layer.height())
        .filter(|&y| {
            let (r, g, _) = rgb(&preview.layer, column, y);
            r < 50 && g > 200 && preview.layer.pixel_color(column, y).alpha() > 128
        })
        .count();
    assert!(
        (2..=8).contains(&green),
        "the stroke should be scaled to the level, got {green} rows"
    );
}

// [mvp_effects_view]
#[test]
fn an_opaque_styled_layer_previews_at_level_zero() {
    let mut doc = document();
    let layer = &mut doc.layers[1];
    for (key, value) in [
        ("stroke.on", 1.0),
        ("stroke.size", 20.0),
        ("stroke.color", f64::from(0x00ff00)),
    ] {
        assert!(pictura_render::set_layer_style_value(layer, key, value));
    }
    let visible = rect(400, 400, 1200, 1000);
    let preview = view_preview(&doc, &paths(), 0, visible, false).expect("styled view preview");
    assert_eq!(preview.view.level, 0);
    assert_eq!(preview.view.content, rect(0, 0, W as i32, H as i32));
    assert_eq!(preview.view.region, rect(200, 250, 1400, 1150));
    assert_eq!(rgb(&preview.layer, 100, 100), OVER);
    assert_eq!(preview.layer.pixel_color(100, 100).alpha(), 255);
    assert_eq!(rgb(&preview.base, 50, 50), UNDER, "the layer is hidden");
}

// [mvp_follow]
#[test]
fn a_drag_past_the_margin_rebuilds_the_moving_image() {
    let doc = document();
    let visible = rect(400, 400, 1200, 1000);
    let view = view_preview(&doc, &paths(), 2, visible, false)
        .expect("view preview")
        .view;
    assert!(
        follow(&doc, &paths(), view, 100, 80, false).is_none(),
        "inside the margin"
    );

    let (image, moved) = follow(&doc, &paths(), view, -500, 0, false).expect("rebuilt");
    let shown = rect(900, 400, 1700, 1000);
    assert!(
        contains(moved.region, shown),
        "covers the layer now on screen"
    );
    assert_eq!(moved.level, view.level);
    assert_eq!(
        (image.width as i32 * 4, image.height as i32 * 4),
        (moved.region.width(), moved.region.height())
    );
}

// [lct_move_preview_mask_view]
#[test]
fn a_view_preview_applies_the_layer_mask() {
    let mut doc = document();
    let (w, h) = (W as usize, H as usize);
    let mut mask = vec![255u8; w * h];
    for y in 0..h {
        for x in 0..w / 2 {
            mask[y * w + x] = 0;
        }
    }
    doc.layers[1].mask = Some(LayerMask {
        rect: rect(0, 0, W as i32, H as i32),
        default_color: 0,
        data: Some(mask.into()),
        ..Default::default()
    });

    let visible = rect(400, 400, 1200, 1000);
    let preview = view_preview(&doc, &paths(), 0, visible, false).expect("view preview");
    assert_eq!(preview.view.region, rect(200, 250, 1400, 1150));

    let hidden = preview.layer.pixel_color(100, 100);
    assert_eq!(hidden.alpha(), 0, "the masked half is transparent");
    assert_eq!(rgb(&preview.layer, 1100, 100), OVER);
    assert_eq!(
        preview.layer.pixel_color(1100, 100).alpha(),
        255,
        "the revealed half shows the layer"
    );
}

// [mvp_view_preview]
#[test]
fn a_layer_far_off_screen_starts_without_a_moving_image() {
    let mut doc = document();
    let layer = &mut doc.layers[1];
    layer.rect = rect(4000, 0, 4000 + W as i32, H as i32);
    let visible = rect(0, 0, 800, 600);
    let preview = view_preview(&doc, &paths(), 0, visible, false).expect("view preview");
    assert!(preview.base.is_null(), "nothing of the layer is on screen");
    assert!(preview.layer.is_null());
    assert!(follow(&doc, &paths(), preview.view, -4000, 0, false).is_some());
}

// [lct_move_preview_stack]
#[test]
fn above_patch_is_the_layers_above_the_group() {
    let mut doc = Document::new(40, 30, ColorMode::Rgb, BitDepth::Eight);
    let mut top = pixel_layer("top", 10, 10, (255, 0, 0));
    top.rect = rect(5, 5, 15, 15);
    doc.layers = LayerStack::from_layers(vec![
        pixel_layer("base", 40, 30, (30, 60, 90)),
        pixel_layer("moving", 20, 20, (0, 0, 255)),
        top,
    ]);
    let (image, origin) =
        above_patch(&doc, &["1".to_string()], 0, rect(0, 0, 40, 30), false).expect("above");
    assert_eq!(origin, (0, 0));
    assert_eq!((image.width(), image.height()), (40, 30));
    assert_eq!(rgb(&image, 10, 10), (255, 0, 0), "the top layer is drawn");
    assert_eq!(image.pixel_color(25, 25).alpha(), 0, "nothing below it");
}

// [lct_move_preview_top]
#[test]
fn topmost_layer_has_no_above_patch() {
    let mut doc = Document::new(40, 30, ColorMode::Rgb, BitDepth::Eight);
    doc.layers = LayerStack::from_layers(vec![
        pixel_layer("base", 40, 30, (30, 60, 90)),
        pixel_layer("moving", 20, 20, (0, 0, 255)),
    ]);
    assert!(above_patch(&doc, &["1".to_string()], 0, rect(0, 0, 40, 30), false).is_none());
}
