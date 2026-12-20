use super::*;
use pictura_codec::LENS_CORRECTION_FILTER_NAME;
use pictura_core::{BitDepth, ColorMode, FilterMask, LayerStack, SmartObject, SmartObjectKind};

/// The profile slots after the dialog's 16: no sub-profile, no coefficients.
const NO_PROFILE: [f64; 20] = [
    0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 1.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0,
    0.0,
];

/// A Lens Correction smart filter carrying `slots`, built through the codec
/// so the options bytes are the ones a commit would write.
fn lens_filter(slots: &[f64]) -> SmartFilter {
    let mut layer = pictura_codec::layer_from_parts(pictura_core::LayerParts {
        smart_object: Some({
            let mut so = SmartObject::default();
            so.kind = SmartObjectKind::Embedded;
            so.with_payload(b"8BPS\x00\x01x".to_vec())
        }),
        ..Default::default()
    });
    pictura_codec::attach_lens_correction_filter(&mut layer, slots, None).expect("attaches");
    layer.smart_object().expect("smart object").smart_filters[0].clone()
}

#[test]
fn lens_correction_renders_the_chain() {
    let mut slots = vec![
        1.0, 0.0, 0.0, 1.0, 1.0, 0.0, 25.0, 0.0, 0.0, 0.0, 0.0, 50.0, 0.0, 0.0, 0.0, 100.0,
    ];
    slots.extend(NO_PROFILE);
    let filter = lens_filter(&slots);
    let base = PixelBuffer {
        width: 8,
        height: 8,
        channels: 4,
        data: (0..8 * 8 * 4)
            .map(|i| (i * 7) as u8)
            .collect::<Vec<u8>>()
            .into(),
    };
    let chained = apply_smart_filter_chain(&base, std::slice::from_ref(&filter), true);

    let params = LensCorrectionParams::from_slots(&slots).expect("maps");
    let mut expected = base.clone();
    pictura_filters::apply(&Filter::LensCorrection { params }, &mut expected).expect("applies");
    assert_eq!(chained.data.as_ref(), expected.data.as_ref());
    assert_ne!(chained.data.as_ref(), base.data.as_ref());
}

#[test]
fn camera_raw_geometry_filter_keeps_the_layer_buffer_size() {
    let mut layer = pictura_codec::layer_from_parts(pictura_core::LayerParts {
        smart_object: Some({
            let mut so = SmartObject::default();
            so.kind = SmartObjectKind::Embedded;
            so.with_payload(b"8BPS\x00\x01x".to_vec())
        }),
        ..Default::default()
    });
    let settings = PicturaRawSettings {
        tools: pictura_core::RawTools {
            rotation: Some(1),
            ..Default::default()
        },
        ..Default::default()
    };
    pictura_codec::attach_pictura_raw_filter(&mut layer, &settings, None).expect("attaches");
    let filter = layer.smart_object().expect("smart object").smart_filters[0].clone();
    let base = translucent();
    let out = apply_smart_filter_chain(&base, std::slice::from_ref(&filter), true);
    assert_eq!((out.width, out.height), (base.width, base.height));
}

#[test]
fn unmappable_slots_are_refused() {
    // A profile id past the bundled set makes the filter undecodable.
    let options = pictura_codec::write_descriptor(&pictura_codec::DescValue::Object {
        name: String::new(),
        class_id: b"x".to_vec(),
        items: vec![(b"Prof".to_vec(), pictura_codec::DescValue::Long(999))],
    });
    let filter = SmartFilter {
        filter_id: LENS_CORRECTION_FILTER_ID,
        name: LENS_CORRECTION_FILTER_NAME.to_string(),
        enabled: true,
        options: options.into(),
        ..Default::default()
    };
    assert!(decode_smart_filter(&filter).is_none());

    // A wrong slot count never reaches the mapping through the codec (decode
    // always returns 36), so check the mapping directly.
    assert!(LensCorrectionParams::from_slots(&[0.0; 15]).is_none());
}

fn base_buffer() -> PixelBuffer {
    PixelBuffer {
        width: 4,
        height: 4,
        channels: 4,
        data: (0..64).map(|i| (i * 7) as u8).collect::<Vec<u8>>().into(),
    }
}

fn distortion_filter() -> SmartFilter {
    let mut slots = vec![
        1.0, 0.0, 0.0, 1.0, 1.0, 0.0, 40.0, 0.0, 0.0, 0.0, 0.0, 50.0, 0.0, 0.0, 0.0, 100.0,
    ];
    slots.extend(NO_PROFILE);
    lens_filter(&slots)
}

#[test]
fn the_chain_renders_through_the_mask() {
    let filter = distortion_filter();
    // The left column is masked out, the rest applies.
    let mut coverage = vec![255u8; 16];
    for y in 0..4 {
        coverage[y * 4] = 0;
    }
    let so = {
        let mut so = SmartObject::default();
        so.smart_filters = vec![filter.clone()];
        so.smart_filters_enabled = true;
        so.filter_mask_enabled = true;
        so.filter_mask_extend_with_white = true;
        so.filter_mask = Some(FilterMask {
            rect: PsdRect {
                top: 0,
                left: 0,
                bottom: 4,
                right: 4,
            },
            data: coverage.into(),
        });
        so
    };
    let base = base_buffer();
    let out = apply_masked_chain(&base, &so, [0, 0]);
    let filtered = apply_smart_filter_chain(&base, std::slice::from_ref(&filter), true);
    assert_ne!(
        filtered.data.as_ref(),
        base.data.as_ref(),
        "the filter changes pixels"
    );
    for y in 0..4usize {
        let i = y * 4;
        assert_eq!(
            out.data[i], base.data[i],
            "masked-out pixel keeps the source"
        );
        assert_eq!(
            out.data[i + 1],
            filtered.data[i + 1],
            "unmasked pixel is filtered"
        );
    }
}

#[test]
fn a_layer_without_a_mask_is_unchanged() {
    let filter = distortion_filter();
    let so = {
        let mut so = SmartObject::default();
        so.smart_filters = vec![filter.clone()];
        so.smart_filters_enabled = true;
        so.filter_mask = None;
        so
    };
    let base = base_buffer();
    let out = apply_masked_chain(&base, &so, [0, 0]);
    let filtered = apply_smart_filter_chain(&base, std::slice::from_ref(&filter), true);
    assert_eq!(out.data.as_ref(), filtered.data.as_ref());
}

fn source_payload() -> Vec<u8> {
    let mut d = Document::new(4, 4, ColorMode::Rgb, BitDepth::Eight);
    let n = 4 * 4;
    for y in 0..4 {
        for x in 0..4 {
            let i = y * 4 + x;
            d.composite
                .edit_data(|data| {
                    data[i] = (x * 60) as u8;
                })
                .expect("pixel edit preserves geometry");
            d.composite
                .edit_data(|data| {
                    data[n + i] = (y * 60) as u8;
                })
                .expect("pixel edit preserves geometry");
            d.composite
                .edit_data(|data| {
                    data[2 * n + i] = ((x + y) * 30) as u8;
                })
                .expect("pixel edit preserves geometry");
        }
    }
    pictura_codec::write_psd(&d).expect("source writes")
}

#[test]
fn the_production_composite_honours_the_filter_mask() {
    let mut coverage = vec![255u8; 16];
    for y in 0..4 {
        coverage[y * 4] = 0;
    }
    let mut so = SmartObject::default();
    so.kind = SmartObjectKind::Embedded;
    so.set_payload(source_payload());
    so.smart_filters = vec![distortion_filter()];
    so.smart_filters_enabled = true;
    so.filter_mask_enabled = true;
    so.filter_mask = Some(FilterMask {
        rect: PsdRect {
            top: 0,
            left: 0,
            bottom: 4,
            right: 4,
        },
        data: coverage.into(),
    });
    let masked = pictura_codec::layer_from_parts(pictura_core::LayerParts {
        rect: PsdRect {
            top: 0,
            left: 0,
            bottom: 4,
            right: 4,
        },
        smart_object: Some(so.clone()),
        ..Default::default()
    });
    let mut plain_so = so.clone();
    plain_so.smart_filters.clear();
    plain_so.filter_mask = None;
    let plain = pictura_codec::layer_from_parts(pictura_core::LayerParts {
        rect: masked.rect,
        smart_object: Some(plain_so),
        ..Default::default()
    });
    let mut unmasked_so = so;
    unmasked_so.filter_mask = None;
    let unmasked = pictura_codec::layer_from_parts(pictura_core::LayerParts {
        rect: masked.rect,
        smart_object: Some(unmasked_so),
        ..Default::default()
    });
    let render = |layer: Layer| {
        let mut d = Document::new(4, 4, ColorMode::Rgb, BitDepth::Eight);
        d.layers = LayerStack::from_layers(vec![layer]);
        crate::composite_rgba(&d)
    };
    let masked_out = render(masked);
    let unmasked_out = render(unmasked);
    let plain_out = render(plain);
    assert_ne!(
        masked_out.data, unmasked_out.data,
        "the filter mask changes the composite"
    );
    for y in 0..4 {
        let i = y * 4;
        assert_eq!(
            masked_out.data[i], plain_out.data[i],
            "masked-out pixel keeps the unfiltered source"
        );
    }
}

fn generic_record(kinds: &[&str], gallery: bool) -> SmartFilter {
    let steps: Vec<_> = kinds
        .iter()
        .map(|kind| pictura_codec::FilterStep {
            kind: kind.to_string(),
            slots: catalogue::descriptor(kind).expect("kind").defaults(),
            ..Default::default()
        })
        .collect();
    SmartFilter {
        filter_id: PICTURA_FILTER_ID,
        name: "x".into(),
        enabled: true,
        options: pictura_codec::encode_pictura_filter(&steps, gallery).into(),
        ..Default::default()
    }
}

/// An 8x8 gradient whose right half is partly transparent.
fn translucent() -> PixelBuffer {
    let mut data: Vec<u8> = (0..8 * 8 * 4).map(|i| (i * 11 % 251) as u8).collect();
    for y in 0..8 {
        for x in 0..8 {
            data[3 * 64 + y * 8 + x] = if x < 4 { 255 } else { 90 };
        }
    }
    PixelBuffer {
        width: 8,
        height: 8,
        channels: 4,
        data: data.into(),
    }
}

/// `base` filtered destructively, as a raster layer.
fn destructive(base: &PixelBuffer, kinds: &[&str]) -> Vec<u8> {
    let plane = 64;
    let mut layer = pictura_codec::layer_from_parts(pictura_core::LayerParts {
        rect: PsdRect {
            top: 0,
            left: 0,
            bottom: 8,
            right: 8,
        },
        ..Default::default()
    });
    for (c, id) in [0i16, 1, 2, -1].into_iter().enumerate() {
        layer.channels_mut().push(Channel {
            id,
            data: base.data[c * plane..(c + 1) * plane].to_vec().into(),
        });
    }
    for kind in kinds {
        let filter =
            pictura_filters::catalogue::default_filter(catalogue::descriptor(kind).unwrap().kind)
                .unwrap();
        crate::apply_filter(&mut layer, &filter, None, false).expect("applies");
    }
    let mut out = Vec::new();
    for id in [0i16, 1, 2, -1] {
        out.extend_from_slice(&layer.channels().iter().find(|c| c.id == id).unwrap().data);
    }
    out
}

#[test]
fn generic_record_matches_destructive_apply() {
    let base = translucent();
    let record = generic_record(&["gaussian-blur"], false);
    assert!(matches!(
        decode_smart_filter(&record),
        Some(SmartFilterOp::Filters(_))
    ));
    let out = apply_smart_filter_chain(&base, std::slice::from_ref(&record), true);
    assert_ne!(
        out.data.as_ref(),
        base.data.as_ref(),
        "the blur changes pixels"
    );
    assert_eq!(out.data.to_vec(), destructive(&base, &["gaussian-blur"]));
}

#[test]
fn gallery_steps_apply_in_order() {
    let base = translucent();
    let kinds = ["gaussian-blur", "emboss"];
    let record = generic_record(&kinds, true);
    let out = apply_smart_filter_chain(&base, std::slice::from_ref(&record), true);
    assert_eq!(out.data.to_vec(), destructive(&base, &kinds));
    assert_ne!(
        out.data.to_vec(),
        destructive(&base, &["emboss", "gaussian-blur"]),
        "the order matters"
    );
}

#[test]
fn excluded_kind_is_undecodable() {
    let record = SmartFilter {
        filter_id: PICTURA_FILTER_ID,
        name: "Liquify".into(),
        enabled: true,
        options: pictura_codec::encode_pictura_filter(
            &[pictura_codec::FilterStep {
                kind: "liquify".into(),
                slots: Vec::new(),
                ..Default::default()
            }],
            false,
        )
        .into(),
        ..Default::default()
    };
    assert!(decode_smart_filter(&record).is_none());
    let unknown = SmartFilter {
        options: pictura_codec::encode_pictura_filter(
            &[pictura_codec::FilterStep {
                kind: "no-such-filter".into(),
                slots: Vec::new(),
                ..Default::default()
            }],
            false,
        )
        .into(),
        ..record
    };
    assert!(decode_smart_filter(&unknown).is_none());
}

fn as_layer(buffer: &PixelBuffer) -> Layer {
    let plane = buffer.pixel_count();
    let mut layer = pictura_codec::layer_from_parts(pictura_core::LayerParts {
        rect: PsdRect {
            top: 0,
            left: 0,
            bottom: buffer.height as i32,
            right: buffer.width as i32,
        },
        ..Default::default()
    });
    for (c, id) in [0i16, 1, 2, -1].into_iter().enumerate() {
        layer.channels_mut().push(Channel {
            id,
            data: buffer.data[c * plane..(c + 1) * plane].to_vec().into(),
        });
    }
    layer
}

fn fade_reference(
    input: &PixelBuffer,
    output: &PixelBuffer,
    mode: BlendMode,
    opacity: u8,
) -> PixelBuffer {
    let faded = pictura_filters::fade_layer(
        &as_layer(input),
        &as_layer(output),
        &pictura_filters::Fade { opacity, mode },
    );
    let plane = input.pixel_count();
    let mut data = vec![0u8; 4 * plane];
    for (c, id) in [0i16, 1, 2, -1].into_iter().enumerate() {
        let channel = faded
            .channels()
            .iter()
            .find(|channel| channel.id == id)
            .expect("channel");
        data[c * plane..(c + 1) * plane].copy_from_slice(&channel.data.as_slice()[..plane]);
    }
    PixelBuffer {
        width: input.width,
        height: input.height,
        channels: 4,
        data: data.into(),
    }
}

#[test]
fn blend_mode_and_opacity_shape_the_chain() {
    let base = translucent();
    let mut record = generic_record(&["gaussian-blur"], false);
    let filtered = apply_smart_filter_chain(&base, std::slice::from_ref(&record), true);
    assert_eq!(
        filtered.data.to_vec(),
        destructive(&base, &["gaussian-blur"])
    );

    record.opacity = 0;
    let none = apply_smart_filter_chain(&base, std::slice::from_ref(&record), true);
    assert_eq!(none.data, base.data, "opacity 0 is the exact input");

    record.blend_mode = BlendMode::Multiply;
    record.opacity = 50;
    let blended = apply_smart_filter_chain(&base, std::slice::from_ref(&record), true);
    assert_eq!(
        blended.data,
        fade_reference(&base, &filtered, BlendMode::Multiply, 50).data,
        "Multiply at 50% matches Fade semantics"
    );

    record.blend_mode = BlendMode::Normal;
    let faded = apply_smart_filter_chain(&base, std::slice::from_ref(&record), true);
    assert_eq!(
        faded.data,
        fade_reference(&base, &filtered, BlendMode::Normal, 50).data,
        "Normal at 50% matches Fade semantics"
    );
}

#[test]
fn bake_applies_blend_options() {
    let base = translucent();
    let mut record = generic_record(&["gaussian-blur"], false);
    record.blend_mode = BlendMode::Multiply;
    record.opacity = 50;
    let mut so = SmartObject::default();
    so.smart_filters = vec![record.clone()];
    so.smart_filters_enabled = true;
    let layer = pictura_codec::layer_from_parts(pictura_core::LayerParts {
        rect: PsdRect {
            top: 0,
            left: 0,
            bottom: 8,
            right: 8,
        },
        smart_object: Some(so),
        ..Default::default()
    });
    let plane = base.pixel_count();
    let channels: Vec<Channel> = [0i16, 1, 2, -1]
        .into_iter()
        .enumerate()
        .map(|(c, id)| Channel {
            id,
            data: base.data[c * plane..(c + 1) * plane].to_vec().into(),
        })
        .collect();
    let baked = bake_smart_source_preview(&layer, channels).expect("bakes");
    let expected = apply_smart_filter_chain(&base, &[record], true);
    for (c, id) in [0i16, 1, 2, -1].into_iter().enumerate() {
        let channel = baked
            .iter()
            .find(|channel| channel.id == id)
            .expect("baked channel");
        assert_eq!(
            channel.data.as_slice(),
            &expected.data[c * plane..(c + 1) * plane]
        );
    }
}

#[test]
fn bake_refuses_malformed_preserved_blend_options() {
    use pictura_codec::DescValue;
    let desc = DescValue::Object {
        name: String::new(),
        class_id: b"null".to_vec(),
        items: vec![(
            b"filterFX".to_vec(),
            DescValue::Object {
                name: String::new(),
                class_id: b"null".to_vec(),
                items: vec![(
                    b"filterFXList".to_vec(),
                    DescValue::List(vec![DescValue::Object {
                        name: String::new(),
                        class_id: b"null".to_vec(),
                        items: vec![
                            (b"filterID".to_vec(), DescValue::Long(4242)),
                            (
                                b"blendOptions".to_vec(),
                                DescValue::Object {
                                    name: String::new(),
                                    class_id: b"null".to_vec(),
                                    items: vec![(
                                        b"Md  ".to_vec(),
                                        DescValue::Enum {
                                            kind: b"BlnM".to_vec(),
                                            value: b"Zzzz".to_vec(),
                                        },
                                    )],
                                },
                            ),
                        ],
                    }]),
                )],
            },
        )],
    };
    let mut data = b"soLD".to_vec();
    data.extend_from_slice(&4u32.to_be_bytes());
    data.extend_from_slice(&pictura_codec::write_descriptor(&desc));
    while !data.len().is_multiple_of(4) {
        data.push(0);
    }
    let mut so = SmartObject::default();
    so.config_descriptor = data.into();
    let layer = pictura_codec::layer_from_parts(pictura_core::LayerParts {
        rect: PsdRect {
            top: 0,
            left: 0,
            bottom: 8,
            right: 8,
        },
        smart_object: Some(so),
        ..Default::default()
    });
    let base = translucent();
    let plane = base.pixel_count();
    let channels: Vec<Channel> = [0i16, 1, 2, -1]
        .into_iter()
        .enumerate()
        .map(|(c, id)| Channel {
            id,
            data: base.data[c * plane..(c + 1) * plane].to_vec().into(),
        })
        .collect();
    assert!(
        bake_smart_source_preview(&layer, channels).is_none(),
        "a malformed preserved blendOptions refuses to bake"
    );
}

#[test]
fn typed_blend_change_invalidates_chain_cache() {
    let mut so = SmartObject::default();
    so.kind = SmartObjectKind::Embedded;
    so.set_payload(source_payload());
    so.smart_filters = vec![distortion_filter()];
    so.smart_filters_enabled = true;
    let layer = |object: SmartObject| {
        pictura_codec::layer_from_parts(pictura_core::LayerParts {
            rect: PsdRect {
                top: 0,
                left: 0,
                bottom: 4,
                right: 4,
            },
            smart_object: Some(object),
            ..Default::default()
        })
    };
    let render = |object: SmartObject| {
        let mut doc = Document::new(4, 4, ColorMode::Rgb, BitDepth::Eight);
        doc.layers = LayerStack::from_layers(vec![layer(object)]);
        crate::composite_rgba(&doc)
    };
    let mut plain = so.clone();
    plain.smart_filters.clear();
    let plain_out = render(plain);
    let full = render(so.clone());
    let mut faded = so;
    faded.smart_filters[0].opacity = 0;
    let faded_out = render(faded);
    assert_ne!(
        full.data, plain_out.data,
        "the filter changes the composite"
    );
    assert_eq!(
        faded_out.data, plain_out.data,
        "the typed opacity edit invalidates the chain cache"
    );
}
