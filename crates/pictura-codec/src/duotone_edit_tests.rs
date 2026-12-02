use super::*;

fn colored_spec(plates: u16) -> DuotoneSpec {
    let mut spec = DuotoneSpec::defaults(plates).unwrap();
    for (index, ink) in spec.inks.iter_mut().enumerate() {
        ink.name = format!("Ink {}", index + 1);
        ink.color = InkColor::from_rgb([20 + index as u8 * 50, 80, 140]);
        ink.transfer[6] = 200 + index as i16 * 137;
    }
    for (index, color) in spec.overprints.iter_mut().enumerate() {
        *color = InkColor::from_rgb([index as u8 * 17, 200, 80]);
    }
    spec
}

#[test]
fn ado_round_trips_all_ink_counts() {
    for plates in 1..=4 {
        let authored = colored_spec(plates);
        let bytes = encode_ado(&authored).unwrap();
        assert_eq!(bytes.len(), DUOTONE_DATA_SIZE);
        assert_eq!(&bytes[..4], &[0, 1, 0, plates as u8]);
        assert_eq!(decode_ado(&bytes).unwrap(), authored);
        assert_eq!(parse_duotone(&bytes).unwrap(), authored);
    }
}

#[test]
fn ado_supported_color_spaces_keep_native_records() {
    let colors = [
        (
            InkColor {
                space: 0,
                components: [65535, 0, 0, 0],
            },
            [255, 0, 0],
        ),
        (
            InkColor {
                space: 1,
                components: [0, 65535, 65535, 0],
            },
            [255, 0, 0],
        ),
        (
            InkColor {
                space: 2,
                components: [0, 65535, 65535, 65535],
            },
            [0, 255, 255],
        ),
        (
            InkColor {
                space: 7,
                components: [10_000, 0, 0, 0],
            },
            [255, 255, 255],
        ),
        (
            InkColor {
                space: 8,
                components: [5_000, 0, 0, 0],
            },
            [128, 128, 128],
        ),
    ];
    for (color, rgb) in colors {
        let mut spec = DuotoneSpec::defaults(1).unwrap();
        spec.inks[0].name = "Café".into();
        spec.inks[0].color = color;
        let bytes = encode_ado(&spec).unwrap();
        assert_eq!(&bytes[44..49], &[4, b'C', b'a', b'f', 0x8e]);
        assert_eq!(decode_ado(&bytes).unwrap(), spec);
        let converted = color.preview_rgb().unwrap();
        assert!(
            converted
                .into_iter()
                .zip(rgb)
                .all(|(actual, expected)| actual.abs_diff(expected) <= 1)
        );
    }
}

#[test]
fn ado_rejects_malformed_settings() {
    let bytes = encode_ado(&colored_spec(2)).unwrap();
    let mut oversized = bytes.to_vec();
    oversized.push(0);
    assert!(decode_ado(&oversized).is_none());
    assert!(decode_ado(&bytes[..bytes.len() - 1]).is_none());
    for (offset, value) in [(0, 2), (2, 5), (4, 3), (300, 1001), (300, u16::MAX)] {
        let mut malformed = bytes;
        malformed[offset..offset + 2].copy_from_slice(&value.to_be_bytes());
        assert!(decode_ado(&malformed).is_none(), "{offset}: {value}");
    }
    let mut invalid_name = bytes;
    invalid_name[44] = 64;
    assert!(decode_ado(&invalid_name).is_none());

    let mut invalid_model = colored_spec(2);
    invalid_model.inks[0].name = "x".repeat(64);
    assert!(encode_ado(&invalid_model).is_none());
}

#[test]
fn duotone_curve_maps_highlights_to_shadows() {
    assert_eq!(curve_density(&IDENTITY_CURVE, 0.0), 0.0);
    assert_eq!(curve_density(&IDENTITY_CURVE, 50.0), 0.5);
    assert_eq!(curve_density(&IDENTITY_CURVE, 100.0), 1.0);

    let curve = [10, 25, 50, 100, 175, 300, 500, 700, 725, 750, 875, 900, 975];
    for (&input, &output) in DUOTONE_INPUTS.iter().zip(&curve) {
        assert!(
            (curve_density(&curve, f64::from(input)) - f64::from(output) / 1000.0).abs() < 1e-12
        );
    }
    assert_eq!(curve_density(&curve, 45.0), 0.4);

    let ink = &DuotoneSpec::defaults(1).unwrap().inks[0];
    assert_eq!(
        duotone_spot_lut(ink),
        std::array::from_fn(|value| value as u8)
    );
}

#[test]
fn duotone_overprints_change_only_preview() {
    for plates in 2..=4 {
        let baseline = colored_spec(plates);
        let base_lut = duotone_preview_lut(&baseline).unwrap();
        for index in 0..baseline.overprints.len() {
            let mut custom = baseline.clone();
            custom.overprints[index] = InkColor::from_rgb([255, 0, 255]);
            let rendered = duotone_preview_lut(&custom).unwrap();
            assert_ne!(rendered, base_lut, "{plates} inks, combination {index}");
            assert!(
                custom
                    .inks
                    .iter()
                    .zip(&baseline.inks)
                    .all(|(edited, original)| {
                        duotone_spot_lut(edited) == duotone_spot_lut(original)
                    })
            );
        }
    }
}
