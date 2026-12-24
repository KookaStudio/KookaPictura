use super::*;

#[test]
fn all_27_blend_keys_round_trip() {
    assert_eq!(BlendMode::LAYER_MODES.len(), 27);
    let mut keys: Vec<[u8; 4]> = Vec::new();
    for mode in BlendMode::LAYER_MODES {
        let key = mode.to_psd_key();
        assert_eq!(BlendMode::from_psd_key(key), Some(mode), "{mode:?}");
        keys.push(key);
    }
    keys.sort_unstable();
    keys.dedup();
    assert_eq!(keys.len(), 27, "blend keys must be unique");
    assert!(
        !BlendMode::LAYER_MODES.contains(&BlendMode::PassThrough),
        "Pass Through is group-only, not a 28th layer mode"
    );
}

#[test]
fn pass_through_maps_to_and_from_pass() {
    assert_eq!(BlendMode::PassThrough.to_psd_key(), *b"pass");
    assert_eq!(
        BlendMode::from_psd_key(*b"pass"),
        Some(BlendMode::PassThrough)
    );
}

#[test]
fn known_key_examples() {
    assert_eq!(BlendMode::Normal.to_psd_key(), *b"norm");
    assert_eq!(BlendMode::Multiply.to_psd_key(), *b"mul ");
    assert_eq!(BlendMode::Screen.to_psd_key(), *b"scrn");
    assert_eq!(BlendMode::ColorBurn.to_psd_key(), *b"idiv");
    assert_eq!(BlendMode::Luminosity.to_psd_key(), *b"lum ");
    assert_eq!(BlendMode::from_psd_key(*b"mul "), Some(BlendMode::Multiply));
}

#[test]
fn blend_names_are_distinct_and_non_empty() {
    assert_eq!(BlendMode::ColorBurn.name(), "Color Burn");
    assert_eq!(BlendMode::Luminosity.name(), "Luminosity");
    let mut names: Vec<&str> = BlendMode::LAYER_MODES.iter().map(BlendMode::name).collect();
    assert!(names.iter().all(|name| !name.is_empty()));
    names.sort_unstable();
    names.dedup();
    assert_eq!(names.len(), 27, "blend names must be unique");
}

const HDR_MODES: [BlendMode; 15] = [
    BlendMode::Normal,
    BlendMode::Dissolve,
    BlendMode::Darken,
    BlendMode::Multiply,
    BlendMode::DarkerColor,
    BlendMode::Lighten,
    BlendMode::LinearDodge,
    BlendMode::LighterColor,
    BlendMode::Difference,
    BlendMode::Subtract,
    BlendMode::Divide,
    BlendMode::Hue,
    BlendMode::Saturation,
    BlendMode::Color,
    BlendMode::Luminosity,
];

fn allowed_count(mode: ColorMode, depth: BitDepth) -> usize {
    BlendMode::LAYER_MODES
        .iter()
        .filter(|m| m.allowed(mode, depth))
        .count()
}

fn allowed_modes(mode: ColorMode, depth: BitDepth) -> Vec<BlendMode> {
    BlendMode::LAYER_MODES
        .iter()
        .copied()
        .filter(|m| m.allowed(mode, depth))
        .collect()
}

#[test]
fn blend_availability_32_bit() {
    for mode in BlendMode::LAYER_MODES {
        assert_eq!(
            mode.allowed(ColorMode::Rgb, BitDepth::ThirtyTwo),
            HDR_MODES.contains(&mode),
            "{mode:?}"
        );
    }
    assert_eq!(
        allowed_modes(ColorMode::Rgb, BitDepth::ThirtyTwo),
        HDR_MODES.to_vec()
    );
}

#[test]
fn blend_availability_lab() {
    let excluded = [
        BlendMode::ColorDodge,
        BlendMode::ColorBurn,
        BlendMode::Darken,
        BlendMode::Lighten,
        BlendMode::Difference,
        BlendMode::Exclusion,
        BlendMode::Subtract,
        BlendMode::Divide,
    ];
    for depth in [BitDepth::Eight, BitDepth::Sixteen] {
        for mode in BlendMode::LAYER_MODES {
            assert_eq!(
                mode.allowed(ColorMode::Lab, depth),
                !excluded.contains(&mode),
                "{mode:?} at {depth:?}"
            );
        }
        assert_eq!(allowed_count(ColorMode::Lab, depth), 19);
    }
}

#[test]
fn blend_availability_lab_32_bit_intersection() {
    let allowed = allowed_modes(ColorMode::Lab, BitDepth::ThirtyTwo);
    assert_eq!(allowed.len(), 10);
    assert_eq!(
        allowed,
        vec![
            BlendMode::Normal,
            BlendMode::Dissolve,
            BlendMode::Multiply,
            BlendMode::DarkerColor,
            BlendMode::LinearDodge,
            BlendMode::LighterColor,
            BlendMode::Hue,
            BlendMode::Saturation,
            BlendMode::Color,
            BlendMode::Luminosity,
        ]
    );
}

#[test]
fn blend_availability_bitmap_indexed() {
    for (mode, depth) in [
        (ColorMode::Bitmap, BitDepth::One),
        (ColorMode::Indexed, BitDepth::Eight),
    ] {
        assert_eq!(allowed_modes(mode, depth), vec![BlendMode::Normal]);
    }
}

#[test]
fn blend_availability_unrestricted_modes() {
    for mode in [ColorMode::Rgb, ColorMode::Grayscale, ColorMode::Cmyk] {
        for depth in [BitDepth::Eight, BitDepth::Sixteen] {
            assert_eq!(allowed_count(mode, depth), 27, "{mode:?} at {depth:?}");
        }
    }
}

#[test]
fn unknown_blend_key_is_none() {
    assert_eq!(BlendMode::from_psd_key(*b"zzzz"), None);
    assert_eq!(BlendMode::from_psd_key(*b"nrml"), None);
    assert_eq!(BlendMode::from_psd_key(*b"pas "), None);
}

#[test]
fn extra_block_finds_present_key_and_none_for_absent() {
    let layer = crate::Layer::from_parts(
        crate::LayerParts {
            extra_blocks: vec![LayerBlock {
                key: *b"lfx2",
                data: vec![1, 2, 3, 4].into(),
            }],
            ..Default::default()
        },
        crate::LayerContent::Pixel,
    );
    assert_eq!(
        layer.extra_block(b"lfx2").map(|b| b.data.as_slice()),
        Some(&[1, 2, 3, 4][..])
    );
    assert!(layer.extra_block(b"SoLd").is_none());
}

#[test]
fn group_vs_pixel_layer() {
    let rect = PsdRect {
        top: 0,
        left: 0,
        bottom: 4,
        right: 4,
    };
    let pixel = crate::Layer::from_parts(
        crate::LayerParts {
            name: "Pixel".into(),
            rect,
            blend: BlendMode::Normal,
            opacity: 255,
            fill: 255,
            lock: LockFlags::default(),
            color: ColorLabel::None,
            clipping: false,
            visible: true,
            mask: None,
            adjustment: None,
            channels: vec![Channel {
                id: 0,
                data: vec![0; 16].into(),
            }],
            children: crate::LayerStack::default(),
            is_group: false,
            background: false,
            ..Default::default()
        },
        crate::LayerContent::Pixel,
    );
    assert!(!pixel.is_group());
    assert_eq!(pixel.channels().len(), 1);

    let group = crate::Layer::from_parts(
        crate::LayerParts {
            name: "Group".into(),
            rect,
            blend: BlendMode::Normal,
            opacity: 255,
            fill: 255,
            lock: LockFlags::default(),
            color: ColorLabel::None,
            clipping: false,
            visible: true,
            mask: None,
            adjustment: None,
            channels: Vec::new(),
            background: false,
            ..Default::default()
        },
        crate::LayerContent::Group(crate::LayerStack::from_layers(vec![pixel])),
    );
    assert!(group.is_group());
    assert_eq!(group.children().len(), 1);
}

#[test]
fn mask_present_and_absent() {
    let rect = PsdRect {
        top: 1,
        left: 2,
        bottom: 3,
        right: 4,
    };
    let bare = crate::Layer::from_parts(
        crate::LayerParts {
            name: "bare".into(),
            rect,
            blend: BlendMode::Normal,
            opacity: 255,
            fill: 255,
            lock: LockFlags::default(),
            color: ColorLabel::None,
            clipping: false,
            visible: true,
            mask: None,
            adjustment: None,
            channels: Vec::new(),
            children: crate::LayerStack::default(),
            is_group: false,
            background: false,
            ..Default::default()
        },
        crate::LayerContent::Pixel,
    );
    assert!(bare.mask.is_none());

    let masked = crate::Layer::from_parts(
        crate::LayerParts {
            mask: Some(LayerMask {
                rect,
                default_color: 255,
                disabled: false,
                flags: 0,
                data: Some(vec![255; 4].into()),
                ..Default::default()
            }),
            ..crate::LayerParts::from(bare)
        },
        crate::LayerContent::Pixel,
    );
    let mask = masked.mask.expect("mask present");
    assert_eq!(mask.default_color, 255);
    assert_eq!(mask.data.as_deref(), Some(&[255u8, 255, 255, 255][..]));
}

#[test]
fn rect_width_height_signed_and_offset() {
    let outside = PsdRect {
        top: -10,
        left: -20,
        bottom: 30,
        right: 40,
    };
    assert_eq!(outside.width(), 60);
    assert_eq!(outside.height(), 40);

    let offset = PsdRect {
        top: 100,
        left: 50,
        bottom: 150,
        right: 250,
    };
    assert_eq!(offset.width(), 200);
    assert_eq!(offset.height(), 50);
}

#[test]
fn document_new_has_no_layers_and_keeps_composite() {
    let doc = Document::new(3, 2, ColorMode::Rgb, BitDepth::Eight);
    assert!(doc.layers.is_empty());
    assert_eq!(doc.composite.channels, 3);
}

#[test]
fn field_and_method_is_group_agree() {
    let layer = crate::Layer::from_parts(
        crate::LayerParts {
            name: "g".into(),
            rect: PsdRect {
                top: 0,
                left: 0,
                bottom: 0,
                right: 0,
            },
            blend: BlendMode::Normal,
            opacity: 255,
            fill: 255,
            lock: LockFlags::default(),
            color: ColorLabel::None,
            clipping: false,
            visible: true,
            mask: None,
            adjustment: None,
            channels: Vec::new(),
            background: false,
            ..Default::default()
        },
        crate::LayerContent::Group(crate::LayerStack::default()),
    );
    assert!(layer.is_group());
}

#[test]
fn default_layer_attribute_values() {
    let layer = crate::Layer::from_parts(
        crate::LayerParts {
            name: "d".into(),
            rect: PsdRect {
                top: 0,
                left: 0,
                bottom: 0,
                right: 0,
            },
            blend: BlendMode::Normal,
            opacity: 255,
            fill: 255,
            lock: LockFlags::default(),
            color: ColorLabel::None,
            clipping: false,
            visible: true,
            mask: None,
            adjustment: None,
            channels: Vec::new(),
            children: crate::LayerStack::default(),
            is_group: false,
            background: false,
            ..Default::default()
        },
        crate::LayerContent::Pixel,
    );
    assert_eq!(layer.fill, 255);
    assert_eq!(layer.lock.bits(), 0);
    assert_eq!(layer.color, ColorLabel::None);
    assert!(!layer.background, "background defaults to false");

    let mut flagged = layer.clone();
    flagged.background = true;
    assert!(flagged.clone().background, "the flag is cloned");
}

#[test]
fn color_label_byte_round_trip_and_out_of_range() {
    for v in 0u8..=7 {
        assert_eq!(ColorLabel::from_byte(v).to_byte(), v);
    }
    for v in 8u8..=255 {
        assert_eq!(ColorLabel::from_byte(v), ColorLabel::None);
    }
    assert_eq!(ColorLabel::Red.to_byte(), 1);
    assert_eq!(ColorLabel::Gray.to_byte(), 7);
}

#[test]
fn lock_flags_bits_contains_with_and_all() {
    assert_eq!(LockFlags::all().bits(), 0x0F);
    assert!(LockFlags::all().is_all());
    assert!(!LockFlags::default().is_all());
    let t = LockFlags::default().with(LockFlags::TRANSPARENCY, true);
    assert!(t.contains(LockFlags::TRANSPARENCY));
    assert!(!t.contains(LockFlags::PIXELS));
    assert!(!t.is_all());
    assert_eq!(t.with(LockFlags::TRANSPARENCY, false).bits(), 0);
    assert!(LockFlags::all().contains(LockFlags::PIXELS));
    assert!(LockFlags::all().contains(LockFlags::POSITION));
    assert!(LockFlags::all().contains(LockFlags::NESTING));
    let n = LockFlags::default().with(LockFlags::NESTING, true);
    assert!(n.contains(LockFlags::NESTING));
    assert!(!n.is_all());
}

fn channel(layer: &Layer, id: i16) -> &[u8] {
    &layer
        .channels()
        .iter()
        .find(|c| c.id == id)
        .expect("channel present")
        .data
}

#[test]
fn from_rgba_sets_size_mode_depth_and_one_layer() {
    let doc = Document::from_rgba("photo", 2, 3, &[0u8; 24]);
    assert_eq!((doc.width, doc.height), (2, 3));
    assert_eq!(doc.mode, ColorMode::Rgb);
    assert_eq!(doc.depth, BitDepth::Eight);
    assert_eq!(doc.composite.channels, 4);
    assert_eq!(doc.layers.len(), 1);
    let layer = &doc.layers[0];
    assert_eq!(layer.name, "photo");
    assert_eq!(
        (
            layer.rect.top,
            layer.rect.left,
            layer.rect.bottom,
            layer.rect.right
        ),
        (0, 0, 3, 2)
    );
    assert!(layer.smart_object().is_none());
    assert!(layer.adjustment().is_none());
    assert!(!layer.is_group());
    assert_eq!(
        layer.channels().iter().map(|c| c.id).collect::<Vec<_>>(),
        vec![0, 1, 2, -1]
    );
}

#[test]
fn from_rgba_preserves_rgba_including_alpha() {
    // 2x1: pixel 0 red opaque, pixel 1 green half-alpha.
    let rgba = [255, 0, 0, 255, 0, 255, 0, 128];
    let doc = Document::from_rgba("px", 2, 1, &rgba);
    let layer = &doc.layers[0];
    assert_eq!(channel(layer, 0), &[255, 0]);
    assert_eq!(channel(layer, 1), &[0, 255]);
    assert_eq!(channel(layer, 2), &[0, 0]);
    assert_eq!(channel(layer, -1), &[255, 128]);
    let plane = 2;
    assert_eq!(&doc.composite.data[0..2], &[255, 0]);
    assert_eq!(&doc.composite.data[plane..plane + 2], &[0, 255]);
    assert_eq!(&doc.composite.data[3 * plane..3 * plane + 2], &[255, 128]);
}

#[test]
fn from_rgba_short_buffer_does_not_panic() {
    let doc = Document::from_rgba("short", 2, 2, &[1, 2, 3, 4, 5]);
    assert_eq!(doc.layers.len(), 1);
    let layer = &doc.layers[0];
    assert_eq!(channel(layer, 0)[0], 1);
    assert_eq!(channel(layer, -1)[0], 4);
    assert_eq!(channel(layer, 0)[1], 0, "missing pixels stay transparent");
    assert_eq!(channel(layer, -1)[3], 0);
    assert_eq!(doc.composite.data.len(), 16);
}

#[test]
fn retains_source_depth_tracks_the_retained_store() {
    let mut doc = Document::new(1, 1, ColorMode::Rgb, BitDepth::Eight);
    assert!(!doc.retains_source_depth(), "8-bit retains nothing");
    // A converted mode records the depth for the notice but keeps no samples.
    doc.source
        .set_native(Some(BitDepth::Sixteen), doc.source.planes().clone())
        .expect("valid source depth");
    assert!(!doc.retains_source_depth());
    doc.source
        .replace_planes(Some(SourcePlanes {
            depth: BitDepth::Sixteen,
            width: 1,
            height: 1,
            samples: Samples::U16(vec![0].into()),
        }))
        .expect("valid source planes");
    assert!(doc.retains_source_depth());

    // A layer store alone also counts (a layered file with no composite).
    let mut layered = Document::new(1, 1, ColorMode::Rgb, BitDepth::Sixteen);
    layered
        .source
        .set_native(Some(BitDepth::Sixteen), layered.source.planes().clone())
        .expect("valid source depth");
    layered.layers = crate::LayerStack::from_layers(vec![crate::Layer::from_parts(
        crate::LayerParts {
            source_channels: Some(SourceChannels {
                depth: BitDepth::Sixteen,
                rect: PsdRect {
                    top: 0,
                    left: 0,
                    bottom: 1,
                    right: 1,
                },
                planes: vec![(0, Samples::U16(vec![0].into()))],
                working_idents: [0; 3],
            }),
            ..Default::default()
        },
        crate::LayerContent::Pixel,
    )]);
    assert!(layered.retains_source_depth());
}

/// Copy-on-write: a cloned document shares every pixel plane, and a write
/// through the clone forks only the planes it touches, leaving the original
/// byte-identical. That is what lets `Document::clone` run per stroke and per
/// history state without copying the pixels.
#[test]
fn a_cloned_document_shares_its_planes_until_a_write_forks_them() {
    use crate::plane::shares;

    let rgba: Vec<u8> = (0..64).map(|i| (i * 7 % 251) as u8).collect();
    let mut doc = Document::from_rgba("cow", 4, 4, &rgba);
    let snapshot = doc.clone();

    assert!(shares(&doc.composite.data, &snapshot.composite.data));
    assert!(shares(
        &doc.layers[0].channels()[0].data,
        &snapshot.layers[0].channels()[0].data
    ));
    assert_eq!(doc.composite.data, snapshot.composite.data);

    let composite_before = doc.composite.data[0];
    let plane_before = doc.layers[0].channels()[0].data[0];
    let untouched_before = doc.layers[0].channels()[1].data[0];

    doc.composite
        .edit_data(|data| {
            data[0] = !composite_before;
        })
        .expect("pixel edit preserves geometry");
    doc.layers[0].channels_mut()[0].data[0] = !plane_before;

    assert!(!shares(&doc.composite.data, &snapshot.composite.data));
    assert!(!shares(
        &doc.layers[0].channels()[0].data,
        &snapshot.layers[0].channels()[0].data
    ));
    assert_eq!(
        snapshot.composite.data[0], composite_before,
        "old bytes survive"
    );
    assert_eq!(
        snapshot.layers[0].channels()[0].data[0],
        plane_before,
        "old bytes survive"
    );
    assert_eq!(doc.composite.data[0], !composite_before, "the write landed");
    assert!(
        shares(
            &doc.layers[0].channels()[1].data,
            &snapshot.layers[0].channels()[1].data
        ),
        "a plane nobody wrote is still shared"
    );
    assert_eq!(doc.layers[0].channels()[1].data[0], untouched_before);
}

#[test]
fn psd_rect_extent_saturates_instead_of_overflowing() {
    let rect = PsdRect {
        top: i32::MIN,
        left: i32::MIN,
        bottom: i32::MAX,
        right: i32::MAX,
    };
    assert_eq!((rect.width(), rect.height()), (i32::MAX, i32::MAX));
    let inverted = PsdRect {
        top: i32::MAX,
        left: i32::MAX,
        bottom: i32::MIN,
        right: i32::MIN,
    };
    assert_eq!(inverted.width(), i32::MIN);
}

#[test]
fn psd_rect_is_empty_covers_zero_inverted_and_huge() {
    let zero_width = PsdRect {
        top: 0,
        left: 4,
        bottom: 4,
        right: 4,
    };
    let zero_height = PsdRect {
        top: 4,
        left: 0,
        bottom: 4,
        right: 4,
    };
    let inverted = PsdRect {
        top: 4,
        left: 4,
        bottom: 0,
        right: 0,
    };
    assert!(zero_width.is_empty());
    assert!(zero_height.is_empty());
    assert!(inverted.is_empty());

    let huge = PsdRect {
        top: i32::MIN,
        left: i32::MIN,
        bottom: i32::MAX,
        right: i32::MAX,
    };
    assert!(!huge.is_empty(), "a saturating span is still a real rect");
}

#[test]
fn psd_rect_intersect_returns_none_when_disjoint_or_touching() {
    let a = PsdRect {
        top: 0,
        left: 0,
        bottom: 10,
        right: 10,
    };
    let overlap = PsdRect {
        top: 5,
        left: 5,
        bottom: 15,
        right: 15,
    };
    assert_eq!(
        a.intersect(overlap),
        Some(PsdRect {
            top: 5,
            left: 5,
            bottom: 10,
            right: 10,
        })
    );

    let touching = PsdRect {
        top: 0,
        left: 10,
        bottom: 10,
        right: 20,
    };
    let disjoint = PsdRect {
        top: 20,
        left: 20,
        bottom: 30,
        right: 30,
    };
    let inverted = PsdRect {
        top: 10,
        left: 10,
        bottom: 0,
        right: 0,
    };
    assert_eq!(a.intersect(touching), None);
    assert_eq!(a.intersect(disjoint), None);
    assert_eq!(a.intersect(inverted), None);
}

#[test]
fn psd_rect_clip_to_clamps_and_reports_a_miss() {
    let rect = PsdRect {
        top: -3,
        left: -2,
        bottom: 9,
        right: 8,
    };
    assert_eq!(
        rect.clip_to(10, 10),
        Some(PsdRect {
            top: 0,
            left: 0,
            bottom: 9,
            right: 8,
        })
    );

    let off_canvas = PsdRect {
        top: 20,
        left: 20,
        bottom: 30,
        right: 30,
    };
    assert_eq!(off_canvas.clip_to(10, 10), None);
    assert_eq!(PsdRect::default().clip_to(10, 10), None);
}

#[test]
fn psd_rect_union_is_the_bounding_box_without_an_empty_identity() {
    let a = PsdRect {
        top: 0,
        left: 0,
        bottom: 10,
        right: 10,
    };
    let b = PsdRect {
        top: 5,
        left: 5,
        bottom: 15,
        right: 15,
    };
    let expected = PsdRect {
        top: 0,
        left: 0,
        bottom: 15,
        right: 15,
    };
    assert_eq!(a.union(b), expected);

    let disjoint = PsdRect {
        top: 20,
        left: 20,
        bottom: 30,
        right: 30,
    };
    assert_eq!(
        a.union(disjoint),
        PsdRect {
            top: 0,
            left: 0,
            bottom: 30,
            right: 30,
        }
    );

    let empty = PsdRect::default();
    assert_eq!(
        empty.union(a),
        PsdRect {
            top: 0,
            left: 0,
            bottom: 10,
            right: 10,
        },
        "an empty rect is not the identity"
    );
}

#[test]
fn psd_rect_grow_saturates_at_the_i32_limits() {
    let full = PsdRect {
        top: i32::MIN,
        left: i32::MIN,
        bottom: i32::MAX,
        right: i32::MAX,
    };
    assert_eq!(full.grow(5), full);

    let rect = PsdRect {
        top: 0,
        left: 0,
        bottom: 10,
        right: 10,
    };
    assert_eq!(
        rect.grow(5),
        PsdRect {
            top: -5,
            left: -5,
            bottom: 15,
            right: 15,
        }
    );
    assert_eq!(
        rect.grow(-2),
        PsdRect {
            top: 2,
            left: 2,
            bottom: 8,
            right: 8,
        },
        "a negative pad shrinks inward"
    );
}

#[test]
fn content_digest_is_stable_and_sensitive_to_bytes() {
    assert_eq!(content_digest(b"layer"), content_digest(b"layer"));
    assert_ne!(content_digest(b"layer"), content_digest(b"layers"));
}

#[test]
fn payload_digest_hashes_a_literal_built_payload() {
    let mut so = SmartObject::default();
    so.set_payload(b"abc".to_vec());
    assert_ne!(
        so.payload_digest, 0,
        "a literal leaves the stored digest set"
    );
    assert_eq!(so.payload_digest(), content_digest(b"abc"));
}

#[test]
fn shared_smart_object_payload_preserves_its_cached_identity() {
    let source = SmartObject::default().with_payload(vec![19; 65_535]);
    let mut placed = SmartObject::default().with_payload(vec![1, 2, 3]);
    placed.share_payload_from(&source);
    assert!(placed.payload_shares(&source));
    assert_ne!(placed.payload_digest, 0);
    assert_eq!(placed.payload_digest, source.payload_digest);
    assert_eq!(placed.payload(), source.payload());
}

#[test]
fn smart_object_equality_ignores_the_payload_digest() {
    let mut a = SmartObject::default();
    a.set_payload(b"abc".to_vec());
    let b = a.clone();
    a.payload_digest = 42;
    assert_eq!(a, b, "the digest is cache metadata, not content");
}

fn cow_layer() -> Layer {
    let rect = PsdRect {
        top: 0,
        left: 0,
        bottom: 2,
        right: 2,
    };
    let mut parts = crate::LayerParts {
        rect,
        extra_blocks: vec![LayerBlock {
            key: *b"lfx2",
            data: vec![1, 2, 3].into(),
        }],
        raw_channels: vec![RawChannel {
            id: 3,
            data: vec![4, 5, 6].into(),
        }],
        blending_ranges: vec![7, 8].into(),
        mask: Some(LayerMask {
            rect,
            data: Some(vec![9, 10].into()),
            extra: vec![11].into(),
            ..Default::default()
        }),
        adjustment: Some(AdjustmentData {
            key: *b"levl",
            data: vec![12, 13].into(),
        }),
        smart_object: Some(SmartObject {
            config_descriptor: vec![14, 15].into(),
            payload: Some(vec![9, 9, 9].into()),
            smart_filters: vec![SmartFilter {
                options: vec![16].into(),
                ..Default::default()
            }],
            ..Default::default()
        }),
        type_tool: Some(TypeTool {
            transform: [0.0; 6],
            text: String::new(),
            bounds: [0; 4],
            text_desc: vec![17].into(),
            warp_desc: vec![18].into(),
            fonts: Vec::new(),
            style: None,
            vertical: false,
            box_bounds: None,
            path: None,
        }),
        children: LayerStack::from_layers(vec![crate::Layer::from_parts(
            crate::LayerParts {
                name: "child".into(),
                ..Default::default()
            },
            crate::LayerContent::Pixel,
        )]),
        source_channels: Some(SourceChannels::new(
            BitDepth::Sixteen,
            rect,
            vec![
                (0, Samples::U16(vec![1; 4].into())),
                (1, Samples::U16(vec![2; 4].into())),
            ],
        )),
        ..Default::default()
    };
    let smart = Layer::new(crate::LayerContent::SmartObject(std::sync::Arc::new(
        parts.smart_object.take().unwrap(),
    )));
    let text = Layer::new(crate::LayerContent::Text(Some(std::sync::Arc::new(
        parts.type_tool.take().unwrap(),
    ))));
    let mut children = parts.children.as_slice().to_vec();
    children.extend([smart, text]);
    Layer::from_parts(
        parts,
        crate::LayerContent::Group(LayerStack::from_layers(children)),
    )
}

#[test]
fn a_bare_pixel_buffer_is_8_bit() {
    let buf = PixelBuffer::new(2, 2, 3);
    let _: &Plane<u8> = &buf.data;
    assert_eq!(buf.data.len(), 12);
}

#[test]
fn a_wider_sample_buffer_is_expressible() {
    let buf: PixelBuffer<u16> = PixelBuffer::new(2, 2, 3);
    let _: &Plane<u16> = &buf.data;
    assert_eq!(buf.data.len(), 12);
}

#[test]
fn a_document_clone_shares_retained_samples() {
    let mut doc = Document::new(2, 2, ColorMode::Rgb, BitDepth::Sixteen);
    doc.source
        .set_native(
            Some(BitDepth::Sixteen),
            Some(SourcePlanes {
                depth: BitDepth::Sixteen,
                width: 2,
                height: 2,
                samples: Samples::U16(vec![1; 12].into()),
            }),
        )
        .expect("valid native source");
    let clone = doc.clone();
    let a = &doc.source.planes().as_ref().unwrap().samples;
    let b = &clone.source.planes().as_ref().unwrap().samples;
    assert!(matches!((a, b), (Samples::U16(a), Samples::U16(b)) if a.shares(b)));
}

#[test]
fn a_document_clone_shares_native_samples_and_payload() {
    let mut doc = Document::new(2, 2, ColorMode::Rgb, BitDepth::Sixteen);
    doc.source
        .set_native(
            Some(BitDepth::Sixteen),
            Some(SourcePlanes {
                depth: BitDepth::Sixteen,
                width: 2,
                height: 2,
                samples: Samples::U16(vec![1; 12].into()),
            }),
        )
        .expect("valid native source");
    doc.layers = LayerStack::from_layers(vec![cow_layer()]);
    let clone = doc.clone();
    assert_eq!(doc, clone);
    let a = &doc.layers[0].source_channels.as_ref().unwrap().planes[0].1;
    let b = &clone.layers[0].source_channels.as_ref().unwrap().planes[0].1;
    assert!(matches!((a, b), (Samples::U16(a), Samples::U16(b)) if a.shares(b)));
    let a = doc.layers[0].children()[1]
        .smart_object()
        .unwrap()
        .payload
        .as_ref()
        .unwrap();
    let b = clone.layers[0].children()[1]
        .smart_object()
        .unwrap()
        .payload
        .as_ref()
        .unwrap();
    assert!(a.shares(b));
}

#[test]
fn a_smart_object_payload_and_raw_section_share() {
    let mut doc = Document::new(1, 1, ColorMode::Rgb, BitDepth::Eight);
    doc.layer_section_extra = vec![1, 2, 3].into();
    doc.layers = LayerStack::from_layers(vec![Layer::new(crate::LayerContent::SmartObject(
        std::sync::Arc::new(SmartObject::default().with_payload(vec![4, 5, 6])),
    ))]);
    let clone = doc.clone();
    assert!(doc.layer_section_extra.shares(&clone.layer_section_extra));
    let a = doc.layers[0]
        .smart_object()
        .unwrap()
        .payload
        .as_ref()
        .unwrap();
    let b = clone.layers[0]
        .smart_object()
        .unwrap()
        .payload
        .as_ref()
        .unwrap();
    assert!(a.shares(b));
}

#[test]
fn a_layer_clone_shares_blocks_and_children() {
    let layer = cow_layer();
    let clone = layer.clone();
    assert!(layer.extra_blocks()[0]
        .data
        .shares(&clone.extra_blocks()[0].data));
    assert!(layer.raw_channels()[0]
        .data
        .shares(&clone.raw_channels()[0].data));
    assert!(layer.blending_ranges.shares(&clone.blending_ranges));
    assert!(layer
        .mask
        .as_ref()
        .unwrap()
        .extra
        .shares(&clone.mask.as_ref().unwrap().extra));
    assert!(layer
        .mask
        .as_ref()
        .unwrap()
        .data
        .as_ref()
        .unwrap()
        .shares(clone.mask.as_ref().unwrap().data.as_ref().unwrap()));
    assert!(layer
        .adjustment()
        .unwrap()
        .data
        .shares(&clone.adjustment().unwrap().data));
    assert!(layer.children()[1]
        .smart_object()
        .unwrap()
        .config_descriptor
        .shares(
            &clone.children()[1]
                .smart_object()
                .unwrap()
                .config_descriptor
        ));
    assert!(layer.children()[1].smart_object().unwrap().smart_filters[0]
        .options
        .shares(&clone.children()[1].smart_object().unwrap().smart_filters[0].options));
    assert!(layer.children()[2]
        .type_tool()
        .unwrap()
        .text_desc
        .shares(&clone.children()[2].type_tool().unwrap().text_desc));
    assert!(layer.children()[2]
        .type_tool()
        .unwrap()
        .warp_desc
        .shares(&clone.children()[2].type_tool().unwrap().warp_desc));
    assert_eq!(
        layer.children().as_slice().as_ptr(),
        clone.children().as_slice().as_ptr()
    );
}

#[test]
fn a_document_clone_shares_preserved_blocks() {
    let mut doc = Document::new(1, 1, ColorMode::Rgb, BitDepth::Eight);
    doc.source.set_original_profile(Some(vec![1, 2].into()));
    doc.source.set_working_profile(Some(vec![3, 4].into()));
    doc.color_mode_data = vec![5].into();
    doc.image_resources = vec![6].into();
    doc.global_layer_mask = vec![7].into();
    doc.layer_section_extra = vec![8].into();
    let clone = doc.clone();
    assert!(doc
        .source
        .original_profile()
        .as_ref()
        .unwrap()
        .shares(clone.source.original_profile().as_ref().unwrap()));
    assert!(doc
        .source
        .working_profile()
        .as_ref()
        .unwrap()
        .shares(clone.source.working_profile().as_ref().unwrap()));
    assert!(doc.color_mode_data.shares(&clone.color_mode_data));
    assert!(doc.image_resources.shares(&clone.image_resources));
    assert!(doc.global_layer_mask.shares(&clone.global_layer_mask));
    assert!(doc.layer_section_extra.shares(&clone.layer_section_extra));
}

#[test]
fn a_written_store_forks_alone() {
    let mut doc = Document::new(1, 1, ColorMode::Rgb, BitDepth::Eight);
    doc.layer_section_extra = vec![1, 2].into();
    doc.layers = LayerStack::from_layers(vec![Layer::new(crate::LayerContent::SmartObject(
        std::sync::Arc::new(SmartObject::default().with_payload(vec![3, 4])),
    ))]);
    let clone = doc.clone();
    doc.layer_section_extra.as_mut_slice()[0] = 9;
    assert!(!doc.layer_section_extra.shares(&clone.layer_section_extra));
    let a = doc.layers[0]
        .smart_object()
        .unwrap()
        .payload
        .as_ref()
        .unwrap();
    let b = clone.layers[0]
        .smart_object()
        .unwrap()
        .payload
        .as_ref()
        .unwrap();
    assert!(a.shares(b), "an unrelated store must keep sharing");
}

#[test]
fn shadows_highlights_slots_round_trip() {
    let params = ShadowsHighlightsParams {
        shadows_amount: 60.0,
        highlights_amount: 15.0,
        local: Some(ShadowsHighlightsOptions {
            shadows_radius: 120.0,
            midtone_contrast: -25.0,
            ..ShadowsHighlightsOptions::FACTORY
        }),
    };
    let slots = params.to_slots();
    assert_eq!(ShadowsHighlightsParams::from_slots(&slots), Some(params));
    assert_eq!(ShadowsHighlightsParams::from_slots(&slots[..10]), None);
    let mut out_of_range = slots;
    out_of_range[0] = 101.0;
    assert_eq!(ShadowsHighlightsParams::from_slots(&out_of_range), None);
}

#[test]
fn variations_slots_round_trip() {
    let params = VariationsParams {
        shadows: VariationsBand {
            color: [10.0, -20.0, 30.0],
            lightness: 5.0,
        },
        midtones: VariationsBand {
            color: [-15.0, 25.0, -35.0],
            lightness: -10.0,
        },
        highlights: VariationsBand {
            color: [40.0, 0.0, -50.0],
            lightness: 15.0,
        },
        saturation: -25.0,
    };
    let slots = params.to_slots();
    assert_eq!(slots.len(), VariationsParams::SLOTS);
    assert_eq!(VariationsParams::from_slots(&slots), Some(params));
    assert_eq!(VariationsParams::from_slots(&slots[..12]), None);
    let mut out_of_range = slots;
    out_of_range[12] = 101.0;
    assert_eq!(VariationsParams::from_slots(&out_of_range), None);
    let mut non_finite = slots;
    non_finite[4] = f64::NAN;
    assert_eq!(VariationsParams::from_slots(&non_finite), None);
}
