use super::fields as loc;
use super::{Field, ParamKind, Spec};
use pictura_core::{Adjustment, AdjustmentData, BrightnessContrastParams};

fn slider(key: &str, label: &str, field: Field, (min, max): (f64, f64), default: f64) -> Spec {
    let decimals = match field {
        Field::U16Hundredths(_) => 2,
        Field::F32(_) => 2,
        _ => 0,
    };
    Spec {
        key: key.into(),
        label: label.into(),
        field,
        kind: ParamKind::Slider {
            min,
            max,
            decimals,
            unit: "",
        },
        group: None,
        default,
    }
}

/// `spec` shown with `decimals` places instead of its field's default.
fn with_decimals(mut spec: Spec, places: u8) -> Spec {
    if let ParamKind::Slider { decimals, .. } = &mut spec.kind {
        *decimals = places;
    }
    spec
}

fn check(key: &str, label: &str, field: Field, default: bool) -> Spec {
    Spec {
        key: key.into(),
        label: label.into(),
        field,
        kind: ParamKind::Check,
        group: None,
        default: f64::from(u8::from(default)),
    }
}

fn grouped(mut spec: Spec, group: usize) -> Spec {
    spec.group = Some(group);
    spec
}

/// The page layout for a decodable block: title, groups, fields, curves, note.
pub(super) type Layout = (
    &'static str,
    Vec<&'static str>,
    Vec<Spec>,
    bool,
    Option<&'static str>,
);

pub(super) fn layout(
    data: &AdjustmentData,
    adjustment: &Adjustment,
    cmyk: bool,
    presets: &'static [&'static str],
) -> Option<Layout> {
    use Field::*;
    let plain = |title, specs| Some((title, Vec::new(), specs, false, None));
    match adjustment {
        Adjustment::BrightnessContrast(p) => {
            // A normal layer's values live in `CgEd`; a legacy `brit` holds them.
            let (brightness, contrast) = if data.key == *b"CgEd" {
                (DescLong(loc::BRGH), DescLong(loc::CNTR))
            } else {
                (I16(loc::BRIGHTNESS), I16(loc::CONTRAST))
            };
            let ((b0, b1), (c0, c1)) = BrightnessContrastParams::ranges(p.use_legacy);
            let range = |lo: i16, hi: i16| (f64::from(lo), f64::from(hi));
            plain(
                "Brightness/Contrast",
                vec![
                    slider("brightness", "Brightness", brightness, range(b0, b1), 0.0),
                    slider("contrast", "Contrast", contrast, range(c0, c1), 0.0),
                    check("useLegacy", "Use Legacy", BcLegacy(p.use_legacy), false),
                ],
            )
        }
        Adjustment::Levels(_) => {
            // `levl` record k (0 composite, 1–3 red/green/blue) starts at
            // 2 + 10k: input black, input white, output black, output white,
            // gamma × 100. The composite keys stay unprefixed.
            let mut specs = Vec::new();
            for (k, prefix) in ["", "red.", "green.", "blue."].into_iter().enumerate() {
                let [input_black, input_white, output_black, output_white, gamma] = loc::levels(k);
                for spec in [
                    slider(
                        "inputBlack",
                        "Input Black",
                        U16(input_black),
                        (0.0, 253.0),
                        0.0,
                    ),
                    slider(
                        "inputWhite",
                        "Input White",
                        U16(input_white),
                        (2.0, 255.0),
                        255.0,
                    ),
                    slider("gamma", "Gamma", U16Hundredths(gamma), (0.1, 9.99), 1.0),
                    slider(
                        "outputBlack",
                        "Output Black",
                        U16(output_black),
                        (0.0, 255.0),
                        0.0,
                    ),
                    slider(
                        "outputWhite",
                        "Output White",
                        U16(output_white),
                        (0.0, 255.0),
                        255.0,
                    ),
                ] {
                    let key = format!("{prefix}{}", spec.key);
                    specs.push(grouped(Spec { key, ..spec }, k));
                }
            }
            Some((
                "Levels",
                vec!["RGB", "Red", "Green", "Blue"],
                specs,
                false,
                None,
            ))
        }
        Adjustment::Exposure(_) => plain(
            "Exposure",
            vec![
                slider(
                    "exposure",
                    "Exposure",
                    F32(loc::floats(0)),
                    (-20.0, 20.0),
                    0.0,
                ),
                // CS6 shows Offset to four places ("0.0000").
                with_decimals(
                    slider("offset", "Offset", F32(loc::floats(1)), (-0.5, 0.5), 0.0),
                    4,
                ),
                slider(
                    "gamma",
                    "Gamma Correction",
                    F32(loc::floats(2)),
                    (0.01, 9.99),
                    1.0,
                ),
            ],
        ),
        Adjustment::Light(_) => {
            let band = |key, label, at| {
                with_decimals(
                    slider(key, label, F32(loc::floats(at)), (-100.0, 100.0), 0.0),
                    0,
                )
            };
            plain(
                "Light",
                vec![
                    slider(
                        "exposure",
                        "Exposure",
                        F32(loc::floats(0)),
                        (-5.0, 5.0),
                        0.0,
                    ),
                    band("contrast", "Contrast", 1),
                    band("highlights", "Highlights", 2),
                    band("shadows", "Shadows", 3),
                    band("whites", "Whites", 4),
                    band("blacks", "Blacks", 5),
                ],
            )
        }
        Adjustment::ClarityDehaze(_) => plain(
            "Clarity and Dehaze",
            vec![
                slider(
                    "clarity",
                    "Clarity",
                    I16(loc::CLARITY),
                    (-100.0, 100.0),
                    0.0,
                ),
                slider("dehaze", "Dehaze", I16(loc::DEHAZE), (-100.0, 100.0), 0.0),
            ],
        ),
        Adjustment::Vibrance(_) => plain(
            "Vibrance",
            vec![
                slider(
                    "vibrance",
                    "Vibrance",
                    DescLong(loc::VIBRANCE),
                    (-100.0, 100.0),
                    0.0,
                ),
                slider(
                    "saturation",
                    "Saturation",
                    DescLong(loc::SATURATION),
                    (-100.0, 100.0),
                    0.0,
                ),
            ],
        ),
        Adjustment::ShadowsHighlights(params) => {
            let expanded = params.local.is_some();
            let mut specs = vec![
                slider(
                    "shadowAmount",
                    "Shadows Amount",
                    U16(loc::SHADOW_AMOUNT),
                    (0.0, 100.0),
                    if expanded { 35.0 } else { 0.0 },
                ),
                slider(
                    "highlightAmount",
                    "Highlights Amount",
                    U16(loc::HIGHLIGHT_AMOUNT),
                    (0.0, 100.0),
                    0.0,
                ),
            ];
            if expanded {
                specs.extend([
                    slider(
                        "shadowWidth",
                        "Shadows Tonal Width",
                        U16(loc::SHADOW_WIDTH),
                        (0.0, 100.0),
                        50.0,
                    ),
                    slider(
                        "shadowRadius",
                        "Shadows Radius",
                        U16(loc::SHADOW_RADIUS),
                        (0.0, 500.0),
                        30.0,
                    ),
                    slider(
                        "highlightWidth",
                        "Highlights Tonal Width",
                        U16(loc::HIGHLIGHT_WIDTH),
                        (0.0, 100.0),
                        50.0,
                    ),
                    slider(
                        "highlightRadius",
                        "Highlights Radius",
                        U16(loc::HIGHLIGHT_RADIUS),
                        (0.0, 500.0),
                        30.0,
                    ),
                    slider(
                        "brightness",
                        "Brightness",
                        I16(loc::LOCAL_BRIGHTNESS),
                        (-100.0, 100.0),
                        0.0,
                    ),
                    slider(
                        "colorCorrection",
                        "Color Correction",
                        I16(loc::COLOR_CORRECTION),
                        (-100.0, 100.0),
                        20.0,
                    ),
                    slider(
                        "midtoneContrast",
                        "Midtone Contrast",
                        I16(loc::MIDTONE_CONTRAST),
                        (-100.0, 100.0),
                        0.0,
                    ),
                    slider(
                        "blackClip",
                        "Black Clip",
                        U16Hundredths(loc::BLACK_CLIP),
                        (0.0, 10.0),
                        0.01,
                    ),
                    slider(
                        "whiteClip",
                        "White Clip",
                        U16Hundredths(loc::WHITE_CLIP),
                        (0.0, 10.0),
                        0.01,
                    ),
                ]);
            }
            for spec in &mut specs {
                if let ParamKind::Slider { unit, .. } = &mut spec.kind {
                    *unit = match spec.key.as_str() {
                        "shadowAmount" | "highlightAmount" | "shadowWidth" | "highlightWidth"
                        | "blackClip" | "whiteClip" => "%",
                        "shadowRadius" | "highlightRadius" => "px",
                        _ => "",
                    };
                }
            }
            plain("Shadows/Highlights", specs)
        }
        Adjustment::HueSaturation(params) => {
            if params.colorize {
                return Some((
                    "Hue/Saturation",
                    vec!["Colorize"],
                    vec![
                        check("colorize", "Colorize", HueColorize(params.colorize), false),
                        slider(
                            "colorizeHue",
                            "Hue",
                            I16(loc::COLORIZE[0]),
                            (0.0, 360.0),
                            0.0,
                        ),
                        slider(
                            "colorizeSaturation",
                            "Saturation",
                            I16(loc::COLORIZE[1]),
                            (0.0, 100.0),
                            25.0,
                        ),
                        slider(
                            "colorizeLightness",
                            "Lightness",
                            I16(loc::COLORIZE[2]),
                            (-100.0, 100.0),
                            0.0,
                        ),
                    ],
                    false,
                    Some("Colorize uses absolute hue, saturation and lightness."),
                ));
            }
            // Master at 10..16, then range k's Hue/Saturation/Lightness at
            // 16 + 14k + 8. The Master keys stay unprefixed.
            let mut specs = vec![check(
                "colorize",
                "Colorize",
                HueColorize(params.colorize),
                false,
            )];
            for (k, prefix) in [
                "",
                "reds.",
                "yellows.",
                "greens.",
                "cyans.",
                "blues.",
                "magentas.",
            ]
            .into_iter()
            .enumerate()
            {
                let settings = loc::hue_settings(k);
                for (i, (key, label, max)) in [
                    ("hue", "Hue", 180.0),
                    ("saturation", "Saturation", 100.0),
                    ("lightness", "Lightness", 100.0),
                ]
                .into_iter()
                .enumerate()
                {
                    let spec = slider(key, label, I16(settings[i]), (-max, max), 0.0);
                    specs.push(grouped(
                        Spec {
                            key: format!("{prefix}{key}"),
                            ..spec
                        },
                        k,
                    ));
                }
            }
            Some((
                "Hue/Saturation",
                vec![
                    "Master", "Reds", "Yellows", "Greens", "Cyans", "Blues", "Magentas",
                ],
                specs,
                false,
                None,
            ))
        }
        Adjustment::ColorBalance(_) => {
            let mut specs = Vec::new();
            for tone in 0..3 {
                for (c, (key, label)) in [
                    ("cyanRed", "Cyan / Red"),
                    ("magentaGreen", "Magenta / Green"),
                    ("yellowBlue", "Yellow / Blue"),
                ]
                .into_iter()
                .enumerate()
                {
                    let field = I16(loc::balance(tone, c));
                    let key = format!("{}.{key}", ["shadows", "midtones", "highlights"][tone]);
                    specs.push(grouped(
                        slider(&key, label, field, (-100.0, 100.0), 0.0),
                        tone,
                    ));
                }
            }
            specs.push(check(
                "preserveLuminosity",
                "Preserve Luminosity",
                Flag(loc::PRESERVE),
                true,
            ));
            Some((
                "Color Balance",
                vec!["Shadows", "Midtones", "Highlights"],
                specs,
                false,
                None,
            ))
        }
        Adjustment::BlackWhite(_) => plain(
            "Black & White",
            [
                ("reds", "Reds"),
                ("yellows", "Yellows"),
                ("greens", "Greens"),
                ("cyans", "Cyans"),
                ("blues", "Blues"),
                ("magentas", "Magentas"),
            ]
            .into_iter()
            .zip(loc::BW)
            .map(|((key, label), (item, default))| {
                slider(key, label, DescLong(item), (-200.0, 300.0), default)
            })
            .chain([
                check("tint", "Tint", DescBool(loc::TINT), false),
                Spec {
                    key: "tintColor".into(),
                    label: "Tint Color".into(),
                    field: DescColor(loc::TINT_COLOR),
                    kind: ParamKind::Color,
                    group: None,
                    // photorust's default tint, hue 42° saturation 20%.
                    default: f64::from(0xe1_d3_b4u32),
                },
            ])
            .collect(),
        ),
        Adjustment::PhotoFilter(_) => {
            // Version 3 stores the colour as CIE XYZ: its density and
            // luminosity are editable, its colour is not.
            let v3 = data.data.get(..2) == Some(&[0, 3]);
            let (density, preserve) = loc::photo_filter(v3);
            let mut specs = Vec::new();
            if !v3 {
                specs.push(Spec {
                    key: "color".into(),
                    label: "Color".into(),
                    field: Rgb16(loc::PHOTO_RGB),
                    kind: ParamKind::Color,
                    group: None,
                    default: f64::from(0xec_8a_00u32),
                });
            }
            specs.push(slider(
                "density",
                "Density",
                U32(density),
                (1.0, 100.0),
                25.0,
            ));
            specs.push(check(
                "preserveLuminosity",
                "Preserve Luminosity",
                Flag(preserve),
                true,
            ));
            plain("Photo Filter", specs)
        }
        Adjustment::ChannelMixer(params) => {
            let mut specs = Vec::new();
            if cmyk {
                let outputs = ["Cyan", "Magenta", "Yellow", "Black"];
                let sources = ["cyan", "magenta", "yellow", "black"];
                for (output, _) in outputs.iter().enumerate() {
                    for (source, label) in ["Cyan", "Magenta", "Yellow", "Black"]
                        .into_iter()
                        .enumerate()
                    {
                        let key = format!("{output}.{}", sources[source]);
                        let field = I16(loc::mixer(output, source));
                        let default = f64::from(u8::from(source == output) * 100);
                        specs.push(grouped(
                            slider(&key, label, field, (-200.0, 200.0), default),
                            output,
                        ));
                    }
                    let key = format!("{output}.constant");
                    specs.push(grouped(
                        slider(
                            &key,
                            "Constant",
                            I16(loc::mixer(output, 4)),
                            (-200.0, 200.0),
                            0.0,
                        ),
                        output,
                    ));
                }
                return Some(("Channel Mixer", outputs.to_vec(), specs, false, None));
            }
            let outputs: Vec<&'static str> = if params.monochrome {
                vec!["Gray"]
            } else {
                vec!["Red", "Green", "Blue"]
            };
            for (output, _) in outputs.iter().enumerate() {
                let identity = |source: usize| f64::from(u8::from(source == output) * 100);
                for (source, label) in ["Red", "Green", "Blue"].into_iter().enumerate() {
                    let key = format!("{output}.{}", label.to_lowercase());
                    let field = I16(loc::mixer(output, source));
                    let default = if params.monochrome {
                        0.0
                    } else {
                        identity(source)
                    };
                    specs.push(grouped(
                        slider(&key, label, field, (-200.0, 200.0), default),
                        output,
                    ));
                }
                let key = format!("{output}.constant");
                specs.push(grouped(
                    slider(
                        &key,
                        "Constant",
                        I16(loc::mixer(output, 4)),
                        (-200.0, 200.0),
                        0.0,
                    ),
                    output,
                ));
            }
            specs.push(check("monochrome", "Monochrome", Monochrome, false));
            Some((
                "Channel Mixer",
                outputs,
                specs,
                false,
                params
                    .monochrome
                    .then_some("Monochrome: edits the gray output."),
            ))
        }
        Adjustment::SelectiveColor(_) => {
            let colours = [
                "Reds", "Yellows", "Greens", "Cyans", "Blues", "Magentas", "Whites", "Neutrals",
                "Blacks",
            ];
            let mut specs = Vec::new();
            for (range, colour) in colours.iter().enumerate() {
                for (ink, label) in ["Cyan", "Magenta", "Yellow", "Black"]
                    .into_iter()
                    .enumerate()
                {
                    let key = format!("{}.{}", colour.to_lowercase(), label.to_lowercase());
                    let field = I16(loc::selective(range, ink));
                    specs.push(grouped(
                        slider(&key, label, field, (-100.0, 100.0), 0.0),
                        range,
                    ));
                }
            }
            specs.push(Spec {
                key: "method".into(),
                label: "Method".into(),
                // Stored 0 Relative, 1 Absolute; the menu lists Relative first.
                field: U16(loc::METHOD),
                kind: ParamKind::Choice(&["Relative", "Absolute"]),
                group: None,
                default: 0.0,
            });
            Some(("Selective Color", colours.to_vec(), specs, false, None))
        }
        Adjustment::Posterize(_) => plain(
            "Posterize",
            vec![slider(
                "levels",
                "Levels",
                U16(loc::POSTERIZE_LEVELS),
                (2.0, 255.0),
                4.0,
            )],
        ),
        Adjustment::Threshold(_) => plain(
            "Threshold",
            vec![slider(
                "level",
                "Threshold Level",
                U16(loc::THRESHOLD_LEVEL),
                (1.0, 255.0),
                128.0,
            )],
        ),
        Adjustment::Curves(_) => Some(("Curves", Vec::new(), Vec::new(), true, None)),
        Adjustment::Invert => Some((
            "Invert",
            Vec::new(),
            Vec::new(),
            false,
            Some("Invert has no settings."),
        )),
        Adjustment::GradientMap(_) => note("Gradient Map"),
        Adjustment::ColorLookup(_) => Some((
            "Color Lookup",
            Vec::new(),
            vec![Spec {
                key: "preset".into(),
                label: "Preset".into(),
                field: Preset,
                kind: ParamKind::Choice(presets),
                group: None,
                default: 0.0,
            }],
            false,
            None,
        )),
        Adjustment::Desaturate
        | Adjustment::Equalize
        | Adjustment::Auto(_)
        | Adjustment::ConfiguredAuto(_)
        | Adjustment::ReplaceColor(_)
        | Adjustment::MatchColor(_)
        | Adjustment::Variations(_) => None,
    }
}

// ponytail: Gradient Map and fill layers have read-only Properties pages until their editors exist.
pub(super) fn note(title: &'static str) -> Option<Layout> {
    Some((
        title,
        Vec::new(),
        Vec::new(),
        false,
        Some("These settings cannot be edited here yet."),
    ))
}
