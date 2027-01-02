//! Tests for the Pictura Raw settings codec and smart-filter attachment.

use super::*;
use crate::common::Reader;
use crate::descriptor::{self, get_object_item, DescValue};
use crate::smart_filter::{append_smart_filter, attach_smart_filter, object, replace_smart_filter};
use pictura_core::{
    BlendMode, CameraCalibration, CrsSettings, Detail, Document, Effects, Hsl, Layer, LayerBlock,
    Lens, PicturaRawSettings, RawMode, SmartFilter, SmartObject, SmartObjectKind, SplitToning,
    ToneCurve,
};
use std::path::PathBuf;

fn embedded_layer() -> Layer {
    crate::layer_from_parts(pictura_core::LayerParts {
        name: "L".into(),
        rect: pictura_core::PsdRect {
            top: 0,
            left: 0,
            bottom: 2,
            right: 2,
        },
        smart_object: Some(
            {
                let mut so = SmartObject::default();
                so.kind = SmartObjectKind::Embedded;
                so.filename = "src.psd".into();
                so
            }
            .with_payload(b"8BPS\x00\x01not-a-real-psd".to_vec()),
        ),
        ..Default::default()
    })
}

/// A settings value with every modeled tab populated.
fn full_settings() -> PicturaRawSettings {
    PicturaRawSettings {
        basic: CrsSettings {
            temperature: Some(20.0),
            tint: Some(-5.0),
            exposure: Some(0.75),
            contrast: Some(-10.0),
            highlights: Some(15.0),
            shadows: Some(-8.0),
            whites: Some(12.0),
            blacks: Some(-3.0),
            clarity: Some(6.0),
            vibrance: Some(-9.0),
            saturation: Some(4.0),
        },
        mode: RawMode {
            module: Some("Filter\0".into()),
            white_balance: Some(*b"Cst "),
            auto_wb_version: Some(1),
            settings_mode: Some(*b"Cst "),
            process_version: Some(20120000),
            grayscale: Some(false),
        },
        tone_curve: ToneCurve {
            parametric_shadows: Some(-6),
            parametric_darks: Some(-12),
            parametric_lights: Some(-14),
            parametric_highlights: Some(-15),
            shadow_split: Some(20),
            midtone_split: Some(54),
            highlight_split: Some(85),
            curve_rgb: vec![0, 0, 128, 140, 255, 255],
            curve_red: vec![0, 0, 100, 120, 255, 255],
            curve_green: vec![0, 0, 110, 130, 255, 255],
            curve_blue: vec![0, 0, 120, 140, 255, 255],
        },
        detail: Detail {
            sharpen_amount: Some(13),
            sharpen_radius: Some(1.1),
            sharpen_detail: Some(31),
            sharpen_masking: Some(5),
            noise_luminance: Some(6),
            noise_luminance_detail: Some(56),
            noise_luminance_contrast: Some(13),
            noise_color: Some(6),
            noise_color_detail: Some(40),
            noise_color_smoothness: Some(40),
        },
        hsl: Hsl {
            hue: [
                Some(6),
                Some(14),
                Some(6),
                Some(8),
                Some(17),
                Some(13),
                Some(9),
                Some(15),
            ],
            saturation: [
                Some(9),
                Some(13),
                Some(18),
                Some(21),
                Some(18),
                Some(14),
                Some(15),
                Some(18),
            ],
            luminance: [
                Some(14),
                Some(20),
                Some(17),
                Some(13),
                Some(13),
                Some(13),
                Some(18),
                Some(18),
            ],
            grayscale_mix: [
                Some(-10),
                Some(-19),
                Some(-23),
                Some(-27),
                Some(-18),
                Some(9),
                Some(15),
                Some(4),
            ],
        },
        split_toning: SplitToning {
            shadow_hue: Some(21),
            shadow_saturation: Some(9),
            highlight_hue: Some(27),
            highlight_saturation: Some(9),
            balance: Some(18),
        },
        lens: Lens {
            profile_enabled: Some(0),
            distortion: Some(-23),
            vignette_amount: Some(-17),
            vignette_midpoint: Some(52),
            perspective_vertical: Some(0),
            perspective_horizontal: Some(0),
            perspective_scale: Some(100),
            perspective_aspect: Some(0),
            perspective_upright: Some(0),
            rotate: Some(0.0),
            offset_x: Some(0.0),
            offset_y: Some(0.0),
            defringe_purple_amount: Some(2),
            defringe_purple_hue_lo: Some(26),
            defringe_purple_hue_hi: Some(72),
            defringe_green_amount: Some(2),
            defringe_green_hue_lo: Some(36),
            defringe_green_hue_hi: Some(64),
            ..Default::default()
        },
        effects: Effects {
            grain_amount: Some(9),
            grain_size: Some(6),
            grain_frequency: Some(13),
            dehaze: Some(14),
            vignette_amount: Some(-12),
            vignette_midpoint: Some(43),
            vignette_feather: Some(45),
            vignette_roundness: Some(-8),
            vignette_style: Some(1),
            vignette_highlights: Some(9),
            ..Default::default()
        },
        calibration: CameraCalibration {
            camera_profile: Some("Embedded\0".into()),
            profile_digest: Some("0123456789ABCDEF\0".into()),
            red_hue: Some(-13),
            red_saturation: Some(-17),
            green_hue: Some(-13),
            green_saturation: Some(-15),
            blue_hue: Some(-13),
            blue_saturation: Some(-17),
            shadow_tint: Some(-7),
            ..Default::default()
        },
        tools: Default::default(),
    }
}

#[test]
fn encode_decode_round_trips_the_set_fields() {
    let settings = full_settings();
    let fltr = encode_pictura_raw_fltr(&settings);
    let bytes = descriptor::write_descriptor(&fltr);
    assert_eq!(decode_pictura_raw_settings(&bytes), settings);
}

#[test]
fn default_settings_encode_no_controls() {
    let fltr = encode_pictura_raw_fltr(&PicturaRawSettings::default());
    let DescValue::Object { items, .. } = &fltr else {
        panic!("Fltr is an object");
    };
    assert!(items.is_empty(), "default settings write no keys");
}

#[test]
fn trailing_space_keys_are_four_bytes() {
    let bytes = descriptor::write_descriptor(&encode_pictura_raw_fltr(&full_settings()));
    let DescValue::Object { items, .. } = crate::camera_raw_options(&bytes).expect("Fltr parses")
    else {
        panic!("Fltr is an object");
    };
    for key in [&b"Crv "[..], b"LNR ", b"CNR ", b"STB "] {
        assert!(
            get_object_item(&items, key).is_some(),
            "key {:?} is present",
            String::from_utf8_lossy(key)
        );
    }
    for key in [&b"Crv"[..], b"LNR", b"CNR", b"STB"] {
        assert!(
            get_object_item(&items, key).is_none(),
            "unspaced {:?} is absent",
            String::from_utf8_lossy(key)
        );
    }
}

#[test]
fn decode_is_tolerant_of_missing_and_malformed() {
    assert_eq!(
        decode_pictura_raw_settings(&[]),
        PicturaRawSettings::default()
    );
    assert_eq!(
        decode_pictura_raw_settings(b"not a descriptor"),
        PicturaRawSettings::default()
    );
    let fltr = object(
        b"Adobe Camera Raw Filter",
        vec![
            (b"Temp", DescValue::Text("warm".into())),
            (b"Ex12", DescValue::Double(f64::NAN)),
            (b"Vibr", DescValue::Long(7)),
            (b"ShpR", DescValue::Text("nope".into())),
        ],
    );
    let decoded = decode_pictura_raw_settings(&descriptor::write_descriptor(&fltr));
    assert_eq!(
        decoded.basic.temperature, None,
        "a non-numeric key is ignored"
    );
    assert_eq!(
        decoded.basic.exposure, None,
        "a non-finite value is ignored"
    );
    assert_eq!(decoded.basic.vibrance, Some(7.0));
    assert_eq!(decoded.detail.sharpen_radius, None, "wrong type ignored");
}

#[test]
fn attach_authors_then_write_read_round_trips() {
    let settings = full_settings();
    let mut layer = embedded_layer();
    attach_pictura_raw_filter(&mut layer, &settings, None).expect("attach authors filterFX");
    let filter = &layer.smart_object().unwrap().smart_filters[0];
    assert_eq!(filter.filter_id, CAMERA_RAW_FILTER_ID);
    assert_eq!(decode_pictura_raw_settings(&filter.options), settings);

    let mut doc = Document::new(
        2,
        2,
        pictura_core::ColorMode::Rgb,
        pictura_core::BitDepth::Eight,
    );
    doc.layers = pictura_core::LayerStack::from_layers(vec![layer]);
    let bytes = crate::write_psd(&doc).expect("writes");
    let back = crate::read_psd(&bytes).expect("re-reads");
    let filter = &back.layers[0]
        .smart_object()
        .expect("embedded object resolves")
        .smart_filters[0];
    assert_eq!(filter.filter_id, CAMERA_RAW_FILTER_ID);
    assert_eq!(filter.name, CAMERA_RAW_FILTER_NAME);
    assert_eq!(decode_pictura_raw_settings(&filter.options), settings);
}

#[test]
fn reattach_without_a_preserved_block_updates_the_typed_filter() {
    let mut layer = embedded_layer();
    attach_pictura_raw_filter(&mut layer, &full_settings(), None).expect("first attach authors");
    let second = PicturaRawSettings {
        basic: CrsSettings {
            temperature: Some(-30.0),
            exposure: Some(-1.0),
            ..Default::default()
        },
        ..Default::default()
    };
    attach_pictura_raw_filter(&mut layer, &second, None).expect("re-attach updates in memory");
    let filter = &layer.smart_object().unwrap().smart_filters[0];
    assert_eq!(filter.filter_id, CAMERA_RAW_FILTER_ID);
    assert_eq!(decode_pictura_raw_settings(&filter.options), second);
}

#[test]
fn attach_inserts_into_a_preserved_sold_and_preserves_other_keys() {
    let so = {
        let mut so = SmartObject::default();
        so.uuid = "12345678-1234-1234-1234-123456789abc".into();
        so.kind = SmartObjectKind::Embedded;
        so
    }
    .with_payload(b"8BPS\x00\x01x".to_vec());
    let layer = embedded_layer();
    let data = crate::smart_writer::author_sold_block(&so, &layer, 2, 2);
    let mut layer = layer;
    crate::edit_layer(&mut layer, |parts| {
        parts.smart_object.as_mut().unwrap().uuid = so.uuid.clone();
    });
    crate::edit_layer(layer.as_mut(), |parts| {
        parts.extra_blocks.push(LayerBlock {
            key: *b"SoLd",
            data: data.into(),
        })
    });

    let settings = PicturaRawSettings {
        basic: CrsSettings {
            exposure: Some(1.5),
            ..Default::default()
        },
        ..Default::default()
    };
    attach_pictura_raw_filter(&mut layer, &settings, None).expect("inserts filterFX");
    assert_eq!(
        decode_pictura_raw_settings(&layer.smart_object().unwrap().smart_filters[0].options),
        settings
    );

    let bytes = crate::write_psd(&{
        let mut doc = Document::new(
            2,
            2,
            pictura_core::ColorMode::Rgb,
            pictura_core::BitDepth::Eight,
        );
        doc.layers = pictura_core::LayerStack::from_layers(vec![layer]);
        doc
    })
    .expect("writes");
    let back = crate::read_psd(&bytes).expect("re-reads");
    let filter = &back.layers[0].smart_object().unwrap().smart_filters[0];
    assert_eq!(filter.filter_id, CAMERA_RAW_FILTER_ID);
    assert_eq!(decode_pictura_raw_settings(&filter.options), settings);
}

/// Parse a preserved `SoLd`/`SoLE` block into `filterFXList[0]`'s items.
fn config_filter_entry(config_descriptor: &[u8]) -> Vec<(Vec<u8>, DescValue)> {
    let mut r = Reader::new(&config_descriptor[8..]);
    let DescValue::Object { items, .. } =
        descriptor::read_descriptor(&mut r).expect("descriptor parses")
    else {
        panic!("descriptor is an object");
    };
    let DescValue::Object {
        items: filter_fx, ..
    } = get_object_item(&items, b"filterFX").expect("filterFX present")
    else {
        panic!("filterFX is an object");
    };
    let DescValue::List(list) = get_object_item(filter_fx, b"filterFXList").expect("list") else {
        panic!("filterFXList is a list");
    };
    let DescValue::Object { items: entry, .. } = &list[0] else {
        panic!("entry is an object");
    };
    entry.clone()
}

const PRESERVE_KEYS: [&[u8]; 7] = [
    b"Upri", b"GuUr", b"Rtch", b"REye", b"LCs ", b"AuCA", b"TMMs",
];

#[test]
fn reattach_over_a_preserved_filter_keeps_unmodeled_keys() {
    let path =
        PathBuf::from(env!("CARGO_MANIFEST_DIR")).join("../../assets/test_with_smart_object02.psd");
    let Ok(bytes) = std::fs::read(&path) else {
        eprintln!("skipping: {} not found", path.display());
        return;
    };
    let mut doc = crate::read_psd(&bytes).expect("fixture parses");
    let layer = doc
        .layers
        .iter_mut()
        .find(|l| l.name == "Layer 1 copy")
        .expect("Layer 1 copy present");

    crate::set_smart_filter_blending(layer, 0, BlendMode::Multiply, 40)
        .expect("sets blend options");
    let settings = PicturaRawSettings {
        basic: CrsSettings {
            exposure: Some(1.25),
            ..Default::default()
        },
        ..Default::default()
    };
    attach_pictura_raw_filter(layer, &settings, None).expect("re-attach over the preserved entry");

    let written = crate::write_psd(&doc).expect("fixture writes");
    let back = crate::read_psd(&written).expect("written fixture re-reads");
    let so = back
        .layers
        .iter()
        .find(|l| l.name == "Layer 1 copy")
        .and_then(|l| l.smart_object())
        .expect("smart object survives a write");
    assert_eq!(
        so.smart_filters.len(),
        1,
        "the entry is replaced, not duplicated"
    );
    let filter = &so.smart_filters[0];
    assert_eq!(filter.filter_id, CAMERA_RAW_FILTER_ID);
    assert_eq!(
        decode_pictura_raw_settings(&filter.options).basic.exposure,
        Some(1.25)
    );
    assert_eq!(filter.blend_mode, BlendMode::Multiply);
    assert_eq!(filter.opacity, 40);

    let entry = config_filter_entry(&so.config_descriptor);
    assert!(
        get_object_item(&entry, b"blendOptions").is_some(),
        "the per-filter blendOptions survives the merge"
    );
    let DescValue::Object { items: fltr, .. } =
        get_object_item(&entry, b"Fltr").expect("Fltr present")
    else {
        panic!("Fltr is an object");
    };
    assert_eq!(
        get_object_item(fltr, b"AuCA"),
        Some(&DescValue::Long(0)),
        "an unmodeled Fltr key survives the merge"
    );
}

#[test]
fn reattach_a_generic_filter_replaces_only_its_own_entry() {
    let options =
        descriptor::write_descriptor(&object(b"null", vec![(b"Keep", DescValue::Long(7))]));
    let so = {
        let mut so = SmartObject::default();
        so.kind = SmartObjectKind::Embedded;
        so.smart_filters = vec![SmartFilter {
            filter_id: 4242,
            name: "First".to_string(),
            enabled: true,
            options: options.into(),
            ..Default::default()
        }];
        so
    }
    .with_payload(b"8BPS\x00\x01x".to_vec());
    let layer0 = embedded_layer();
    let data = crate::smart_writer::author_sold_block(&so, &layer0, 2, 2);
    let mut layer = layer0;
    crate::edit_layer(layer.as_mut(), |parts| {
        parts.extra_blocks.push(LayerBlock {
            key: *b"SoLd",
            data: data.into(),
        })
    });

    let replacement = SmartFilter {
        filter_id: 4242,
        name: "Second".to_string(),
        enabled: false,
        options: descriptor::write_descriptor(&object(b"null", vec![(b"New", DescValue::Long(9))]))
            .into(),
        ..Default::default()
    };
    attach_smart_filter(&mut layer, replacement, None).expect("same-id attach replaces the entry");

    let doc = {
        let mut doc = Document::new(
            2,
            2,
            pictura_core::ColorMode::Rgb,
            pictura_core::BitDepth::Eight,
        );
        doc.layers = pictura_core::LayerStack::from_layers(vec![layer]);
        doc
    };
    let back = crate::read_psd(&crate::write_psd(&doc).expect("writes")).expect("re-reads");
    let so = back.layers[0].smart_object().expect("resolves");
    assert_eq!(so.smart_filters.len(), 1, "still one entry");
    assert_eq!(so.smart_filters[0].name, "Second");
    assert!(!so.smart_filters[0].enabled);

    let entry = config_filter_entry(&so.config_descriptor);
    let DescValue::Object { items: fltr, .. } =
        get_object_item(&entry, b"Fltr").expect("Fltr present")
    else {
        panic!("Fltr is an object");
    };
    assert_eq!(
        get_object_item(fltr, b"New"),
        Some(&DescValue::Long(9)),
        "the replacement's keys win"
    );
    assert_eq!(
        get_object_item(fltr, b"Keep"),
        Some(&DescValue::Long(7)),
        "the previous entry's unmodeled keys survive"
    );
}

#[test]
fn attach_errors_without_a_smart_object() {
    let mut layer = Layer::default();
    assert!(attach_pictura_raw_filter(&mut layer, &full_settings(), None).is_err());
    assert!(layer.smart_object().is_none());
}

#[test]
fn fixture_all_eleven_basic_keys_decode() {
    let path =
        PathBuf::from(env!("CARGO_MANIFEST_DIR")).join("../../assets/test_with_smart_object02.psd");
    let Ok(bytes) = std::fs::read(&path) else {
        eprintln!("skipping: {} not found", path.display());
        return;
    };
    let doc = crate::read_psd(&bytes).expect("fixture parses");
    let filter = &doc
        .layers
        .iter()
        .find(|l| l.name == "Layer 1 copy")
        .and_then(|l| l.smart_object())
        .expect("smart object resolved")
        .smart_filters[0];
    assert_eq!(filter.filter_id, CAMERA_RAW_FILTER_ID);
    assert_eq!(
        decode_pictura_raw_settings(&filter.options).basic,
        CrsSettings {
            temperature: Some(-30.0),
            tint: Some(12.0),
            exposure: Some(-1.15),
            contrast: Some(12.0),
            highlights: Some(-15.0),
            shadows: Some(10.0),
            whites: Some(-18.0),
            blacks: Some(9.0),
            clarity: Some(-12.0),
            vibrance: Some(13.0),
            saturation: Some(-12.0),
        }
    );
}

#[test]
fn fixture_full_key_map_round_trips_and_preserves_unmodeled() {
    let path =
        PathBuf::from(env!("CARGO_MANIFEST_DIR")).join("../../assets/test_with_smart_object02.psd");
    let Ok(bytes) = std::fs::read(&path) else {
        eprintln!("skipping: {} not found", path.display());
        return;
    };
    let mut doc = crate::read_psd(&bytes).expect("fixture parses");
    let layer = doc
        .layers
        .iter_mut()
        .find(|l| l.name == "Layer 1 copy")
        .expect("Layer 1 copy present");

    let filter = &layer.smart_object().unwrap().smart_filters[0];
    let settings = decode_pictura_raw_settings(&filter.options);

    // Every modeled tab is present in the regenerated fixture.
    assert!(settings.basic.exposure.is_some(), "basic tab");
    assert!(settings.tone_curve.curve_rgb.len() >= 4, "point-curve tab");
    assert!(settings.detail.sharpen_amount.is_some(), "detail tab");
    assert!(settings.hsl.hue.iter().all(|v| v.is_some()), "hsl tab");
    assert!(
        settings.hsl.grayscale_mix.iter().all(|v| v.is_some()),
        "grayscale mix"
    );
    assert!(settings.split_toning.balance.is_some(), "split toning");
    assert!(settings.lens.vignette_midpoint.is_some(), "lens tab");
    assert!(settings.effects.grain_frequency.is_some(), "effects tab");
    assert_eq!(settings.effects.dehaze, Some(14), "dehaze modeled");
    assert!(
        settings.calibration.camera_profile.is_some(),
        "calibration tab"
    );
    assert_eq!(
        settings.calibration.red_hue,
        Some(-13),
        "calibration primaries"
    );
    assert_eq!(settings.calibration.shadow_tint, Some(-7), "shadow tint");

    // Capture the unmodeled keys as they sit in the fixture.
    let DescValue::Object {
        items: before_items,
        ..
    } = crate::camera_raw_options(&filter.options).expect("Fltr parses")
    else {
        panic!("Fltr is an object");
    };
    let preserved: Vec<DescValue> = PRESERVE_KEYS
        .iter()
        .map(|key| {
            get_object_item(&before_items, key)
                .unwrap_or_else(|| panic!("fixture carries {:?}", String::from_utf8_lossy(key)))
                .clone()
        })
        .collect();

    // Re-attach the decoded settings, write, and re-read.
    attach_pictura_raw_filter(layer, &settings, None).expect("re-attach");
    let written = crate::write_psd(&doc).expect("writes");
    let back = crate::read_psd(&written).expect("re-reads");
    let filter = &back
        .layers
        .iter()
        .find(|l| l.name == "Layer 1 copy")
        .and_then(|l| l.smart_object())
        .expect("smart object survives")
        .smart_filters[0];

    assert_eq!(
        decode_pictura_raw_settings(&filter.options),
        settings,
        "every modeled control round-trips"
    );

    let DescValue::Object {
        items: after_items, ..
    } = crate::camera_raw_options(&filter.options).expect("Fltr parses")
    else {
        panic!("Fltr is an object");
    };
    for (key, value) in PRESERVE_KEYS.iter().zip(preserved.iter()) {
        assert_eq!(
            get_object_item(&after_items, key),
            Some(value),
            "unmodeled key {:?} survives byte-for-byte",
            String::from_utf8_lossy(key)
        );
    }
}

fn generic(name: &str) -> SmartFilter {
    SmartFilter {
        filter_id: 4242,
        name: name.into(),
        enabled: true,
        options: Vec::new().into(),
        ..Default::default()
    }
}

#[test]
fn append_stacks_same_id_typed() {
    let mut layer = embedded_layer();
    append_smart_filter(&mut layer, generic("A"), None).expect("appends");
    append_smart_filter(&mut layer, generic("B"), None).expect("appends");
    let names: Vec<_> = layer
        .smart_object()
        .unwrap()
        .smart_filters
        .iter()
        .map(|f| f.name.clone())
        .collect();
    assert_eq!(names, ["A", "B"]);
}

#[test]
fn append_stacks_same_id_preserved() {
    let mut layer = embedded_layer();
    let so = layer.smart_object().cloned().unwrap();
    let data = crate::smart_writer::author_sold_block(&so, &layer, 2, 2);
    crate::edit_layer(layer.as_mut(), |parts| {
        parts.extra_blocks.push(LayerBlock {
            key: *b"SoLd",
            data: data.into(),
        })
    });
    append_smart_filter(&mut layer, generic("A"), None).expect("appends");
    append_smart_filter(&mut layer, generic("B"), None).expect("appends");
    let so = layer.smart_object().unwrap();
    assert_eq!(so.smart_filters.len(), 2);

    let block = &layer
        .extra_blocks()
        .iter()
        .find(|b| &b.key == b"SoLd")
        .unwrap()
        .data;
    let mut r = Reader::new(&block[8..]);
    let DescValue::Object { items, .. } = descriptor::read_descriptor(&mut r).expect("parses")
    else {
        panic!("not an object");
    };
    let Some(DescValue::Object { items: fx, .. }) = get_object_item(&items, b"filterFX") else {
        panic!("no filterFX");
    };
    let Some(DescValue::List(list)) = get_object_item(fx, b"filterFXList") else {
        panic!("no list");
    };
    assert_eq!(list.len(), so.smart_filters.len(), "the lists stay aligned");
    let names: Vec<_> = list
        .iter()
        .map(|e| match e {
            DescValue::Object { items, .. } => match get_object_item(items, b"Nm  ") {
                Some(DescValue::Text(t)) => t.trim_end_matches('\0').to_string(),
                _ => String::new(),
            },
            _ => String::new(),
        })
        .collect();
    assert_eq!(names, ["A", "B"]);
}

#[test]
fn replace_keeps_position_flag_and_blend_options() {
    let mut layer = embedded_layer();
    let so = layer.smart_object().cloned().unwrap();
    let data = crate::smart_writer::author_sold_block(&so, &layer, 2, 2);
    crate::edit_layer(layer.as_mut(), |parts| {
        parts.extra_blocks.push(LayerBlock {
            key: *b"SoLd",
            data: data.into(),
        })
    });
    append_smart_filter(&mut layer, generic("A"), None).expect("appends");
    append_smart_filter(&mut layer, generic("B"), None).expect("appends");
    crate::set_smart_filter_enabled(&mut layer, 0, false).expect("disables");
    crate::set_smart_filter_blending(&mut layer, 0, BlendMode::Multiply, 40)
        .expect("sets blend options");
    let replacement = SmartFilter {
        filter_id: 77,
        name: "C".into(),
        enabled: true,
        options: Vec::new().into(),
        ..Default::default()
    };
    assert!(replace_smart_filter(&mut layer, 5, replacement.clone()).is_err());
    replace_smart_filter(&mut layer, 0, replacement).expect("replaces");

    let typed = &layer.smart_object().unwrap().smart_filters;
    assert_eq!((typed[0].name.as_str(), typed[0].filter_id), ("C", 77));
    assert!(!typed[0].enabled, "the entry keeps its enable flag");
    assert_eq!(typed[0].blend_mode, BlendMode::Multiply);
    assert_eq!(typed[0].opacity, 40);
    assert_eq!(typed[1].name, "B");

    let block = &layer
        .extra_blocks()
        .iter()
        .find(|b| &b.key == b"SoLd")
        .unwrap()
        .data;
    let mut r = Reader::new(&block[8..]);
    let DescValue::Object { items, .. } = descriptor::read_descriptor(&mut r).expect("parses")
    else {
        panic!("not an object");
    };
    let Some(DescValue::Object { items: fx, .. }) = get_object_item(&items, b"filterFX") else {
        panic!("no filterFX");
    };
    let Some(DescValue::List(list)) = get_object_item(fx, b"filterFXList") else {
        panic!("no list");
    };
    assert_eq!(list.len(), 2);
    let DescValue::Object { items: entry, .. } = &list[0] else {
        panic!("entry");
    };
    assert_eq!(
        get_object_item(entry, b"filterID"),
        Some(&DescValue::Long(77))
    );
    assert_eq!(
        get_object_item(entry, b"enab"),
        Some(&DescValue::Bool(false))
    );
    let Some(DescValue::Object {
        items: blend_items, ..
    }) = get_object_item(entry, b"blendOptions")
    else {
        panic!("blendOptions survives as an object");
    };
    assert_eq!(
        get_object_item(blend_items, b"Md  "),
        Some(&DescValue::Enum {
            kind: b"BlnM".to_vec(),
            value: b"Mltp".to_vec(),
        })
    );
    assert_eq!(
        get_object_item(blend_items, b"Opct"),
        Some(&DescValue::UnitFloat {
            unit: *b"#Prc",
            value: 40.0,
        })
    );
}

#[test]
fn raw_xmp_merge_preserves_unknown_and_unrelated_properties() {
    let base = r#"<x:xmpmeta xmlns:x="adobe:ns:meta/"><rdf:RDF xmlns:rdf="http://www.w3.org/1999/02/22-rdf-syntax-ns#"><rdf:Description xmlns:dc="http://purl.org/dc/elements/1.1/" dc:creator="Original" xmlns:crs="http://ns.adobe.com/camera-raw-settings/1.0/" crs:DestinationProperty="keep" crs:Sharpness="70" crs:Exposure2012="-1.00"/></rdf:RDF></x:xmpmeta>"#;
    let source = r#"<x:xmpmeta xmlns:x="adobe:ns:meta/"><rdf:RDF xmlns:rdf="http://www.w3.org/1999/02/22-rdf-syntax-ns#"><rdf:Description xmlns:crs="http://ns.adobe.com/camera-raw-settings/1.0/" crs:Unknown="&amp;future" crs:Exposure2012="+0.75"><crs:UnknownSeq><rdf:Seq><rdf:li>Keep this</rdf:li></rdf:Seq></crs:UnknownSeq></rdf:Description></rdf:RDF></x:xmpmeta>"#;
    let bytes = crate::merge_raw_xmp(source.as_bytes(), Some(base.as_bytes())).unwrap();
    let packet = std::str::from_utf8(&bytes).unwrap();
    assert!(packet.contains(r#"dc:creator="Original""#));
    assert!(packet.contains(r#"crs:DestinationProperty="keep""#));
    assert!(packet.contains(r#"crs:Sharpness="70""#));
    assert!(packet.contains(r#"crs:Unknown="&amp;future""#));
    assert!(packet.contains(
        "<crs:UnknownSeq><rdf:Seq><rdf:li>Keep this</rdf:li></rdf:Seq></crs:UnknownSeq>"
    ));
    assert_eq!(
        crate::pictura_raw_from_xmp(&bytes).basic.exposure,
        Some(0.75)
    );
}

#[test]
fn raw_xmp_supports_an_aliased_camera_raw_namespace() {
    let source = r#"<x:xmpmeta xmlns:x="adobe:ns:meta/"><rdf:RDF xmlns:rdf="http://www.w3.org/1999/02/22-rdf-syntax-ns#"><rdf:Description xmlns:acr="http://ns.adobe.com/camera-raw-settings/1.0/" acr:Exposure2012="+0.75"><acr:Future><rdf:Description acr:Kind="Unmodelled"/></acr:Future></rdf:Description></rdf:RDF></x:xmpmeta>"#;
    assert!(crate::raw_xmp_has_settings(source.as_bytes()));
    let mut settings = crate::pictura_raw_from_xmp(source.as_bytes());
    assert_eq!(settings.basic.exposure, Some(0.75));
    settings.basic.exposure = Some(1.0);
    let saved = crate::pictura_raw_to_xmp(Some(source.as_bytes()), &settings).unwrap();
    let saved_text = std::str::from_utf8(&saved).unwrap();
    assert!(
        saved_text.contains(r#"<acr:Future><rdf:Description acr:Kind="Unmodelled"/></acr:Future>"#)
    );
    assert!(!saved_text.contains("acr:Exposure2012"));
    assert_eq!(
        crate::pictura_raw_from_xmp(&saved).basic.exposure,
        Some(1.0)
    );

    let destination = source
        .replace("+0.75", "-0.50")
        .replace("Unmodelled", "Old");
    let merged = crate::merge_raw_xmp(source.as_bytes(), Some(destination.as_bytes())).unwrap();
    let merged_text = std::str::from_utf8(&merged).unwrap();
    assert!(!merged_text.contains("-0.50"));
    assert!(merged_text.contains(r#"<rdf:Description acr:Kind="Unmodelled"/>"#));
    assert_eq!(
        crate::pictura_raw_from_xmp(&merged).basic.exposure,
        Some(0.75)
    );
}

#[test]
fn raw_global_transport() {
    let mut s = PicturaRawSettings::default();
    s.effects.texture = Some(40);
    s.mode.process_version = Some(2018);
    s.lens.profile_enabled = Some(1);
    s.lens.profile_name = Some("Local lens".into());
    s.lens.profile_distortion = Some(-15);
    s.lens.distortion_strength = Some(90);
    s.lens.profile_vignette = Some(25);
    s.lens.vignette_strength = Some(110);
    s.lens.remove_ca = Some(1);
    s.calibration.camera_profile = Some("Local look".into());
    s.calibration.profile_red = Some(120);
    s.calibration.profile_green = Some(100);
    s.calibration.profile_blue = Some(80);
    s.calibration.profile_amount = Some(75);
    let bytes = descriptor::write_descriptor(&encode_pictura_raw_fltr(&s));
    assert_eq!(decode_pictura_raw_settings(&bytes), s);
    assert_eq!(pictura_raw_from_text(&pictura_raw_to_text(&s)), s);
    let xmp = pictura_raw_to_xmp(None, &s).unwrap();
    validate_raw_settings_xmp(&xmp).unwrap();
    assert_eq!(pictura_raw_from_xmp(&xmp), s);
}
