use super::*;
use crate::cxxqt_object::document_session::DocumentSession;
use crate::cxxqt_object::paths::ActivePath;
use crate::cxxqt_object::tests::pixel_layer;
use crate::layer_target::LayerTarget;
use pictura_core::{
    BitDepth, Channel, ColorMode, Document, Layer, LayerContent, LayerMask, LayerStack, Samples,
    SourceChannels, VectorFillRule, VectorMask, VectorSubpath,
};
use pictura_ops::puppet_warp::Pin;

fn rust_with(doc: Document) -> PictureViewRust {
    PictureViewRust {
        session: DocumentSession::with_document(doc),
        layer_target: LayerTarget::only("0"),
        ..Default::default()
    }
}

fn native_doc(depth: BitDepth, planes: Vec<(i16, Samples)>) -> (Document, Layer) {
    let mut doc = Document::new(2, 1, ColorMode::Rgb, depth);
    let mut layer = pixel_layer("px", 2, 1, (40, 120, 200));
    layer.source_channels = Some(SourceChannels::new(depth, layer.rect, planes));
    doc.layers = LayerStack::from_layers(vec![layer]);
    let layer = doc.layers[0].clone();
    (doc, layer)
}

#[test]
fn scratch_rubylith_uses_replaced_mask() {
    let mut doc = Document::new(2, 1, ColorMode::Rgb, BitDepth::Eight);
    let mut layer = pixel_layer("px", 2, 1, (40, 120, 200));
    layer.mask = Some(LayerMask {
        rect: layer.rect,
        default_color: 255,
        data: Some(vec![255, 255].into()),
        ..Default::default()
    });
    doc.layers = LayerStack::from_layers(vec![layer]);
    let mut scratch = doc.clone();
    let layer = pictura_render::resolve_path_mut(&mut scratch, "0").unwrap();
    let rect = layer.rect;
    let mut pixels = PixelBuffer::<u8>::new(2, 1, 1);
    pixels.data.copy_from_slice(&[0, 255]);
    replace_mask(
        layer,
        rect,
        &Pixels::Eight {
            buffer: pixels,
            ids: vec![-2],
        },
    );
    let (_, _, original) = overlay_rgba(&doc, "0", (0xffff0000, 100), 2).unwrap();
    let (_, _, preview) = overlay_rgba(&scratch, "0", (0xffff0000, 100), 2).unwrap();
    assert_eq!((original[3], preview[3], preview[7]), (0, 255, 0));
}

#[test]
fn solo_preview_reads_scratch_mask_at_each_level() {
    let mut doc = Document::new(4, 2, ColorMode::Rgb, BitDepth::Eight);
    let mut layer = pixel_layer("px", 4, 2, (40, 120, 200));
    layer.mask = Some(LayerMask {
        rect: PsdRect {
            left: 1,
            top: 0,
            right: 3,
            bottom: 2,
        },
        default_color: 255,
        data: Some(vec![0, 128, 0, 128].into()),
        disabled: true,
        density: 0,
        ..Default::default()
    });
    doc.layers = LayerStack::from_layers(vec![layer]);
    let whole = PsdRect {
        left: 0,
        top: 0,
        right: 4,
        bottom: 2,
    };
    let frame = preview_level(&doc, Some("0"), whole, 0).unwrap();
    assert_eq!(
        &frame.data()[..16],
        &[255, 255, 255, 255, 0, 0, 0, 255, 128, 128, 128, 255, 255, 255, 255, 255]
    );
    let reduced = PsdRect {
        left: 0,
        top: 0,
        right: 2,
        bottom: 1,
    };
    let frame = preview_level(&doc, Some("0"), reduced, 1).unwrap();
    assert_eq!(frame.data(), &[128, 128, 128, 255, 192, 192, 192, 255]);
}

#[test]
fn workspace_damage_bounds_track_old_and_new_layers() {
    let mut before = Document::new(32, 16, ColorMode::Rgb, BitDepth::Eight);
    let layer = pixel_layer("px", 4, 4, (40, 120, 200));
    before.layers = LayerStack::from_layers(vec![layer]);
    let mut after = before.clone();
    let moved = &mut after.layers[0];
    moved.rect = PsdRect {
        left: 20,
        top: 0,
        right: 24,
        bottom: 4,
    };
    let [old, new] = workspace_damage_bounds(&before, &after, "0").unwrap();
    assert_eq!((old.left, old.right, new.left, new.right), (0, 4, 20, 24));
    assert!(workspace_damage_bounds(&before, &after, "0/0").is_none());
}

#[test]
fn viewport_rect_requires_alignment_and_bounded_output() {
    let (rect, pixels) = preview_rect(&QRect::new(-16, 8, 32, 16), 2).unwrap();
    assert_eq!(
        (rect.left, rect.top, rect.right, rect.bottom),
        (-4, 2, 4, 6)
    );
    assert_eq!(pixels, 32);
    assert!(preview_rect(&QRect::new(-15, 8, 32, 16), 2).is_none());
    assert!(preview_rect(&QRect::new(0, 0, 2048, 1024), 0).is_none());
    assert!(preview_rect(&QRect::new(0, 0, 4, 4), 21).is_none());
    assert!(preview_rect(&QRect::new(0, 0, 8192, 8192), 4).is_none());
    assert!(preview_rect(&QRect::new(0, 0, 2048, 2048), 2).is_some());
}

#[test]
fn linked_mask_union_pads_each_surface() {
    let color_rect = PsdRect {
        left: 0,
        top: 0,
        right: 2,
        bottom: 1,
    };
    let mask_rect = PsdRect {
        left: 1,
        top: 0,
        right: 3,
        bottom: 1,
    };
    let union = PsdRect {
        left: 0,
        top: 0,
        right: 3,
        bottom: 1,
    };
    let mut color = PixelBuffer::<u8>::new(2, 1, 2);
    color.data.copy_from_slice(&[10, 20, 255, 255]);
    let mut mask = PixelBuffer::<u8>::new(2, 1, 1);
    mask.data.copy_from_slice(&[30, 40]);
    assert_eq!(
        surface::pad_buffer(&color, color_rect, union, 0)
            .unwrap()
            .data
            .as_slice(),
        &[10, 20, 0, 255, 255, 0]
    );
    assert_eq!(
        surface::pad_gray(&mask, mask_rect, union, 255)
            .unwrap()
            .data
            .as_slice(),
        &[255, 30, 40]
    );
}

#[test]
fn linked_preview_applies_mask_density_to_alpha() {
    let mut color = PixelBuffer::<u8>::new(2, 1, 4);
    color.data.copy_from_slice(&[1, 2, 3, 4, 5, 6, 200, 200]);
    let mut mask = PixelBuffer::<u8>::new(2, 1, 1);
    mask.data.copy_from_slice(&[0, 255]);
    apply_preview_mask(&mut color, &mask, 128);
    assert_eq!(&color.data.as_slice()[6..], &[100, 200]);
}

#[test]
fn retained_eight_bit_and_linked_mask_targets() {
    let mut doc = Document::new(16, 16, ColorMode::Rgb, BitDepth::Eight);
    let mut layer = pixel_layer("px", 16, 16, (40, 120, 200));
    let rect = layer.rect;
    layer.source_channels = Some(SourceChannels::new(
        BitDepth::Eight,
        rect,
        vec![
            (0, Samples::U8(vec![7; 256].into())),
            (-2, Samples::U8(vec![17; 256].into())),
        ],
    ));
    layer.mask = Some(LayerMask {
        rect,
        default_color: 255,
        data: Some(vec![255; 256].into()),
        ..Default::default()
    });
    doc.layers = LayerStack::from_layers(vec![layer]);
    let mut rust = rust_with(doc);
    let (binding, layer) = target::target(&rust).unwrap();
    assert_eq!(binding.linked_mask_default, Some(255));
    let (color, mask, _) =
        target::source_pixels(&binding, layer, rust.session.doc.as_ref().unwrap()).unwrap();
    let Pixels::Eight { buffer: color, .. } = color.unwrap() else {
        panic!("eight-bit color")
    };
    assert_eq!(color.data[0], 40);
    assert_eq!(mask.unwrap().data[0], 255);
    rust.layers.set_edit_target(Some("0".to_string()));
    let (binding, layer) = target::target(&rust).unwrap();
    assert_eq!(binding.mask_default, Some(255));
    let (mask, _, _) =
        target::source_pixels(&binding, layer, rust.session.doc.as_ref().unwrap()).unwrap();
    let Pixels::Eight { buffer: mask, .. } = mask.unwrap() else {
        panic!("eight-bit mask")
    };
    assert_eq!(mask.data[0], 255);
    let layer = &mut rust.session.doc.as_mut().unwrap().layers[0];
    replace_mask(
        layer,
        rect,
        &Pixels::Eight {
            buffer: PixelBuffer::<u8>::new(16, 16, 1),
            ids: vec![-2],
        },
    );
    let retained = layer.source_channels.as_ref().unwrap();
    assert!(retained.planes.iter().any(|(id, _)| *id == 0));
    assert!(!retained.planes.iter().any(|(id, _)| *id == -2));
    replace_color(
        layer,
        rect,
        &Pixels::Eight {
            buffer: PixelBuffer::<u8>::new(16, 16, 4),
            ids: vec![0, 1, 2, -1],
        },
        None,
        None,
    );
    assert!(layer.source_channels.is_none());
}

#[test]
fn native_depth_target_and_commit() {
    let (doc, _) = native_doc(
        BitDepth::Sixteen,
        vec![
            (0, Samples::U16(vec![100, 200].into())),
            (1, Samples::U16(vec![300, 400].into())),
            (2, Samples::U16(vec![500, 600].into())),
            (-2, Samples::U16(vec![700, 800].into())),
        ],
    );
    let rust = rust_with(doc);
    let (binding, layer) = target::target(&rust).unwrap();
    assert_eq!(binding.kind, TargetKind::Color);
    assert_eq!(binding.depth, BitDepth::Sixteen);
    let (pixels, _, _) =
        target::source_pixels(&binding, layer, rust.session.doc.as_ref().unwrap()).unwrap();
    let pixels = pixels.unwrap();
    assert_eq!(pixels.depth(), BitDepth::Sixteen);
    assert_eq!(pixels.width(), 2);

    let mut doc = rust.session.doc.as_ref().unwrap().clone();
    let layer = &mut doc.layers[0];
    replace_color(layer, layer.rect, &pixels, None, None);
    let store = layer.source_channels.as_ref().unwrap();
    assert_eq!(store.depth, BitDepth::Sixteen);
    assert_eq!(
        store.planes.iter().find(|(id, _)| *id == 0).unwrap().1,
        Samples::U16(vec![100, 200].into())
    );
    assert_eq!(
        store.planes.iter().find(|(id, _)| *id == -2).unwrap().1,
        Samples::U16(vec![700, 800].into())
    );
}

#[test]
fn native_depth_commit_preserves_float() {
    let (doc, _) = native_doc(
        BitDepth::ThirtyTwo,
        vec![
            (0, Samples::F32(vec![-0.5, 2.0].into())),
            (1, Samples::F32(vec![0.25, 1.5].into())),
            (2, Samples::F32(vec![0.0, 0.5].into())),
        ],
    );
    let rust = rust_with(doc);
    let (binding, layer) = target::target(&rust).unwrap();
    let (pixels, _, _) =
        target::source_pixels(&binding, layer, rust.session.doc.as_ref().unwrap()).unwrap();
    let pixels = pixels.unwrap();
    let pins = [Pin {
        rest: [0.0, 0.0],
        target: [1.0, 0.0],
        angle: Some(0.0),
        ordinal: 0,
    }];
    let mesh = Mesh::solve(2, 1, &pins, 1, 1, 0).unwrap();
    assert!(!mesh.is_identity());
    let bounds = mesh.bounds();
    let warped = pixels
        .raster(
            &mesh,
            None,
            [f64::from(bounds.left), f64::from(bounds.top)],
            1.0,
            bounds.width() as u32,
            bounds.height() as u32,
        )
        .unwrap();
    let mut doc = rust.session.doc.as_ref().unwrap().clone();
    let layer = &mut doc.layers[0];
    replace_color(layer, layer.rect, &warped, None, None);
    let store = layer.source_channels.as_ref().unwrap();
    assert_eq!(store.depth, BitDepth::ThirtyTwo);
    let Samples::F32(plane) = &store.planes.iter().find(|(id, _)| *id == 0).unwrap().1 else {
        panic!("float plane")
    };
    assert_eq!(&plane.as_slice()[..2], &[-0.5, 2.0]);
}

#[test]
fn stale_native_store_is_refused() {
    let mut doc = Document::new(2, 1, ColorMode::Rgb, BitDepth::Sixteen);
    let mut layer = pixel_layer("px", 2, 1, (40, 120, 200));
    let mut store = SourceChannels::new(
        BitDepth::Sixteen,
        layer.rect,
        vec![
            (0, Samples::U16(vec![1, 2].into())),
            (1, Samples::U16(vec![1, 2].into())),
            (2, Samples::U16(vec![1, 2].into())),
        ],
    );
    store.rect.left = 1;
    layer.source_channels = Some(store);
    doc.layers = LayerStack::from_layers(vec![layer]);
    let rust = rust_with(doc);
    assert!(target::target(&rust).is_none());
}

#[test]
fn vector_mask_target_and_commit() {
    let mut doc = Document::new(20, 20, ColorMode::Rgb, BitDepth::Eight);
    let mut layer = pixel_layer("px", 20, 20, (40, 120, 200));
    layer.vector_mask = Some(VectorMask {
        subpaths: vec![VectorSubpath {
            closed: true,
            operation: 1,
            fill_rule: VectorFillRule::EvenOdd,
            points: vec![[0, 0], [20 * 256, 0], [20 * 256, 20 * 256], [0, 20 * 256]],
        }],
        ..Default::default()
    });
    doc.layers = LayerStack::from_layers(vec![layer]);
    let mut rust = rust_with(doc);
    rust.paths.set_active(ActivePath::VectorMask);
    let (binding, layer) = target::target(&rust).unwrap();
    assert_eq!(binding.kind, TargetKind::VectorMask);
    let (pixels, _, vector) =
        target::source_pixels(&binding, layer, rust.session.doc.as_ref().unwrap()).unwrap();
    assert!(pixels.is_none());
    let vector = vector.unwrap();
    let pins = [Pin {
        rest: [8.0, 0.0],
        target: [8.0, 5.0],
        angle: Some(0.0),
        ordinal: 0,
    }];
    let mesh = Mesh::solve(20, 20, &pins, 1, 1, 0).unwrap();
    let subpaths = warped_subpaths(&vector, binding.rect, &mesh).unwrap();
    assert!(subpaths[0].points.len() > vector.subpaths[0].points.len());
    assert!(subpaths[0]
        .points
        .iter()
        .any(|p| (p[0] as f64 / 256.0 - 8.0).abs() < 1.0 && p[1] > 256));
    let layer = &mut rust.session.doc.as_mut().unwrap().layers[0];
    assert!(replace_vector(layer, subpaths.clone(), 20, 20));
    assert_eq!(
        layer.vector_mask.as_ref().unwrap().subpaths[0].points,
        subpaths[0].points
    );
    let block = layer.extra_block(b"vmsk").expect("synced block");
    let decoded = pictura_codec::decode_vector_mask(&block.data, 20, 20).unwrap();
    assert!(decoded.subpaths[0].points.len() >= subpaths[0].points.len());
    for (decoded, expected) in decoded.subpaths[0].points.iter().zip(&subpaths[0].points) {
        assert!((decoded[0] - expected[0]).abs() <= 2);
        assert!((decoded[1] - expected[1]).abs() <= 2);
    }
}

#[test]
fn target_rejects_non_pixel_masks_and_linked_sets() {
    let mut adjustment = Layer::new(LayerContent::Adjustment(None));
    adjustment.rect = PsdRect {
        left: 0,
        top: 0,
        right: 20,
        bottom: 20,
    };
    adjustment.vector_mask = Some(VectorMask::default());
    let mut doc = Document::new(20, 20, ColorMode::Rgb, BitDepth::Eight);
    doc.layers = LayerStack::from_layers(vec![adjustment]);
    let mut rust = rust_with(doc);
    rust.paths.set_active(ActivePath::VectorMask);
    assert!(target::target(&rust).is_none(), "adjustment layer mask");

    let mut doc = Document::new(20, 20, ColorMode::Rgb, BitDepth::Eight);
    let mut layer = pixel_layer("px", 20, 20, (40, 120, 200));
    layer.vector_mask = Some(VectorMask::default());
    doc.layers = LayerStack::from_layers(vec![layer]);
    let mut rust = rust_with(doc);
    rust.paths.set_active(ActivePath::VectorMask);
    rust.session.link_sets.insert("0".to_string(), 1);
    assert!(target::target(&rust).is_none(), "linked layer set");
}

#[test]
fn smart_object_target_and_commit() {
    let mut doc = Document::new(4, 4, ColorMode::Rgb, BitDepth::Eight);
    doc.layers = LayerStack::from_layers(vec![pixel_layer("px", 4, 4, (40, 120, 200))]);
    assert!(pictura_render::convert_to_smart_object(&mut doc, "0"));
    let rust = rust_with(doc);
    let (binding, layer) = target::target(&rust).unwrap();
    assert_eq!(binding.kind, TargetKind::SmartObject);
    let mut hidden = rust_with(rust.session.doc.as_ref().unwrap().clone());
    pictura_codec::edit_layer(
        &mut hidden.session.doc.as_mut().unwrap().layers[0],
        |parts| {
            parts
                .smart_object
                .as_mut()
                .expect("smart object")
                .smart_filters_enabled = false;
        },
    );
    assert!(target::target(&hidden).is_none(), "hidden Smart Filters");
    let (pixels, _, _) =
        target::source_pixels(&binding, layer, rust.session.doc.as_ref().unwrap()).unwrap();
    assert!(pixels.is_some());
    let spec = Spec {
        pins: vec![Pin {
            rest: [1.0, 1.0],
            target: [2.0, 2.0],
            angle: Some(0.0),
            ordinal: 0,
        }],
        mode: 1,
        density: 1,
        expansion: 0,
    };
    let filter = smart_filter(4, 4, &spec).unwrap();
    assert_eq!(filter.filter_id, PUPPET_WARP_FILTER_ID);
    let mut doc = rust.session.doc.as_ref().unwrap().clone();
    assert!(pictura_render::apply_smart_filter(
        &mut doc, "0", filter, None
    ));
    let smart = doc.layers[0].smart_object().unwrap();
    assert_eq!(smart.smart_filters.len(), 1);
    assert_eq!(smart.smart_filters[0].filter_id, PUPPET_WARP_FILTER_ID);
    assert!(doc.layers[0].channels().iter().any(|c: &Channel| c.id == 0));
}
