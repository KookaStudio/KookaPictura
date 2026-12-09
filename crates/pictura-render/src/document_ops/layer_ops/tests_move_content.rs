//! Tests for `move_content`: lift, trim, content moves, and selection reach.

use super::*;
use pictura_core::{
    BitDepth, BlendMode, Channel, ColorLabel, ColorMode, Document, Layer, LayerMask, LockFlags,
    Plane, PsdRect,
};

fn rect(w: i32, h: i32) -> PsdRect {
    PsdRect {
        top: 0,
        left: 0,
        bottom: h,
        right: w,
    }
}

fn pixel_layer(name: &str, w: u32, h: u32, value: u8) -> Layer {
    let n = w as usize * h as usize;
    pictura_codec::layer_from_parts(pictura_core::LayerParts {
        name: name.into(),
        rect: rect(w as i32, h as i32),
        blend: BlendMode::Normal,
        opacity: 255,
        fill: 255,
        lock: LockFlags::default(),
        color: ColorLabel::None,
        clipping: false,
        visible: true,
        mask: None,
        adjustment: None,
        channels: vec![
            Channel {
                id: 0,
                data: vec![value; n].into(),
            },
            Channel {
                id: 1,
                data: vec![value; n].into(),
            },
            Channel {
                id: 2,
                data: vec![value; n].into(),
            },
            Channel {
                id: -1,
                data: vec![255; n].into(),
            },
        ],
        children: pictura_core::LayerStack::default(),
        is_group: false,
        background: false,
        ..Default::default()
    })
}

fn doc_with(layers: Vec<Layer>) -> Document {
    let mut doc = Document::new(4, 4, ColorMode::Rgb, BitDepth::Eight);
    doc.layers = pictura_core::LayerStack::from_layers(layers);
    doc
}

fn selection_mask(data: Vec<u8>) -> LayerMask {
    LayerMask {
        rect: rect(4, 4),
        default_color: 0,
        disabled: false,
        flags: 0,
        data: Some(data.into()),
        ..Default::default()
    }
}

fn alpha(layer: &Layer) -> &[u8] {
    &layer.channels().iter().find(|c| c.id == -1).unwrap().data
}

fn square_coverage() -> Plane<u8> {
    let mut coverage = vec![0; 16];
    for i in [5, 6, 9, 10] {
        coverage[i] = 255;
    }
    coverage.into()
}

fn channel(layer: &Layer, id: i16) -> &[u8] {
    &layer.channels().iter().find(|c| c.id == id).unwrap().data
}

#[test]
fn lift_copies_the_covered_pixels_trimmed_and_clears_them() {
    let mut doc = doc_with(vec![pixel_layer("base", 4, 4, 40)]);
    let lifted = {
        let (width, height) = (doc.width, doc.height);
        match pictura_core::Coverage::for_canvas(&(square_coverage()), width, height) {
            Some(coverage) => lift_selection(&mut doc, "0", &coverage),
            None => String::new(),
        }
    };
    assert_eq!(lifted, "1");
    let layer = &doc.layers[1];
    assert_eq!(
        layer.rect,
        PsdRect {
            top: 1,
            left: 1,
            bottom: 3,
            right: 3
        },
        "trimmed to the selection"
    );
    assert_eq!(channel(layer, 0), &[40; 4]);
    assert_eq!(alpha(layer), &[255; 4]);
    let source = alpha(&doc.layers[0]);
    assert_eq!((source[5], source[10], source[0]), (0, 0, 255));

    assert!(merge_scope(&mut doc, MergeScope::Down(&lifted)).is_ok());
    assert_eq!(doc.layers.len(), 1);
    assert_eq!(
        alpha(&doc.layers[0])[5],
        255,
        "an untransformed lift merges back"
    );
}

#[test]
fn a_locked_background_can_be_lifted_and_stays_the_background() {
    let mut background = pixel_layer("Background", 4, 4, 40);
    background.channels_mut().retain(|c| c.id != -1);
    background.background = true;
    background.lock = LockFlags::default()
        .with(LockFlags::TRANSPARENCY, true)
        .with(LockFlags::POSITION, true);
    let mut doc = doc_with(vec![background]);
    let lifted = {
        let (width, height) = (doc.width, doc.height);
        match pictura_core::Coverage::for_canvas(&(square_coverage()), width, height) {
            Some(coverage) => lift_selection(&mut doc, "0", &coverage),
            None => String::new(),
        }
    };
    assert_eq!(lifted, "1");
    assert_eq!(
        channel(&doc.layers[0], 0)[5],
        255,
        "the hole clears to white"
    );
    assert_eq!(channel(&doc.layers[0], 0)[0], 40);

    assert!(merge_lifted(&mut doc, &lifted));
    assert_eq!(doc.layers.len(), 1);
    assert!(doc.layers[0].background);
    assert!(doc.layers[0].lock.contains(LockFlags::POSITION));
    assert!(!doc.layers[0].channels().iter().any(|c| c.id == -1));
    assert_eq!(channel(&doc.layers[0], 0)[5], 40);
}

#[test]
fn a_white_selection_on_a_white_background_lifts() {
    let mut background = pixel_layer("Background", 4, 4, 255);
    background.channels_mut().retain(|c| c.id != -1);
    background.background = true;
    let mut doc = doc_with(vec![background]);
    assert_eq!(
        {
            let (width, height) = (doc.width, doc.height);
            match pictura_core::Coverage::for_canvas(&(square_coverage()), width, height) {
                Some(coverage) => lift_selection(&mut doc, "0", &coverage),
                None => String::new(),
            }
        },
        "1"
    );
    assert_eq!(doc.layers.len(), 2);
}

#[test]
fn lift_then_merge_back_restores_the_layer_exactly() {
    let mut layer = pixel_layer("half", 4, 4, 0);
    for channel in layer.channels_mut().iter_mut() {
        let id = channel.id as i32;
        channel.data = (0..16)
            .map(|i| (i * 13 + id * 7) as u8)
            .collect::<Vec<_>>()
            .into();
    }
    layer.opacity = 128;
    layer.blend = BlendMode::Multiply;
    layer.mask = Some(selection_mask(vec![200; 16]));
    let mut doc = doc_with(vec![layer]);
    let before = doc.clone();
    let lifted = {
        let (width, height) = (doc.width, doc.height);
        match pictura_core::Coverage::for_canvas(&(square_coverage()), width, height) {
            Some(coverage) => lift_selection(&mut doc, "0", &coverage),
            None => String::new(),
        }
    };
    assert_eq!(doc.layers[1].rect.width(), 2, "sized to the selection");
    assert!(merge_lifted(&mut doc, &lifted));
    assert_eq!(doc, before, "opacity, blend, mask, and pixels survive");
}

#[test]
fn moved_pixels_grow_a_layer_with_alpha() {
    let mut doc = doc_with(vec![pixel_layer("base", 4, 4, 40)]);
    let lifted = {
        let (width, height) = (doc.width, doc.height);
        match pictura_core::Coverage::for_canvas(&(square_coverage()), width, height) {
            Some(coverage) => lift_selection(&mut doc, "0", &coverage),
            None => String::new(),
        }
    };
    if let Some(layer) = resolve_path_mut(&mut doc, &lifted) {
        layer.rect = offset_rect(layer.rect, 3, 0);
    }
    assert!(merge_lifted(&mut doc, &lifted));
    let layer = &doc.layers[0];
    assert_eq!(layer.rect.right, 6, "grown to hold the moved pixels");
    let w = layer.rect.width() as usize;
    assert_eq!(alpha(layer)[w + 4], 255, "moved pixel");
    assert_eq!(alpha(layer)[w + 1], 0, "vacated pixel");
    assert_eq!(channel(layer, 0)[w + 4], 40);
}

#[test]
fn lift_refuses_empty_coverage_and_pixel_and_position_locks() {
    let mut doc = doc_with(vec![pixel_layer("base", 4, 4, 40)]);
    assert!({
        let (width, height) = (doc.width, doc.height);
        match pictura_core::Coverage::for_canvas(&(vec![0; 16].into()), width, height) {
            Some(coverage) => lift_selection(&mut doc, "0", &coverage),
            None => String::new(),
        }
    }
    .is_empty());
    doc.layers[0].lock = LockFlags::default().with(LockFlags::PIXELS, true);
    assert!({
        let (width, height) = (doc.width, doc.height);
        match pictura_core::Coverage::for_canvas(&(square_coverage()), width, height) {
            Some(coverage) => lift_selection(&mut doc, "0", &coverage),
            None => String::new(),
        }
    }
    .is_empty());
    doc.layers[0].lock = LockFlags::default().with(LockFlags::POSITION, true);
    assert!({
        let (width, height) = (doc.width, doc.height);
        match pictura_core::Coverage::for_canvas(&(square_coverage()), width, height) {
            Some(coverage) => lift_selection(&mut doc, "0", &coverage),
            None => String::new(),
        }
    }
    .is_empty());
    assert_eq!(doc.layers.len(), 1);
}

#[test]
fn trim_to_content_hugs_the_opaque_pixels() {
    let mut layer = pixel_layer("square", 4, 4, 40);
    let alpha = layer
        .channels_mut()
        .iter_mut()
        .find(|c| c.id == -1)
        .unwrap();
    alpha.data = square_coverage();
    let mut doc = doc_with(vec![layer]);
    assert!(trim_to_content(&mut doc, "0"));
    assert_eq!(
        doc.layers[0].rect,
        PsdRect {
            top: 1,
            left: 1,
            bottom: 3,
            right: 3
        }
    );
    assert_eq!(channel(&doc.layers[0], 0), &[40; 4]);
    assert!(!trim_to_content(&mut doc, "0"), "already tight");

    let mut empty = doc_with(vec![pixel_layer("empty", 4, 4, 0)]);
    empty.layers[0].channels_mut()[3].data = vec![0; 16].into();
    assert!(!trim_to_content(&mut empty, "0"));
    assert_eq!(empty.layers[0].rect, rect(4, 4));
    assert_eq!(
        content_rect(&empty, "0"),
        None,
        "an empty layer shows no box"
    );
}

#[test]
fn trim_keeps_the_composite() {
    let mut layer = pixel_layer("square", 4, 4, 40);
    layer
        .channels_mut()
        .iter_mut()
        .find(|c| c.id == -1)
        .unwrap()
        .data = square_coverage();
    let before = layer.clone();
    let mut doc = doc_with(vec![layer]);
    assert!(trim_to_content(&mut doc, "0"));
    let after = &doc.layers[0];
    for y in 0..4 {
        for x in 0..4 {
            let at = |layer: &Layer, id: i16| {
                let r = layer.rect;
                if x < r.left || y < r.top || x >= r.right || y >= r.bottom {
                    return 0;
                }
                layer.channels().iter().find(|c| c.id == id).map_or(0, |c| {
                    c.data[(y - r.top) as usize * r.width() as usize + (x - r.left) as usize]
                })
            };
            let alpha = at(&before, -1);
            assert_eq!(alpha, at(after, -1), "alpha at ({x},{y})");
            if alpha > 0 {
                assert_eq!(at(&before, 0), at(after, 0), "red at ({x},{y})");
            }
        }
    }
}

#[test]
fn content_rect_matches_a_per_pixel_scan() {
    let (w, h) = (9usize, 7usize);
    let patterns: [&dyn Fn(usize, usize) -> u8; 4] = [
        &|x, y| u8::from(x == 3 && y == 2),
        &|x, y| u8::from((2..7).contains(&x) && (1..6).contains(&y)) * 9,
        &|x, y| u8::from(x == 0 && y == 6 || x == 8 && y == 0),
        &|x, y| u8::from((x + y) % 5 == 4 && x > 1 && y < 6),
    ];
    for pattern in patterns {
        let mut data = vec![0u8; w * h];
        let (mut x0, mut y0, mut x1, mut y1) = (w, h, 0, 0);
        for y in 0..h {
            for x in 0..w {
                data[y * w + x] = pattern(x, y);
                if data[y * w + x] > 0 {
                    (x0, y0) = (x0.min(x), y0.min(y));
                    (x1, y1) = (x1.max(x + 1), y1.max(y + 1));
                }
            }
        }
        let mut layer = pixel_layer("pattern", w as u32, h as u32, 40);
        layer
            .channels_mut()
            .iter_mut()
            .find(|c| c.id == -1)
            .unwrap()
            .data = data.into();
        let found = content_rect(&doc_with(vec![layer]), "0").unwrap();
        let expected = (y0 as i32, x0 as i32, y1 as i32, x1 as i32);
        assert_eq!((found.top, found.left, found.bottom, found.right), expected);
    }
}

#[test]
fn content_rect_does_not_materialize_a_diverged_plane() {
    let (w, h) = (8u32, 200u32);
    let mut layer = pixel_layer("banded", w, h, 40);
    let alpha = layer
        .channels_mut()
        .iter_mut()
        .find(|c| c.id == -1)
        .unwrap();
    alpha.data = vec![255; (w * h) as usize].into();
    alpha.data.tile(w as usize, h as usize);
    let held = alpha.data.clone();
    alpha.data.write_rect_from(0..1, 0..1, w as usize, &[0]);
    let doc = doc_with(vec![layer]);
    assert!(pictura_core::assert_no_materialization(|| content_rect(&doc, "0")).is_some());
    drop(held);
}

#[test]
fn untrim_restores_the_extent_without_changing_pixels() {
    let mut layer = pixel_layer("square", 4, 4, 40);
    layer
        .channels_mut()
        .iter_mut()
        .find(|c| c.id == -1)
        .unwrap()
        .data = square_coverage();
    let mut doc = doc_with(vec![layer]);
    let before = doc.layers[0].clone();
    let hugged = content_rect(&doc, "0").unwrap();
    assert_eq!(
        doc.layers[0].rect,
        rect(4, 4),
        "content_rect changes nothing"
    );
    assert!(trim_to_content(&mut doc, "0"));
    assert_eq!(
        doc.layers[0].rect, hugged,
        "the box shown is the box trimmed to"
    );
    assert!(untrim_to(&mut doc, "0", rect(4, 4)));
    assert_eq!(doc.layers[0].rect, rect(4, 4));
    assert_eq!(alpha(&doc.layers[0]), alpha(&before));
    assert_eq!(
        channel(&doc.layers[0], 0)[5],
        40,
        "the content keeps its place"
    );
    assert!(
        !untrim_to(&mut doc, "0", rect(4, 4)),
        "already at the extent"
    );
    assert!(!untrim_to(&mut doc, "9", rect(4, 4)), "no such layer");
}

#[test]
fn trim_leaves_type_layers() {
    let mut layer = pixel_layer("type", 4, 4, 40);
    layer
        .channels_mut()
        .iter_mut()
        .find(|c| c.id == -1)
        .unwrap()
        .data = square_coverage();
    pictura_codec::edit_layer(layer.as_mut(), |parts| {
        parts.extra_blocks.push(pictura_core::LayerBlock {
            key: *b"TySh",
            data: Vec::new().into(),
        })
    });
    let mut doc = doc_with(vec![layer]);
    assert!(!trim_to_content(&mut doc, "0"));
    assert_eq!(doc.layers[0].rect, rect(4, 4));
}

#[test]
fn move_cuts_translates_and_merges_without_changing_layer_count() {
    let mut doc = doc_with(vec![pixel_layer("base", 4, 4, 40)]);
    let moved = move_selection_content(
        &mut doc,
        "0",
        &(selection_mask(vec![255; 16]))
            .edit_coverage()
            .expect("valid mask geometry"),
        2,
        0,
        false,
    );

    assert!(moved);
    assert_eq!(doc.layers.len(), 1, "the moved copy merges back down");
    let data = alpha(&doc.layers[0]);
    for y in 0..4 {
        for x in 0..4 {
            if x < 2 {
                assert_eq!(data[y * 4 + x], 0, "source ({x},{y}) cleared");
            } else {
                assert_eq!(data[y * 4 + x], 255, "dest ({x},{y}) has the pixels");
            }
        }
    }
}

#[test]
fn move_duplicate_keeps_source_and_adds_a_layer() {
    let mut doc = doc_with(vec![pixel_layer("base", 4, 4, 40)]);
    let moved = move_selection_content(
        &mut doc,
        "0",
        &(selection_mask(vec![255; 16]))
            .edit_coverage()
            .expect("valid mask geometry"),
        2,
        0,
        true,
    );

    assert!(moved);
    assert_eq!(doc.layers.len(), 2, "the duplicate is a new layer");
    assert!(
        alpha(&doc.layers[0]).iter().all(|&v| v == 255),
        "source intact"
    );
    let copy = &doc.layers[1];
    assert_eq!(copy.name, "base copy");
    assert_eq!(
        copy.rect,
        PsdRect {
            top: 0,
            left: 2,
            bottom: 4,
            right: 6,
        },
        "the copy rect translated by dx"
    );
    assert!(
        alpha(copy).iter().all(|&v| v == 255),
        "copy carries the pixels"
    );
}

#[test]
fn empty_mask_refuses_and_zero_coverage_cuts_nothing() {
    let no_data = LayerMask {
        rect: rect(4, 4),
        default_color: 0,
        disabled: false,
        flags: 0,
        data: None,
        ..Default::default()
    };
    let mut doc = doc_with(vec![pixel_layer("base", 4, 4, 40)]);
    let before = doc.clone();
    assert!(!move_selection_content(
        &mut doc,
        "0",
        &no_data.edit_coverage().expect("valid mask geometry"),
        2,
        0,
        false
    ));
    assert_eq!(doc, before, "no mask data refuses without mutation");

    // `layer_via_cut` only refuses a missing data plane, so a present but
    // all-zero mask still cuts nothing: the call reports success and the
    // merge-down leaves the document byte-identical.
    let mut doc = doc_with(vec![pixel_layer("base", 4, 4, 40)]);
    let before = doc.clone();
    assert!(move_selection_content(
        &mut doc,
        "0",
        &(selection_mask(vec![0; 16]))
            .edit_coverage()
            .expect("valid mask geometry"),
        2,
        0,
        false
    ));
    assert_eq!(doc, before, "zero coverage moves nothing");
}

#[test]
fn a_selection_reaching_every_shown_pixel_reaches_the_layer() {
    // A 2x2 mark in the middle of a transparent 4x4 layer.
    let mut layer = pixel_layer("mark", 4, 4, 40);
    let mark = square_coverage();
    layer
        .channels_mut()
        .iter_mut()
        .find(|c| c.id == -1)
        .unwrap()
        .data = mark.clone();
    let doc = doc_with(vec![layer]);

    assert!(
        !selection_reaches_layer(&doc, "0", &mark),
        "a full cover cuts what a layer move would take"
    );
    let mut faint = vec![0u8; 16];
    for i in [5, 6, 9, 10] {
        faint[i] = 1;
    }
    assert!(
        selection_reaches_layer(&doc, "0", &faint.into()),
        "a feather's faint coverage still reaches"
    );
    let mut partial = vec![0u8; 16];
    for i in [5, 6, 9] {
        partial[i] = 128;
    }
    assert!(
        !selection_reaches_layer(&doc, "0", &partial.into()),
        "one shown pixel outside the selection cuts instead"
    );
    assert!(!selection_reaches_layer(&doc, "1", &mark), "no layer");
}

#[test]
fn selected_content_bounds_hug_the_selected_shown_pixels() {
    // The mark covers (1, 1)..(3, 3); the selection takes its right column
    // and an empty pixel beyond it.
    let mut layer = pixel_layer("mark", 4, 4, 40);
    layer
        .channels_mut()
        .iter_mut()
        .find(|c| c.id == -1)
        .unwrap()
        .data = square_coverage();
    let doc = doc_with(vec![layer]);
    let mut selection = vec![0u8; 16];
    for i in [6, 7, 10, 11] {
        selection[i] = 200;
    }
    assert_eq!(
        selected_content_bounds(&doc, "0", &selection.into()),
        Some(PsdRect {
            top: 1,
            left: 2,
            bottom: 3,
            right: 3,
        })
    );
    assert_eq!(
        selected_content_bounds(&doc, "0", &vec![0u8; 16].into()),
        None
    );
}

#[test]
fn only_on_canvas_pixels_need_the_selection() {
    // An opaque layer hanging two columns off the left edge.
    let mut layer = pixel_layer("wide", 4, 4, 40);
    layer.rect = PsdRect {
        top: 0,
        left: -2,
        bottom: 4,
        right: 2,
    };
    let mut doc = doc_with(vec![layer]);
    let mut left = vec![0u8; 16];
    for y in 0..4 {
        left[y * 4] = 255;
        left[y * 4 + 1] = 255;
    }
    for y in 0..4 {
        left[y * 4 + 1] = 128;
    }
    let left: Plane<u8> = left.into();
    assert!(selection_reaches_layer(&doc, "0", &left));

    doc.layers[0].rect = PsdRect {
        top: 0,
        left: 4,
        bottom: 4,
        right: 8,
    };
    assert!(
        !selection_reaches_layer(&doc, "0", &left),
        "a layer wholly off the canvas shows nothing to move whole"
    );
}

#[test]
fn locked_source_refuses_content_move() {
    let mask = selection_mask(vec![255; 16]);

    for flag in [LockFlags::PIXELS, LockFlags::POSITION] {
        let mut doc = doc_with(vec![pixel_layer("base", 4, 4, 40)]);
        doc.layers[0].lock = LockFlags::default().with(flag, true);
        let before = doc.clone();
        assert!(
            !move_selection_content(
                &mut doc,
                "0",
                &mask.edit_coverage().expect("valid mask geometry"),
                2,
                0,
                false
            ),
            "flag {flag} refuses the move"
        );
        assert_eq!(doc, before, "refusal leaves the document unchanged");
    }

    let mut doc = doc_with(vec![pixel_layer("base", 4, 4, 40)]);
    doc.layers[0].lock = LockFlags::default().with(LockFlags::TRANSPARENCY, true);
    let before = doc.clone();
    assert!(
        !move_selection_content(
            &mut doc,
            "0",
            &mask.edit_coverage().expect("valid mask geometry"),
            2,
            0,
            false
        ),
        "a transparency lock refuses the cut"
    );
    assert_eq!(doc, before);
    assert!(
        move_selection_content(
            &mut doc,
            "0",
            &mask.edit_coverage().expect("valid mask geometry"),
            2,
            0,
            true
        ),
        "a duplicate leaves the source alpha intact"
    );
}
