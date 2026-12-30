use super::*;
use crate::composite::desc_item;
use crate::{
    encode_brightness_contrast, encode_brightness_contrast_legacy, encode_channel_mixer,
    encode_color_balance, encode_curves, encode_hue_saturation, encode_invert, encode_photo_filter,
    encode_posterize, encode_selective_color,
};
use pictura_adjust::{SelectiveColorMethod, SelectiveRange};
use pictura_codec::DescValue;

fn value(data: &AdjustmentData, key: &str) -> f64 {
    adjustment_editor(data)
        .unwrap()
        .params
        .into_iter()
        .find(|p| p.key == key)
        .unwrap_or_else(|| panic!("no {key}"))
        .value
}

fn levels(input_black: u16, input_white: u16, gamma: u16) -> AdjustmentData {
    let mut data = 2u16.to_be_bytes().to_vec();
    for v in [input_black, input_white, 0, 255, gamma] {
        data.extend_from_slice(&v.to_be_bytes());
    }
    // Red, green, and blue at identity, then the 25 records the decoder does
    // not read.
    for _ in 0..3 {
        for v in [0u16, 255, 0, 255, 100] {
            data.extend_from_slice(&v.to_be_bytes());
        }
    }
    data.extend(std::iter::repeat_n(7u8, 250));
    AdjustmentData {
        key: *b"levl",
        data: data.into(),
    }
}

#[test]
fn a_patch_keeps_what_the_model_does_not_carry() {
    // brit's mean (offset 4) and Lab flag (offset 6) are not modelled.
    let mut brit = encode_brightness_contrast_legacy(20, 0);
    brit.data[4..7].copy_from_slice(&[0, 9, 1]);
    let edited = set_adjustment_param(&brit, "brightness", 55.0).unwrap();
    assert_eq!(value(&edited, "brightness"), 55.0);
    assert_eq!(&edited.data[4..7], &[0, 9, 1]);

    // hue2's Colorize byte and a colour range's band survive a Master edit.
    let mut hue = encode_hue_saturation(30, 0, 0);
    hue.data[2] = 1;
    hue.data[17] = 0x2a;
    let edited = set_adjustment_param(&hue, "hue", -40.0).unwrap();
    assert_eq!(value(&edited, "hue"), -40.0);
    assert_eq!((edited.data[2], edited.data[17]), (1, 0x2a));
    assert_eq!(edited.data.len(), hue.data.len());

    let edited = set_adjustment_param(&levels(0, 255, 100), "gamma", 1.5).unwrap();
    assert_eq!(value(&edited, "gamma"), 1.5);
    assert!(edited.data[42..].iter().all(|&b| b == 7));
}

#[test]
fn black_white_tint_and_its_colour_are_editable() {
    let bw =
        crate::dialog_default(crate::AdjustmentKind::BlackWhite, crate::Defaults::rgb()).unwrap();
    assert_eq!(value(&bw, "tint"), 0.0);
    assert_eq!(value(&bw, "tintColor"), f64::from(0xe1_d3_b4u32));
    let tinted = set_adjustment_param(&bw, "tint", 1.0).unwrap();
    let tinted = set_adjustment_param(&tinted, "tintColor", f64::from(0x80_40_20u32)).unwrap();
    assert_eq!(value(&tinted, "tintColor"), f64::from(0x80_40_20u32));
    let Some(pictura_adjust::Adjustment::BlackWhite(p)) = crate::decode_adjustment(&tinted) else {
        panic!("blwh decode");
    };
    assert!(p.tint);
    assert_eq!(p.tint_color, [0x80, 0x40, 0x20]);
    assert_eq!(p.red, 40.0);
}

#[test]
fn hue_saturation_ranges_are_grouped_and_decode_with_their_band() {
    let editor = adjustment_editor(&encode_hue_saturation(0, 0, 0)).unwrap();
    assert_eq!(editor.groups.len(), 7);
    let blues =
        set_adjustment_param(&encode_hue_saturation(0, 0, 0), "blues.lightness", 40.0).unwrap();
    // Blues is range 4: settings at 16 + 14*4 + 8, lightness two i16 further.
    assert_eq!(&blues.data[84..86], &40i16.to_be_bytes());
    let Some(pictura_adjust::Adjustment::HueSaturation(p)) = crate::decode_adjustment(&blues)
    else {
        panic!("hue2 decode");
    };
    assert_eq!(p.ranges.len(), 1);
    assert_eq!(
        (p.ranges[0].begin_sustain, p.ranges[0].lightness),
        (225, 40)
    );
    assert_eq!(value(&blues, "lightness"), 0.0);
}

#[test]
fn levels_channels_are_grouped_and_edit_their_own_record() {
    let editor = adjustment_editor(&levels(0, 255, 100)).unwrap();
    assert_eq!(editor.groups, ["RGB", "Red", "Green", "Blue"]);
    let green = editor
        .params
        .iter()
        .find(|p| p.key == "green.inputWhite")
        .unwrap();
    assert_eq!((green.group, green.value), (Some(2), 255.0));

    // Green's input white is record 2's second u16, at 2 + 20 + 2.
    let edited = set_adjustment_param(&levels(0, 255, 100), "green.inputWhite", 200.0).unwrap();
    assert_eq!(&edited.data[24..26], &200u16.to_be_bytes());
    assert_eq!(value(&edited, "inputWhite"), 255.0);
    let Some(pictura_adjust::Adjustment::Levels(p)) = crate::decode_adjustment(&edited) else {
        panic!("levels decode");
    };
    assert_eq!((p.red, p.blue), (None, None));
    assert_eq!(p.green.map(|g| g.input_white), Some(200));
    // A channel's black past its white is refused, like the composite's.
    assert!(set_adjustment_param(&edited, "green.inputBlack", 230.0).is_none());
}

#[test]
fn values_clamp_and_invalid_results_are_refused() {
    let brit = encode_brightness_contrast(0, 0);
    let clamped = set_adjustment_param(&brit, "contrast", 500.0).unwrap();
    assert_eq!(value(&clamped, "contrast"), 100.0);
    assert!(set_adjustment_param(&brit, "nonsense", 1.0).is_none());
    assert!(set_adjustment_param(&encode_invert(), "anything", 1.0).is_none());

    // Levels needs input black below input white.
    let narrow = set_adjustment_param(&levels(0, 255, 100), "inputWhite", 10.0).unwrap();
    assert!(set_adjustment_param(&narrow, "inputBlack", 20.0).is_none());
    let posterize = set_adjustment_param(&encode_posterize(4), "levels", 1.0).unwrap();
    assert_eq!(value(&posterize, "levels"), 2.0);
}

#[test]
fn descriptor_items_are_edited_and_added_in_place() {
    let obj = DescValue::Object {
        name: String::new(),
        class_id: b"null".to_vec(),
        items: vec![
            (b"vibrance".to_vec(), DescValue::Long(10)),
            (b"Xtra".to_vec(), DescValue::Bool(true)),
        ],
    };
    let vib = AdjustmentData {
        key: *b"vibA",
        data: pictura_codec::write_descriptor(&obj).into(),
    };
    assert_eq!(
        value(&vib, "saturation"),
        0.0,
        "missing reads as the default"
    );
    let edited = set_adjustment_param(&vib, "saturation", 25.0).unwrap();
    assert_eq!(value(&edited, "saturation"), 25.0);
    assert_eq!(value(&edited, "vibrance"), 10.0);
    let back = pictura_codec::read_descriptor(&edited.data).unwrap();
    assert_eq!(desc_item(&back, b"Xtra"), Some(&DescValue::Bool(true)));
}

#[test]
fn grouped_pages_address_each_group() {
    let balance = encode_color_balance([0.0; 3], [0.0; 3], [0.0; 3], true);
    let editor = adjustment_editor(&balance).unwrap();
    assert_eq!(editor.groups, ["Shadows", "Midtones", "Highlights"]);
    assert_eq!(editor.params.len(), 10);
    let edited = set_adjustment_param(&balance, "midtones.cyanRed", 40.0).unwrap();
    match decode_adjustment(&edited) {
        Some(Adjustment::ColorBalance(p)) => assert_eq!(p.midtones, [40.0, 0.0, 0.0]),
        other => panic!("{other:?}"),
    }

    let selective = encode_selective_color(
        SelectiveColorMethod::Relative,
        &[SelectiveRange::default(); 9],
    );
    let editor = adjustment_editor(&selective).unwrap();
    assert_eq!(editor.groups.len(), 9);
    let edited = set_adjustment_param(&selective, "blues.black", -30.0).unwrap();
    let edited = set_adjustment_param(&edited, "method", 1.0).unwrap();
    match decode_adjustment(&edited) {
        Some(Adjustment::SelectiveColor(p)) => {
            assert_eq!(p.ranges[4].k, -30);
            assert_eq!(p.method, SelectiveColorMethod::Absolute);
        }
        other => panic!("{other:?}"),
    }

    let mixer = encode_channel_mixer(
        false,
        [100.0, 0.0, 0.0],
        [0.0, 100.0, 0.0],
        [0.0, 0.0, 100.0],
        [0.0; 3],
    );
    let edited = set_adjustment_param(&mixer, "1.red", 30.0).unwrap();
    match decode_adjustment(&edited) {
        Some(Adjustment::ChannelMixer(p)) => assert_eq!(p.green, [30.0, 100.0, 0.0]),
        other => panic!("{other:?}"),
    }
}

#[test]
fn photo_filter_colour_is_editable_in_version_two_only() {
    let filter = encode_photo_filter([255, 180, 80], 25.0, true);
    assert_eq!(value(&filter, "color"), f64::from(0xff_b4_50u32));
    let edited = set_adjustment_param(&filter, "color", f64::from(0x10_20_30u32)).unwrap();
    match decode_adjustment(&edited) {
        Some(Adjustment::PhotoFilter(p)) => assert_eq!(p.color, [0x10, 0x20, 0x30]),
        other => panic!("{other:?}"),
    }
    let mut v3 = vec![0, 3];
    for v in [0u32, 0, 0, 40] {
        v3.extend_from_slice(&v.to_be_bytes());
    }
    v3.extend_from_slice(&[1, 0, 0]);
    let v3 = AdjustmentData {
        key: *b"phfl",
        data: v3.into(),
    };
    let editor = adjustment_editor(&v3).unwrap();
    assert!(editor.params.iter().all(|p| p.key != "color"));
    assert_eq!(value(&v3, "density"), 40.0);
}

#[test]
fn curves_edit_per_channel() {
    let curves = encode_curves(&[(0, 0), (255, 255)], None, None, None);
    assert!(adjustment_editor(&curves).unwrap().curves);
    let red = [(0, 0), (128, 160), (255, 255)];
    let edited = set_curve_points(&curves, 1, &red).unwrap();
    assert_eq!(curve_points(&edited, 1).unwrap(), red);
    assert_eq!(curve_points(&edited, 2).unwrap(), [(0, 0), (255, 255)]);
    // Back to the identity, the channel curve is dropped.
    let flat = set_curve_points(&edited, 1, &[(0, 0), (255, 255)]).unwrap();
    assert!(matches!(decode_adjustment(&flat), Some(Adjustment::Curves(c)) if c.red.is_none()));
    assert!(set_curve_points(&curves, 0, &[(10, 0), (5, 255)]).is_none());
    assert!(set_curve_points(&curves, 5, &red).is_none());
}

#[test]
fn reset_restores_every_default() {
    let brit = encode_brightness_contrast(60, -20);
    let reset = reset_adjustment(&brit).unwrap();
    assert_eq!(
        (value(&reset, "brightness"), value(&reset, "contrast")),
        (0.0, 0.0)
    );
    let curves = encode_curves(&[(0, 30), (255, 200)], None, None, None);
    let reset = reset_adjustment(&curves).unwrap();
    assert_eq!(curve_points(&reset, 0).unwrap(), [(0, 0), (255, 255)]);
    let note = adjustment_editor(&encode_invert()).unwrap();
    assert!(note.params.is_empty() && note.note.is_some());
}

#[test]
fn exposure_specs_carry_the_dialog_precision() {
    let block =
        crate::dialog_default(crate::AdjustmentKind::Exposure, crate::Defaults::rgb()).unwrap();
    let editor = adjustment_editor(&block).unwrap();
    let spec = |key: &str| {
        let param = editor.params.iter().find(|p| p.key == key).unwrap();
        match param.kind {
            ParamKind::Slider {
                min, max, decimals, ..
            } => (min, max, decimals),
            _ => panic!("{key} is a slider"),
        }
    };
    assert_eq!(spec("exposure"), (-20.0, 20.0, 2));
    assert_eq!(spec("offset"), (-0.5, 0.5, 4));
    assert_eq!(spec("gamma"), (0.01, 9.99, 2));
}

#[test]
fn dense_curve_round_trip() {
    let base = encode_curves(&[(0, 0), (255, 255)], None, None, None);
    let pencil: Vec<_> = (0..=255u8).map(|x| (x, x ^ 0x20)).collect();
    let edited = set_curve_points(&base, 1, &pencil).unwrap();
    let edited = set_curve_points(&edited, 2, &[(0, 5), (255, 245)]).unwrap();
    assert_eq!(curve_points(&edited, 1).unwrap(), pencil);
    assert_eq!(curve_points(&edited, 2).unwrap(), [(0, 5), (255, 245)]);
    let decoded = decode_adjustment(&edited).unwrap();
    let lut = pictura_adjust::adjustment_lut(&decoded).unwrap();
    let pictura_adjust::AdjustmentLut::PerChannel(channels) = lut else {
        panic!("Curves must produce per-channel lookup tables");
    };
    for (x, y) in pencil {
        assert_eq!(channels[0][usize::from(x)], y);
    }
}

#[test]
fn curves_cmyk_channels_round_trip() {
    let mut block = encode_curves(&[(0, 0), (255, 255)], None, None, None);
    for channel in 0..5 {
        block = set_curve_points(&block, channel, &[(0, channel as u8 + 1), (255, 245)]).unwrap();
    }
    let layer = pictura_codec::layer_from_parts(pictura_core::LayerParts {
        adjustment: Some(block),
        rect: pictura_core::PsdRect {
            top: 0,
            left: 0,
            bottom: 2,
            right: 2,
        },
        ..Default::default()
    });
    let mut doc = pictura_core::Document::new(
        2,
        2,
        pictura_core::ColorMode::Rgb,
        pictura_core::BitDepth::Eight,
    );
    doc.layers = pictura_core::LayerStack::from_layers(vec![layer]);
    let bytes = pictura_codec::write_psd(&doc).unwrap();
    let reopened = pictura_codec::read_psd(&bytes).unwrap();
    let adjustment = reopened.layers[0].adjustment().unwrap();
    for channel in 0..5 {
        assert_eq!(
            curve_points(adjustment, channel).unwrap(),
            [(0, channel as u8 + 1), (255, 245)]
        );
    }
}

#[test]
fn hue_saturation_editor_colorize_and_reset() {
    let block = encode_hue_saturation(0, 0, 0);
    let editor = adjustment_editor(&block).unwrap();
    assert_eq!(editor.groups.len(), 7);
    let colorize = editor.params.iter().find(|p| p.key == "colorize").unwrap();
    assert_eq!(colorize.value, 0.0);

    let on = set_adjustment_param(&block, "colorize", 1.0).unwrap();
    let Some(pictura_adjust::Adjustment::HueSaturation(params)) = crate::decode_adjustment(&on)
    else {
        panic!("hue2 decode");
    };
    assert!(params.colorize);
    assert_eq!(params.colorize_saturation, 25);
    let editor = adjustment_editor(&on).unwrap();
    assert_eq!(editor.groups, ["Colorize"]);
    assert!(editor.params.iter().any(|p| p.key == "colorizeHue"));

    let hue = set_adjustment_param(&on, "colorizeHue", 210.0).unwrap();
    let sat = set_adjustment_param(&hue, "colorizeSaturation", 40.0).unwrap();
    let Some(pictura_adjust::Adjustment::HueSaturation(params)) = crate::decode_adjustment(&sat)
    else {
        panic!("hue2 decode");
    };
    assert!(params.colorize);
    assert_eq!((params.colorize_hue, params.colorize_saturation), (210, 40));

    let zero_hue = set_adjustment_param(&sat, "colorizeHue", 0.0).unwrap();
    let zero_sat = set_adjustment_param(&zero_hue, "colorizeSaturation", 0.0).unwrap();
    let zero_light = set_adjustment_param(&zero_sat, "colorizeLightness", 0.0).unwrap();
    let Some(pictura_adjust::Adjustment::HueSaturation(params)) =
        crate::decode_adjustment(&zero_light)
    else {
        panic!("hue2 decode");
    };
    assert!(
        params.colorize,
        "all-zero colorize stays on through the editor"
    );
    assert_eq!(
        (
            params.colorize_hue,
            params.colorize_saturation,
            params.colorize_lightness
        ),
        (0, 0, 0)
    );
    assert_eq!(adjustment_editor(&zero_light).unwrap().groups, ["Colorize"]);

    let banded = set_hue_saturation_band(&zero_light, 0, [300, 330, 0, 30]).unwrap();
    assert_eq!(hue_saturation_band(&banded, 0), Some([300, 330, 0, 30]));
    let reset = reset_adjustment(&banded).unwrap();
    let Some(pictura_adjust::Adjustment::HueSaturation(params)) = crate::decode_adjustment(&reset)
    else {
        panic!("hue2 decode");
    };
    assert!(!params.colorize);
    assert_eq!((params.hue, params.saturation, params.lightness), (0, 0, 0));
    assert!(params.ranges.is_empty());
    assert_eq!(hue_saturation_band(&reset, 0), Some([315, 345, 15, 45]));
}

#[test]
fn hue_saturation_band_edits_and_validates() {
    let block = encode_hue_saturation(0, 0, 0);
    assert_eq!(hue_saturation_band(&block, 0), Some([315, 345, 15, 45]));
    let edited = set_hue_saturation_band(&block, 0, [300, 330, 0, 30]).unwrap();
    assert_eq!(hue_saturation_band(&edited, 0), Some([300, 330, 0, 30]));
    assert!(set_hue_saturation_band(&block, 0, [0, 0, 0, 0]).is_none());
    assert!(set_hue_saturation_band(&block, 0, [0, 30, 20, 45]).is_none());
    assert!(set_hue_saturation_band(&block, 0, [0, -1, 20, 45]).is_none());
    assert!(set_hue_saturation_band(&block, 6, [0, 30, 60, 90]).is_none());
}

fn slider_range(data: &AdjustmentData, key: &str) -> (f64, f64) {
    let editor = adjustment_editor(data).unwrap();
    match editor.params.iter().find(|p| p.key == key).unwrap().kind {
        ParamKind::Slider { min, max, .. } => (min, max),
        _ => panic!("{key} is a slider"),
    }
}

fn bc(data: &AdjustmentData) -> pictura_adjust::BrightnessContrastParams {
    match decode_adjustment(data) {
        Some(Adjustment::BrightnessContrast(p)) => p,
        other => panic!("not Brightness/Contrast: {other:?}"),
    }
}

#[test]
fn brightness_contrast_page_has_use_legacy() {
    let normal = encode_brightness_contrast(40, 20);
    let legacy = encode_brightness_contrast_legacy(-28, 75);
    for (block, legacy_on) in [(&normal, false), (&legacy, true)] {
        let keys: Vec<String> = adjustment_editor(block)
            .unwrap()
            .params
            .into_iter()
            .map(|p| p.key)
            .collect();
        assert_eq!(keys, ["brightness", "contrast", "useLegacy"]);
        assert_eq!(value(block, "useLegacy"), f64::from(u8::from(legacy_on)));
    }
    assert_eq!(slider_range(&normal, "brightness"), (-150.0, 150.0));
    assert_eq!(slider_range(&normal, "contrast"), (-50.0, 100.0));
    assert_eq!(slider_range(&legacy, "brightness"), (-100.0, 100.0));
    assert_eq!(slider_range(&legacy, "contrast"), (-100.0, 100.0));
    assert_eq!(
        (value(&normal, "brightness"), value(&normal, "contrast")),
        (40.0, 20.0)
    );

    // A CgEd edit patches Brgh and keeps the items the model does not carry.
    let edited = set_adjustment_param(&normal, "brightness", 90.0).unwrap();
    assert_eq!(edited.key, *b"CgEd");
    assert_eq!(bc(&edited).brightness, 90);
    let obj = pictura_codec::read_descriptor(&edited.data).unwrap();
    assert!(matches!(
        desc_item(&obj, b"means"),
        Some(DescValue::Long(127))
    ));
}

#[test]
fn use_legacy_toggle_switches_form_and_clamps() {
    let normal = encode_brightness_contrast(150, -50);
    let legacy = set_adjustment_param(&normal, "useLegacy", 1.0).unwrap();
    assert_eq!(legacy.key, *b"brit");
    assert_eq!(
        bc(&legacy),
        pictura_adjust::BrightnessContrastParams {
            brightness: 100,
            contrast: -50,
            use_legacy: true,
        }
    );
    let back = set_adjustment_param(&legacy, "useLegacy", 0.0).unwrap();
    assert_eq!(back.key, *b"CgEd");
    assert_eq!(
        bc(&back),
        pictura_adjust::BrightnessContrastParams {
            brightness: 100,
            contrast: -50,
            use_legacy: false,
        }
    );
    // Setting the flag it already has leaves the block alone.
    assert_eq!(set_adjustment_param(&back, "useLegacy", 0.0).unwrap(), back);
    // Legacy contrast below normal's −50 clamps on the way back.
    let low = encode_brightness_contrast_legacy(0, -90);
    assert_eq!(
        bc(&set_adjustment_param(&low, "useLegacy", 0.0).unwrap()).contrast,
        -50
    );
}

type PageFixture = (AdjustmentData, bool, usize, &'static str, &'static str);

fn editable_pages() -> Vec<PageFixture> {
    use crate::AdjustmentKind::*;
    let block = |kind| crate::dialog_default(kind, crate::Defaults::rgb()).unwrap();
    let mut pages = vec![
        (
            block(BrightnessContrast),
            false,
            3,
            "brightness",
            "useLegacy",
        ),
        (
            encode_brightness_contrast_legacy(0, 0),
            false,
            3,
            "brightness",
            "useLegacy",
        ),
        (block(Levels), false, 20, "inputBlack", "blue.outputWhite"),
        (block(Curves), false, 0, "", ""),
        (block(Exposure), false, 3, "exposure", "gamma"),
        (block(Light), false, 6, "exposure", "blacks"),
        (
            crate::layer_default(ClarityDehaze, crate::Defaults::rgb()).unwrap(),
            false,
            2,
            "clarity",
            "dehaze",
        ),
        (block(Vibrance), false, 2, "vibrance", "saturation"),
        (
            block(ShadowsHighlights),
            false,
            11,
            "shadowAmount",
            "whiteClip",
        ),
        (
            pictura_codec::encode_shadows_highlights(0, 0),
            false,
            2,
            "shadowAmount",
            "highlightAmount",
        ),
        (
            block(HueSaturation),
            false,
            22,
            "colorize",
            "magentas.lightness",
        ),
        (
            set_adjustment_param(&block(HueSaturation), "colorize", 1.0).unwrap(),
            false,
            4,
            "colorize",
            "colorizeLightness",
        ),
        (
            block(ColorBalance),
            false,
            10,
            "shadows.cyanRed",
            "preserveLuminosity",
        ),
        (block(BlackWhite), false, 8, "reds", "tintColor"),
        (block(PhotoFilter), false, 3, "color", "preserveLuminosity"),
        (block(ChannelMixer), false, 13, "0.red", "monochrome"),
        (
            crate::dialog_default(ChannelMixer, crate::Defaults::rgb().with_cmyk(true)).unwrap(),
            true,
            20,
            "0.cyan",
            "3.constant",
        ),
        (
            set_adjustment_param(&block(ChannelMixer), "monochrome", 1.0).unwrap(),
            false,
            5,
            "0.red",
            "monochrome",
        ),
        (block(SelectiveColor), false, 37, "reds.cyan", "method"),
        (block(Posterize), false, 1, "levels", "levels"),
        (block(Threshold), false, 1, "level", "level"),
        (block(ColorLookup), false, 1, "preset", "preset"),
    ];
    let mut xyz = vec![0; 21];
    xyz[1] = 3;
    xyz[17] = 25;
    pages.push((
        AdjustmentData {
            key: *b"phfl",
            data: xyz.into(),
        },
        false,
        2,
        "density",
        "preserveLuminosity",
    ));
    pages
}

#[test]
fn schema_covers_every_editable_adjustment() {
    // Each page header fixes the group menu and dedicated editor. Control rows
    // give key, label, group, kind (bounds, decimals, unit), initial and reset.
    let mut expected = include_str!("adjustment_pages.txt").lines();
    for (block, cmyk, count, first, last) in editable_pages() {
        let page = adjustment_editor_in_mode(&block, cmyk).unwrap();
        assert_eq!(page.params.len(), count, "{}", page.title);
        assert_eq!(page.curves, count == 0);
        if count > 0 {
            assert_eq!(page.params[0].key, first);
            assert_eq!(page.params[count - 1].key, last);
        }
        let groups = page.groups.join(",");
        let header = format!("{} | {groups} | curves={}", page.title, page.curves);
        assert_eq!(expected.next(), Some(header.as_str()));
        let mut keys = std::collections::HashSet::new();
        for p in &page.params {
            let kind = match p.kind {
                ParamKind::Slider {
                    min,
                    max,
                    decimals,
                    unit,
                } => {
                    format!("{min}..{max} decimals={decimals} [{unit}]")
                }
                ParamKind::Check => "check".into(),
                ParamKind::Choice(items) => format!("choice {}", items.join(",")),
                ParamKind::Color => "color".into(),
            };
            let group = p.group.map_or("-", |i| page.groups[i]);
            let row = format!(
                "{} | {} | {group} | {kind} | {} | {}",
                p.key, p.label, p.value, p.default
            );
            assert_eq!(expected.next(), Some(row.as_str()), "{}", page.title);
            assert!(keys.insert(&p.key));
            assert!(!p.label.is_empty());
            assert!(p.group.is_none_or(|i| i < page.groups.len()));
            if let ParamKind::Slider { min, max, .. } = p.kind {
                assert!((min..=max).contains(&p.default));
                assert!((min..=max).contains(&p.value));
            }
        }
    }
    assert_eq!(expected.next(), None);
}

// Independent PSD locations in display order. Reading the edited page alone
// would miss two slots swapped in both the schema reader and writer.
fn assert_patch_location(
    block: &AdjustmentData,
    edited: &AdjustmentData,
    index: usize,
    count: usize,
    target: f64,
) {
    let descriptor_keys: &[&[u8]] = match &block.key {
        b"CgEd" => &[b"Brgh", b"Cntr"],
        b"vibA" => &[b"vibrance", b"Strt"],
        b"blwh" => &[
            b"Rd  ",
            b"Yllw",
            b"Grn ",
            b"Cyn ",
            b"Bl  ",
            b"Mgnt",
            b"useTint",
            b"tintColor",
        ],
        _ => &[],
    };
    if !descriptor_keys.is_empty() {
        let before = pictura_codec::read_descriptor(&block.data).unwrap();
        let after = pictura_codec::read_descriptor(&edited.data).unwrap();
        let key = descriptor_keys[index];
        assert_ne!(desc_item(&before, key), desc_item(&after, key));
        return;
    }
    let at = match &block.key {
        b"post" | b"thrs" | b"brit" | b"blnc" | b"shdH" => index * 2,
        b"PkCD" => 2 + index * 2,
        b"expA" | b"PkLt" => 2 + index * 4,
        b"levl" => 2 + index / 5 * 10 + [0, 2, 8, 4, 6][index % 5],
        b"shd2" => [0, 2, 6, 8, 10, 12, 14, 16, 18, 20, 22][index],
        b"hue2" if count == 4 => 4 + (index - 1) * 2,
        b"hue2" => 10 + (index - 1) / 3 * 14 + (index - 1) % 3 * 2,
        b"mixr" if count == 20 => 4 + index * 2,
        b"mixr" => 4 + index / 4 * 10 + [0, 2, 4, 8][index % 4],
        b"selc" if index == 36 => 2,
        b"selc" => 12 + index * 2,
        b"phfl" if count == 3 => [4, 12, 16][index],
        b"phfl" => [14, 18][index],
        key => panic!("missing layout for {key:?}"),
    };
    let bytes = match (&block.key, at) {
        (b"expA" | b"PkLt", _) => (target as f32).to_be_bytes().to_vec(),
        (b"phfl", 4) => vec![0, 0x12, 0, 0x34, 0, 0x56],
        (b"phfl", 12 | 14) => (target as u32).to_be_bytes().to_vec(),
        (b"phfl", 16 | 18) | (b"blnc", 18) => vec![target as u8],
        (b"levl", 10 | 20 | 30 | 40) | (b"shd2", 20 | 22) => {
            ((target * 100.0).round() as u16).to_be_bytes().to_vec()
        }
        _ => (target as i16).to_be_bytes().to_vec(),
    };
    let mut expected = block.data.to_vec();
    expected[at..at + bytes.len()].copy_from_slice(&bytes);
    assert_eq!(edited.data.as_slice(), expected, "{:?} #{index}", block.key);
}

#[test]
fn schema_edits_address_each_field() {
    for (block, cmyk, ..) in editable_pages() {
        let page = adjustment_editor_in_mode(&block, cmyk).unwrap();
        for (index, p) in page.params.iter().enumerate() {
            if matches!(
                p.key.as_str(),
                "monochrome" | "preset" | "useLegacy" | "colorize"
            ) {
                continue;
            }
            let target = match p.kind {
                ParamKind::Slider { min, max, .. } => {
                    let step = if max - min <= 1.0 { 0.25 } else { 1.0 };
                    if p.value + step <= max {
                        p.value + step
                    } else {
                        p.value - step
                    }
                }
                ParamKind::Check | ParamKind::Choice(_) => 1.0 - p.value,
                ParamKind::Color => f64::from(0x12_34_56u32),
            };
            let edited = set_adjustment_param_in_mode(&block, &p.key, target, cmyk)
                .unwrap_or_else(|| panic!("{} {}", page.title, p.key));
            assert_patch_location(&block, &edited, index, page.params.len(), target);
            assert_ne!(
                decode_adjustment(&block),
                decode_adjustment(&edited),
                "{} {}",
                page.title,
                p.key
            );
            let after = adjustment_editor_in_mode(&edited, cmyk).unwrap();
            assert_eq!(after.params.len(), page.params.len());
            for (before, now) in page.params.iter().zip(after.params) {
                let expected = if before.key == p.key {
                    target
                } else {
                    before.value
                };
                assert!(
                    (now.value - expected).abs() < 1e-6,
                    "{} {} after setting {}",
                    page.title,
                    before.key,
                    p.key
                );
            }
        }
    }
    let edited = set_adjustment_param(&levels(0, 255, 100), "blue.gamma", 15.0).unwrap();
    assert_eq!(&edited.data[40..42], &999u16.to_be_bytes());
    assert!(edited.data[42..].iter().all(|&b| b == 7));
}

#[test]
fn schema_rejects_invalid_edits() {
    let source = levels(0, 40, 100);
    let original = source.data.to_vec();
    assert!(set_adjustment_param(&source, "inputBlack", 50.0).is_none());
    assert!(set_adjustment_param(&source, "unknown", 1.0).is_none());

    let composite = AdjustmentData {
        key: *b"levl",
        data: original[..12].to_vec().into(),
    };
    assert!(set_adjustment_param(&composite, "red.gamma", 1.5).is_none());
    assert_eq!(source.data.as_slice(), original);
}

#[test]
fn schema_preserves_special_operations() {
    let legacy =
        set_adjustment_param(&encode_brightness_contrast(150, 0), "useLegacy", 1.0).unwrap();
    assert!(bc(&legacy).use_legacy);
    assert_eq!(bc(&legacy).brightness, 100);
    let dialog = |kind| crate::dialog_default(kind, crate::Defaults::rgb()).unwrap();
    let mixer = dialog(crate::AdjustmentKind::ChannelMixer);
    let gray = set_adjustment_param(&mixer, "monochrome", 1.0).unwrap();
    assert!(
        matches!(decode_adjustment(&gray),Some(Adjustment::ChannelMixer(p)) if p.monochrome && p.red == [40.0,40.0,20.0])
    );
    let lookup = dialog(crate::AdjustmentKind::ColorLookup);
    let chosen = set_adjustment_param(&lookup, "preset", 1.0).unwrap();
    assert_eq!(
        crate::color_lookup::color_lookup_preset_index(&chosen),
        Some(1)
    );
    let points = [(0, 1), (255, 240)];
    let curve = set_curve_points(&dialog(crate::AdjustmentKind::Curves), 2, &points).unwrap();
    assert_eq!(curve_points(&curve, 2).unwrap(), points);
    let hue = set_adjustment_param(&encode_hue_saturation(30, 0, 0), "colorize", 1.0).unwrap();
    assert_eq!(
        reset_adjustment(&hue).unwrap(),
        encode_hue_saturation(0, 0, 0)
    );
}
