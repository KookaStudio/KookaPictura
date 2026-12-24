use super::*;

#[test]
fn healing_tip_configuration_changes_coverage() {
    let doc = layer_doc(64, 64, BASE);
    let mut stroke = HealStroke::begin(&doc, "0", 20, 100).unwrap();
    stroke.configure_tip(200, 90, 20, 0);
    let bounds = stroke.dab_scaled(20.5, 24.5, 0.5).unwrap();
    assert!(bounds.height() >= 7);
    assert!(bounds.width() <= 3);
    assert!(stroke.dab_scaled(40.5, 24.5, 0.5).is_none());
    assert!(stroke.dab_scaled(61.5, 24.5, 0.5).is_some());
}

#[test]
fn healing_diffusion_smooths_the_repair() {
    let repair = |diffusion| {
        let mut doc = layer_doc(48, 48, [128, 128, 128, 255]);
        let donor = RgbaImage {
            width: 48,
            height: 48,
            data: (0..48 * 48)
                .map(|index| {
                    let value = if (index / 48 + index % 48) % 2 == 0 {
                        180
                    } else {
                        76
                    };
                    [value, value, value, 255]
                })
                .collect(),
        };
        let mut stroke = HealStroke::begin(&doc, "0", 12, 100).unwrap();
        stroke.configure_tip(25, 0, 100, diffusion);
        stroke.set_source_surface(donor);
        stroke.dab(24.5, 24.5);
        stroke
            .commit(
                &mut doc,
                HealMode::ContentAware,
                Some((0, 0)),
                Transfer::Full,
            )
            .unwrap()
            .expect("a populated gesture commits");
        let a = channel(&doc, 0, 0, 24, 24);
        let b = channel(&doc, 0, 0, 25, 24);
        assert_eq!(channel(&doc, 0, -1, 24, 24), 255);
        a.abs_diff(b)
    };
    let low = repair(1);
    assert!(low > 60);
    assert!(repair(7) < low / 2);
}

#[test]
fn healing_transforms_explicit_donor() {
    use crate::stamp::SourceTransform;

    let mut donor = RgbaImage {
        width: 32,
        height: 32,
        data: vec![[128, 128, 128, 255]; 32 * 32],
    };
    donor.set(11, 12, [240, 240, 240, 255]);

    for (transform, expected) in [
        (SourceTransform::default(), (31, 32)),
        (
            SourceTransform {
                scale_x: -1.0,
                ..SourceTransform::default()
            },
            (33, 32),
        ),
        (
            SourceTransform {
                angle_deg: 90.0,
                ..SourceTransform::default()
            },
            (32, 33),
        ),
        (
            SourceTransform {
                scale_x: -2.0,
                scale_y: 1.0,
                angle_deg: 90.0,
            },
            (32, 30),
        ),
    ] {
        let mut doc = layer_doc(64, 64, [128, 128, 128, 255]);
        let mut stroke = HealStroke::begin(&doc, "0", 10, 100).unwrap();
        stroke.set_source_surface(donor.clone());
        stroke.dab(32.5, 32.5);
        stroke
            .commit_transformed(
                &mut doc,
                HealMode::ContentAware,
                Some((-20, -20)),
                Transfer::Full,
                Some(((32.5, 32.5), transform)),
            )
            .unwrap()
            .expect("a populated gesture commits");

        let peak = channel(&doc, 0, 0, expected.0, expected.1);
        assert!(
            peak > 200,
            "{transform:?}: expected texture at {expected:?}, got {peak}"
        );
        if !transform.is_identity() {
            assert!(
                channel(&doc, 0, 0, 31, 32) < 160,
                "{transform:?}: untransformed texture remains"
            );
        }
    }
}

#[test]
fn healing_native_channels() {
    for (mode, count) in [
        (ColorMode::Rgb, 3),
        (ColorMode::Grayscale, 1),
        (ColorMode::Cmyk, 4),
        (ColorMode::Lab, 3),
        (ColorMode::Multichannel, 5),
    ] {
        let mut doc = layer_doc(32, 32, BASE);
        doc.mode = mode;
        let mut channels: Vec<Channel> = (0..count)
            .map(|id| Channel {
                id,
                data: vec![80 + id as u8 * 20; 32 * 32].into(),
            })
            .collect();
        for c in &mut channels {
            for y in 14..18 {
                for x in 14..18 {
                    c.data[y * 32 + x] = 240;
                }
            }
        }
        channels.push(Channel {
            id: -1,
            data: vec![255; 32 * 32].into(),
        });
        *doc.layers[0].channels_mut() = channels;
        let mut stroke = HealStroke::begin(&doc, "0", 8, 100).unwrap();
        stroke.dab(16.0, 16.0);
        stroke
            .commit(&mut doc, HealMode::ProximityMatch, None, Transfer::Full)
            .unwrap()
            .expect("a populated gesture commits");
        for id in 0..count {
            let actual = channel(&doc, 0, id, 16, 16);
            let expected = 80 + id as u8 * 20;
            assert!(
                (i16::from(actual) - i16::from(expected)).abs() <= 6,
                "{mode:?} channel {id}: {actual} instead of {expected}"
            );
        }
        assert_eq!(doc.layers[0].channels().len(), count as usize + 1);
        assert_eq!(channel(&doc, 0, -1, 16, 16), 255);
    }
}

#[test]
fn healing_selection_boundary() {
    let mut doc = layer_doc(48, 48, [180, 180, 180, 255]);
    for y in 0..48 {
        for x in 24..48 {
            for c in &mut doc.layers[0].channels_mut()[..3] {
                c.data[y * 48 + x] = 10;
            }
        }
    }
    for y in 21..27 {
        for x in 18..23 {
            for c in &mut doc.layers[0].channels_mut()[..3] {
                c.data[y * 48 + x] = 20;
            }
        }
    }
    let mask: Vec<u8> = (0..48 * 48)
        .map(|i| if i % 48 < 24 { 255 } else { 0 })
        .collect();
    let selection = pictura_core::Coverage::for_canvas(&mask.into(), 48, 48).unwrap();
    let mut stroke = HealStroke::begin(&doc, "0", 10, 100).unwrap();
    stroke.set_selection(selection);
    stroke.dab(21.0, 24.0);
    stroke
        .commit(&mut doc, HealMode::ProximityMatch, None, Transfer::Full)
        .unwrap()
        .expect("a populated gesture commits");
    assert!(
        channel(&doc, 0, 0, 21, 24) >= 165,
        "outside black contaminated the repair"
    );
    assert_eq!(channel(&doc, 0, 0, 25, 24), 10, "outside selection changed");
}

#[test]
fn healing_blend_modes() {
    fn repair(mode: HealBlendMode) -> Vec<u8> {
        let mut doc = layer_doc(48, 32, [160, 100, 60, 255]);
        for y in 0..32 {
            for x in 0..20 {
                let value = if (x + y) % 2 == 0 { 35 } else { 220 };
                for c in &mut doc.layers[0].channels_mut()[..3] {
                    c.data[y * 48 + x] = value;
                }
            }
        }
        let mut stroke = HealStroke::begin(&doc, "0", 10, 30).unwrap();
        stroke.set_blend_mode(mode);
        stroke.dab(32.0, 16.0);
        stroke
            .commit(
                &mut doc,
                HealMode::ProximityMatch,
                Some((-20, 0)),
                Transfer::Full,
            )
            .unwrap()
            .expect("a populated gesture commits");
        (11..21)
            .flat_map(|y| (27..37).map(move |x| (x, y)))
            .map(|(x, y)| channel(&doc, 0, 0, x, y))
            .collect()
    }
    let normal = repair(HealBlendMode::Normal);
    let replace = repair(HealBlendMode::Replace);
    assert_ne!(
        normal, replace,
        "Replace must retain a different soft-edge texture"
    );
    for mode in [
        HealBlendMode::Multiply,
        HealBlendMode::Screen,
        HealBlendMode::Darken,
        HealBlendMode::Lighten,
        HealBlendMode::Color,
        HealBlendMode::Luminosity,
    ] {
        assert_ne!(normal, repair(mode), "{mode:?} was ignored");
    }
}

#[test]
fn healing_selection_and_alpha() {
    let mut doc = layer_doc(32, 32, [150, 150, 150, 80]);
    doc.layers[0].lock = doc.layers[0].lock.with(LockFlags::TRANSPARENCY, true);
    for y in 12..20 {
        for x in 12..20 {
            for c in &mut doc.layers[0].channels_mut()[..3] {
                c.data[y * 32 + x] = 10;
            }
        }
    }
    let mask: Vec<u8> = (0..32 * 32)
        .map(|i| if i % 32 < 16 { 255 } else { 0 })
        .collect();
    let selection = pictura_core::Coverage::for_canvas(&mask.into(), 32, 32).unwrap();
    let mut stroke = HealStroke::begin(&doc, "0", 10, 100).unwrap();
    stroke.set_selection(selection);
    stroke.dab(16.0, 16.0);
    stroke
        .commit(&mut doc, HealMode::ProximityMatch, None, Transfer::Full)
        .unwrap()
        .expect("selected part commits");
    for y in 0..32 {
        for x in 0..32 {
            assert_eq!(channel(&doc, 0, -1, x, y), 80);
            if x >= 16 && (12..20).contains(&y) && x < 20 {
                assert_eq!(channel(&doc, 0, 0, x, y), 10);
            }
        }
    }
}

#[test]
fn healing_growth_preserves_off_canvas_layer() {
    let layer = PsdRect {
        left: -16,
        top: -8,
        right: 16,
        bottom: 24,
    };
    let region = PsdRect {
        left: 30,
        top: 10,
        right: 34,
        bottom: 14,
    };
    let canvas = PsdRect {
        left: 0,
        top: 0,
        right: 64,
        bottom: 64,
    };
    let grown = super::super::stroke::healing_growth_rect(layer, region, canvas).unwrap();
    assert_eq!(grown.left, layer.left);
    assert_eq!(grown.top, layer.top);
    assert!(grown.right >= region.right && grown.bottom >= region.bottom);
    assert_eq!(grown.union(layer), grown);
}

#[test]
fn composite_sampling_writes_flat_pixels_to_transparent_target() {
    for sampled in [false, true] {
        let mut doc = layer_doc(32, 32, [0, 0, 0, 0]);
        let surface = RgbaImage {
            width: 32,
            height: 32,
            data: vec![[120, 120, 120, 255]; 32 * 32],
        };
        let mut stroke = HealStroke::begin(&doc, "0", 8, 100).unwrap();
        stroke.set_source_surface(surface);
        stroke.dab(16.0, 16.0);
        stroke
            .commit(
                &mut doc,
                HealMode::ProximityMatch,
                if sampled { Some((4, 0)) } else { None },
                Transfer::Full,
            )
            .unwrap()
            .expect("repair commits");
        assert_eq!(channel(&doc, 0, -1, 16, 16), 255, "sampled={sampled}");
        assert_eq!(channel(&doc, 0, 0, 16, 16), 120, "sampled={sampled}");
    }
}

#[test]
fn blend_mode_applies_soft_coverage_once() {
    let original = RgbaImage {
        width: 1,
        height: 1,
        data: vec![[200, 200, 200, 255]],
    };
    let mut healed = RgbaImage {
        width: 1,
        height: 1,
        data: vec![[100, 100, 100, 255]],
    };
    let area = PsdRect {
        left: 0,
        top: 0,
        right: 1,
        bottom: 1,
    };
    super::super::stroke::blend_result(
        &mut healed,
        &original,
        area,
        &[0.5],
        area,
        HealBlendMode::Multiply,
        None,
    );
    assert!((i16::from(healed.data[0][0]) - 139).abs() <= 1);
}

#[test]
fn spot_blend_mode_applies_to_rebuilt_margin() {
    let area = PsdRect {
        left: 4,
        top: 4,
        right: 8,
        bottom: 8,
    };
    let original = RgbaImage {
        width: 12,
        height: 12,
        data: vec![[200, 200, 200, 255]; 144],
    };
    let mut healed = RgbaImage {
        width: 12,
        height: 12,
        data: vec![[100, 100, 100, 255]; 144],
    };
    let coverage = vec![1.0; 16];
    let margin = proximity::margin(area, &coverage);
    let work = super::super::Work::new(original.rect(), area, &coverage, margin).unwrap();
    let x = 3;
    let y = 5;
    let weight = work.weight[(y - work.rect.top) as usize * work.w + (x - work.rect.left) as usize];
    assert_eq!(weight, 1.0);
    super::super::stroke::blend_result(
        &mut healed,
        &original,
        area,
        &coverage,
        area.grow(margin),
        HealBlendMode::Multiply,
        Some((HealMode::ProximityMatch, &coverage)),
    );
    let expected = 200.0 + weight * (200.0 * 100.0 / 255.0 - 200.0);
    assert!((f32::from(healed.get(x, y)[0]) - expected).abs() <= 1.0);
}

#[test]
fn spot_blend_mode_applies_inside_rectangular_margin() {
    let area = PsdRect {
        left: 4,
        top: 4,
        right: 8,
        bottom: 8,
    };
    let original = RgbaImage {
        width: 12,
        height: 12,
        data: vec![[200, 200, 200, 255]; 144],
    };
    let mut healed = RgbaImage {
        width: 12,
        height: 12,
        data: vec![[100, 100, 100, 255]; 144],
    };
    let coverage = vec![
        0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 1.0, 0.0, 0.0, 1.0, 1.0, 0.0, 0.0, 0.0, 0.0, 0.0,
    ];
    let margin = proximity::margin(area, &coverage);
    super::super::stroke::blend_result(
        &mut healed,
        &original,
        area,
        &coverage,
        area.grow(margin),
        HealBlendMode::Multiply,
        Some((HealMode::ProximityMatch, &coverage)),
    );
    assert!((i16::from(healed.get(4, 4)[0]) - 78).abs() <= 1);
}

#[test]
fn healing_refuses_normalized_native_and_retained_native_layers() {
    for mode in [ColorMode::Cmyk, ColorMode::Lab, ColorMode::Indexed] {
        let mut doc = layer_doc(32, 32, BASE);
        let palette = (mode == ColorMode::Indexed).then_some([0; 768]);
        doc.source.set_encoding(Some(mode), palette).unwrap();
        let before = doc.layers[0].channels().clone();
        assert!(HealStroke::begin(&doc, "0", 8, 100).is_err());
        assert_eq!(*doc.layers[0].channels(), before);
    }
    let mut doc = layer_doc(32, 32, BASE);
    doc.mode = ColorMode::Lab;
    let rect = doc.layers[0].rect;
    doc.layers[0].source_channels = Some(pictura_core::SourceChannels::new(
        BitDepth::Eight,
        rect,
        vec![(0, pictura_core::Samples::U8(vec![12; 32 * 32].into()))],
    ));
    let before = doc.layers[0].source_channels.clone();
    assert!(HealStroke::begin(&doc, "0", 8, 100).is_err());
    assert_eq!(doc.layers[0].source_channels, before);
}

#[test]
fn distant_healing_matches_contiguous_window() {
    use crate::stamp::SourceTransform;

    let mut doc = layer_doc(384, 256, BASE);
    for y in 0..96 {
        for x in 0..96 {
            doc.layers[0].channels_mut()[0].data[y * 384 + x] = ((17 * x + 23 * y) % 256) as u8;
        }
    }
    let repair = |whole_selection: bool, transform: SourceTransform| {
        let mut copy = doc.clone();
        let mut stroke = HealStroke::begin(&copy, "0", 22, 75).unwrap();
        if whole_selection {
            // A selection needs a contiguous boundary, even when every pixel is selected.
            stroke.set_selection(
                pictura_core::Coverage::for_canvas(&vec![255; 384 * 256].into(), 384, 256).unwrap(),
            );
        }
        stroke.dab(310.5, 202.5);
        stroke.dab(326.5, 211.5);
        stroke
            .commit_transformed(
                &mut copy,
                HealMode::default(),
                Some((-260, -156)),
                Transfer::Full,
                Some(((310.5, 202.5), transform)),
            )
            .unwrap()
            .expect("nonempty repair");
        copy
    };
    for transform in [
        SourceTransform::default(),
        SourceTransform {
            scale_x: -1.0,
            scale_y: 1.0,
            angle_deg: 90.0,
        },
    ] {
        let actual = repair(false, transform);
        let reference = repair(true, transform);
        assert_ne!(actual.layers[0].channels(), doc.layers[0].channels());
        assert_eq!(actual.layers[0].channels(), reference.layers[0].channels());
    }
}

#[test]
fn healing_solver_matches_serial_sweeps() {
    // Include a clipped edge, irregular holes, and both sides of the serial cutoff.
    for (w, h) in [(19, 13), (149, 53)] {
        let source: Vec<[f32; 4]> = (0..w * h)
            .map(|i| std::array::from_fn(|c| ((i * 13 + c * 71) % 256) as f32))
            .collect();
        let mask: Vec<bool> = (0..w * h).map(|i| i % 7 != 2).collect();
        let start = vec![[97.0, 112.0, 138.0, 255.0]; w * h];
        for src in [None, Some(source.as_slice())] {
            let omega = if src.is_some() { POISSON_OMEGA } else { 1.0 };
            let mut expected = start.clone();
            let mut actual = start.clone();
            relax(&mut actual, &mask, w, h, 12, src, omega);
            for _ in 0..12 {
                for parity in 0..2 {
                    for (i, &covered) in mask.iter().enumerate() {
                        let (x, y) = (i % w, i / w);
                        if !covered || (x + y) % 2 != parity {
                            continue;
                        }
                        for c in 0..4 {
                            let mut count = 0.0;
                            let mut sum = 0.0;
                            for j in neighbours(i, x, y, w, h).into_iter().flatten() {
                                sum += expected[j][c] + src.map_or(0.0, |s| s[i][c] - s[j][c]);
                                count += 1.0;
                            }
                            let before = expected[i][c];
                            expected[i][c] =
                                (before + omega * (sum / count - before)).clamp(0.0, 255.0);
                        }
                    }
                }
            }
            assert_eq!(actual, expected);
        }
    }
}
