//! Author the synthetic smart-object PSD fixtures committed under `assets/`.
//!
//! Regenerate with:
//!
//! ```bash
//! cargo run -p pictura-codec --example make_smart_fixtures
//! ```
//!
//! The first two fixtures mirror the structure the old reference files carried,
//! but every byte is authored here by `pictura-codec` itself:
//!
//! - `test_with_smart_object01.psd`: layer `Layer 1` with one embedded smart
//!   object and no smart filter.
//! - `test_with_smart_object02.psd`: layer `Layer 1 copy` with the same
//!   embedded smart object plus one Camera Raw smart filter (`filterID 2683`).
//! - `layers_panel_smoke.psd`: one document with every row kind the Layers
//!   panel exercises: Background, pixel, group, adjustment, solid fill, type,
//!   and smart object.
//!
//! The embedded payload is a minimal version-2 `8BPS` document (`write_psb`), so
//! the fixtures stay a few KB; the output is deterministic.

use std::path::Path;

use pictura_codec::{
    author_type_tool, encode_pictura_raw_fltr, encode_type_tool, read_psd, write_descriptor,
    write_psb, write_psd, DescValue,
};
use pictura_core::{
    AdjustmentData, BitDepth, BlendMode, CameraCalibration, Channel, ColorMode, CrsSettings,
    Detail, Document, Effects, Hsl, Layer, LayerBlock, LayerMask, LayerStack, Lens, LockFlags,
    PicturaRawSettings, PsdRect, RawMode, SmartFilter, SmartObject, SmartObjectKind, SplitToning,
    ToneCurve, TypeSpec,
};

const EMBEDDED_FILENAME: &str = "Layer 1.psb";

fn embedded_psb() -> Vec<u8> {
    write_psb(&Document::new(2, 2, ColorMode::Rgb, BitDepth::Eight)).expect("embedded PSB writes")
}

fn smart_layer(name: &str, payload: Vec<u8>, smart_filters: Vec<SmartFilter>) -> Layer {
    pictura_codec::layer_from_parts(pictura_core::LayerParts {
        name: name.to_string(),
        rect: PsdRect {
            top: 0,
            left: 0,
            bottom: 4,
            right: 4,
        },
        // A placed object normally keeps its rendered proxy; a 4x4 red square.
        channels: vec![
            Channel {
                id: 0,
                data: vec![255; 16].into(),
            },
            Channel {
                id: 1,
                data: vec![0; 16].into(),
            },
            Channel {
                id: 2,
                data: vec![0; 16].into(),
            },
            Channel {
                id: -1,
                data: vec![255; 16].into(),
            },
        ],
        smart_object: Some(
            {
                let mut so = SmartObject::default();
                so.kind = SmartObjectKind::Embedded;
                so.filename = EMBEDDED_FILENAME.to_string();
                so.filetype = *b"8BPB";
                so.creator = *b"8BIM";
                so.smart_filters = smart_filters;
                so
            }
            .with_payload(payload),
        ),
        ..Default::default()
    })
}

const SMOKE_SIZE: u32 = 64;

fn full_rect() -> PsdRect {
    PsdRect {
        top: 0,
        left: 0,
        bottom: SMOKE_SIZE as i32,
        right: SMOKE_SIZE as i32,
    }
}

fn pixel_layer(name: &str, rect: PsdRect, rgb: [u8; 3], alpha: u8) -> Layer {
    let width = rect.width().max(0) as usize;
    let height = rect.height().max(0) as usize;
    let plane = width * height;
    pictura_codec::layer_from_parts(pictura_core::LayerParts {
        name: name.to_string(),
        rect,
        channels: vec![
            Channel {
                id: 0,
                data: vec![rgb[0]; plane].into(),
            },
            Channel {
                id: 1,
                data: vec![rgb[1]; plane].into(),
            },
            Channel {
                id: 2,
                data: vec![rgb[2]; plane].into(),
            },
            Channel {
                id: -1,
                data: vec![alpha; plane].into(),
            },
        ],
        ..Default::default()
    })
}

fn background_layer() -> Layer {
    let mut layer = pixel_layer("Background", full_rect(), [42, 48, 58], 255);
    layer.background = true;
    layer.channels_mut().retain(|channel| channel.id >= 0);
    layer
}

fn group_layer(name: &str, children: Vec<Layer>) -> Layer {
    pictura_codec::layer_from_parts(pictura_core::LayerParts {
        name: name.to_string(),
        blend: BlendMode::PassThrough,
        children: LayerStack::from_layers(children),
        is_group: true,
        ..Default::default()
    })
}

fn default_mask() -> LayerMask {
    LayerMask {
        rect: full_rect(),
        default_color: 255,
        disabled: false,
        flags: 1,
        data: Some(vec![255u8; (SMOKE_SIZE * SMOKE_SIZE) as usize].into()),
        ..Default::default()
    }
}

fn adjustment_layer(name: &str, key: [u8; 4], data: Vec<u8>) -> Layer {
    pictura_codec::layer_from_parts(pictura_core::LayerParts {
        name: name.to_string(),
        rect: full_rect(),
        mask: Some(default_mask()),
        adjustment: Some(AdjustmentData {
            key,
            data: data.into(),
        }),
        ..Default::default()
    })
}

/// The standard `SoCo` solid-color fill descriptor, with no alpha.
fn solid_fill_data(rgb: [u8; 3]) -> Vec<u8> {
    let color = DescValue::Object {
        name: String::new(),
        class_id: b"RGBC".to_vec(),
        items: [b"Rd  ", b"Grn ", b"Bl  "]
            .into_iter()
            .zip(rgb)
            .map(|(key, value)| (key.to_vec(), DescValue::Double(value as f64)))
            .collect(),
    };
    write_descriptor(&DescValue::Object {
        name: String::new(),
        class_id: b"SoCo".to_vec(),
        items: vec![(b"Clr ".to_vec(), color)],
    })
}

fn smoke_type_layer() -> Layer {
    let rect = PsdRect {
        top: 16,
        left: 8,
        bottom: 40,
        right: 32,
    };
    let width = rect.width() as usize;
    let height = rect.height() as usize;
    let spec = TypeSpec {
        origin: (rect.left as f64, rect.top as f64),
        ..TypeSpec::new("Type", "Liberation Sans", 18.0)
    };
    let tool = author_type_tool(&spec, [0.0, 0.0, 24.0, 24.0], None, None);

    let mut alpha = vec![0u8; width * height];
    let mut opaque = |x: usize, y: usize| alpha[y * width + x] = 255;
    for y in 2..6 {
        for x in 2..22 {
            opaque(x, y);
        }
    }
    for y in 2..22 {
        for x in 10..14 {
            opaque(x, y);
        }
    }
    let white = vec![255u8; width * height];
    pictura_codec::layer_from_parts(pictura_core::LayerParts {
        name: "Type".to_string(),
        rect,
        lock: LockFlags::default()
            .with(LockFlags::TRANSPARENCY, true)
            .with(LockFlags::PIXELS, true),
        channels: vec![
            Channel {
                id: 0,
                data: white.clone().into(),
            },
            Channel {
                id: 1,
                data: white.clone().into(),
            },
            Channel {
                id: 2,
                data: white.into(),
            },
            Channel {
                id: -1,
                data: alpha.into(),
            },
        ],
        extra_blocks: vec![LayerBlock {
            key: *b"TySh",
            data: encode_type_tool(&tool).into(),
        }],
        ..Default::default()
    })
}

fn smoke_smart_layer(payload: Vec<u8>) -> Layer {
    let mut layer = pixel_layer(
        "Smart Object",
        PsdRect {
            top: 32,
            left: 32,
            bottom: 48,
            right: 48,
        },
        [230, 120, 40],
        255,
    );
    pictura_codec::edit_layer(layer.as_mut(), |parts| {
        parts.smart_object = Some(
            {
                let mut so = SmartObject::default();
                so.kind = SmartObjectKind::Embedded;
                so.filename = EMBEDDED_FILENAME.to_string();
                so.filetype = *b"8BPB";
                so.creator = *b"8BIM";
                so
            }
            .with_payload(payload),
        )
    });
    layer
}

fn smoke_document(payload: Vec<u8>) -> Document {
    let mut doc = Document::new(SMOKE_SIZE, SMOKE_SIZE, ColorMode::Rgb, BitDepth::Eight);
    for y in 0..SMOKE_SIZE as usize {
        for x in 0..SMOKE_SIZE as usize {
            let shade = if (x / 8 + y / 8) % 2 == 0 { 196 } else { 168 };
            let at = (y * SMOKE_SIZE as usize + x) * 3;
            doc.composite
                .edit_data(|data| {
                    data[at..at + 3].copy_from_slice(&[shade, shade, shade]);
                })
                .expect("pixel edit preserves geometry");
        }
    }
    doc.layers = LayerStack::from_layers(vec![
        background_layer(),
        pixel_layer(
            "Pixel Layer",
            PsdRect {
                top: 4,
                left: 4,
                bottom: 28,
                right: 28,
            },
            [220, 60, 60],
            255,
        ),
        group_layer(
            "Group",
            vec![pixel_layer(
                "Group Child",
                PsdRect {
                    top: 36,
                    left: 8,
                    bottom: 52,
                    right: 24,
                },
                [60, 190, 90],
                255,
            )],
        ),
        adjustment_layer("Invert", *b"nvrt", Vec::new()),
        adjustment_layer("Solid Fill", *b"SoCo", solid_fill_data([50, 90, 220])),
        smoke_type_layer(),
        smoke_smart_layer(payload),
    ]);
    doc
}

fn verify_smoke(bytes: &[u8]) {
    let doc = read_psd(bytes).expect("smoke fixture reads");
    assert_eq!(doc.layers.len(), 7, "one row per smoke kind");
    assert!(doc.layers[0].background, "bottom row is a Background");
    assert_eq!(doc.layers[1].channels().len(), 4, "pixel row");
    assert!(doc.layers[2].is_group(), "group row");
    assert_eq!(doc.layers[2].children().len(), 1, "group child");
    assert_eq!(
        doc.layers[3].adjustment().map(|a| a.key),
        Some(*b"nvrt"),
        "adjustment row"
    );
    assert!(doc.layers[3].mask.is_some(), "adjustment default mask");
    assert_eq!(
        doc.layers[4].adjustment().map(|a| a.key),
        Some(*b"SoCo"),
        "fill row"
    );
    assert!(doc.layers[4].mask.is_some(), "fill default mask");
    assert!(doc.layers[5].is_type(), "type row");
    assert!(doc.layers[6].smart_object().is_some(), "smart object row");
}

/// The Camera Raw `Fltr` options the tests assert on: every modeled tab, plus a
/// set of keys the engine does not model (so a filter edit proves unmodeled keys
/// survive). All values are authored here; none come from a reference file.
fn camera_raw_options() -> Vec<u8> {
    let settings = PicturaRawSettings {
        basic: CrsSettings {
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
    };
    let mut fltr = encode_pictura_raw_fltr(&settings);
    if let pictura_codec::DescValue::Object { items, .. } = &mut fltr {
        let unmodeled: [(&[u8], pictura_codec::DescValue); 7] = [
            (b"AuCA", pictura_codec::DescValue::Long(0)),
            (b"TMMs", pictura_codec::DescValue::Long(0)),
            (b"LCs ", pictura_codec::DescValue::Text("\0".into())),
            (b"REye", pictura_codec::DescValue::Text("\0".into())),
            (b"Rtch", pictura_codec::DescValue::Text("\0".into())),
            (
                b"Upri",
                pictura_codec::DescValue::Text("<x:xmpmeta xmlns:x=\"adobe:ns:meta/\"/>\0".into()),
            ),
            (
                b"GuUr",
                pictura_codec::DescValue::Text("<x:xmpmeta xmlns:x=\"adobe:ns:meta/\"/>\0".into()),
            ),
        ];
        for (key, value) in unmodeled {
            items.push((key.to_vec(), value));
        }
    }
    write_descriptor(&fltr)
}

fn camera_raw_filter() -> SmartFilter {
    SmartFilter {
        filter_id: pictura_codec::CAMERA_RAW_FILTER_ID,
        name: pictura_codec::CAMERA_RAW_FILTER_NAME.to_string(),
        enabled: true,
        options: camera_raw_options().into(),
        ..Default::default()
    }
}

fn document(layer: Layer) -> Document {
    let mut doc = Document::new(4, 4, ColorMode::Rgb, BitDepth::Eight);
    doc.composite
        .edit_data(|data| {
            for (i, byte) in data.iter_mut().enumerate() {
                *byte = (i * 7 + 3) as u8;
            }
        })
        .expect("pixel edit preserves geometry");
    doc.layers = pictura_core::LayerStack::from_layers(vec![layer]);
    doc
}

fn main() {
    let assets = Path::new(env!("CARGO_MANIFEST_DIR")).join("../../assets");
    let payload = embedded_psb();

    let fixtures = [
        (
            "test_with_smart_object01.psd",
            document(smart_layer("Layer 1", payload.clone(), Vec::new())),
        ),
        (
            "test_with_smart_object02.psd",
            document(smart_layer(
                "Layer 1 copy",
                payload.clone(),
                vec![camera_raw_filter()],
            )),
        ),
        ("layers_panel_smoke.psd", smoke_document(payload)),
    ];

    for (name, doc) in fixtures {
        let path = assets.join(name);
        let bytes = write_psd(&doc).expect("fixture writes");
        if name == "layers_panel_smoke.psd" {
            verify_smoke(&bytes);
        }
        std::fs::write(&path, &bytes).expect("fixture writes to disk");
        println!("wrote {} ({} bytes)", path.display(), bytes.len());
    }
}
