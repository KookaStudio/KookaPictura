use super::*;

#[test]
fn every_mode_stays_in_range_and_multiply_is_the_product() {
    for mode in TEXTURE_MODES {
        for a in [0.0, 0.25, 0.5, 0.75, 1.0] {
            for t in [0.0, 0.3, 0.6, 1.0] {
                let v = mode.apply(a, t);
                assert!((0.0..=1.0).contains(&v), "{mode:?}({a}, {t}) = {v}");
            }
        }
    }
    assert_eq!(BlendMode::Multiply.apply(0.5, 0.5), 0.25);
    assert_eq!(BlendMode::Subtract.apply(0.5, 0.25), 0.0);
    assert_eq!(BlendMode::Darken.apply(0.8, 0.3), 0.3);
    assert_eq!(BlendMode::HardMix.apply(0.6, 0.5), 1.0);
    assert_eq!(BlendMode::HardMix.apply(0.4, 0.5), 0.0);
    assert_eq!(BlendMode::Height.apply(0.4, 0.5), 0.0);
    assert_eq!(BlendMode::Height.apply(0.6, 0.5), 0.6);
}

#[test]
fn mode_indices_follow_the_menus() {
    assert_eq!(
        BlendMode::from_index(&TEXTURE_MODES, 1),
        BlendMode::Subtract
    );
    assert_eq!(BlendMode::from_index(&TEXTURE_MODES, 9), BlendMode::Height);
    assert_eq!(BlendMode::from_index(&DUAL_MODES, 1), BlendMode::Darken);
    assert_eq!(
        BlendMode::from_index(&DUAL_MODES, 7),
        BlendMode::LinearHeight
    );
    assert_eq!(BlendMode::from_index(&DUAL_MODES, 42), BlendMode::Multiply);
    assert_eq!(BlendMode::from_index(&DUAL_MODES, -1), BlendMode::Multiply);
}

pub(crate) fn checker() -> TextureDynamics {
    TextureDynamics {
        enabled: true,
        pattern: 0,
        ..TextureDynamics::default()
    }
}

#[test]
fn texture_off_has_no_tile() {
    assert!(TextureDynamics::default().tile().is_none());
    assert!(checker().tile().is_some());
}

/// The checkerboard (90 / 215) pushed to exactly 0 and 1.
pub(crate) fn binary_checker() -> TextureDynamics {
    TextureDynamics {
        contrast: 150,
        brightness: -50,
        ..checker()
    }
}

#[test]
fn depth_zero_is_a_no_op_and_full_depth_empties_the_low_points() {
    let tile = binary_checker().tile().unwrap();
    let (mut low, mut high) = (None, None);
    for x in 0..64 {
        match tile.height_at(x, 0) {
            h if h <= 0.01 => low = Some(x),
            h if h >= 0.99 => high = Some(x),
            _ => {}
        }
    }
    let (low, high) = (low.expect("a dark cell"), high.expect("a light cell"));
    assert_eq!(tile.apply(0.8, low, 0, 0.0), 0.8);
    assert_eq!(tile.apply(0.8, low, 0, 1.0), 0.0);
    assert_eq!(tile.apply(0.8, high, 0, 1.0), 0.8);
    let half = tile.apply(0.8, low, 0, 0.5);
    assert!((half - 0.4).abs() < 1e-6, "{half}");
}

#[test]
fn invert_scale_and_brightness_reshape_the_heights() {
    let plain = checker().tile().unwrap();
    let inverted = TextureDynamics {
        invert: true,
        ..checker()
    }
    .tile()
    .unwrap();
    for x in [0, 20, 40, 63] {
        let sum = plain.height_at(x, 5) + inverted.height_at(x, 5);
        assert!((sum - 1.0).abs() < 1e-6);
    }
    let doubled = TextureDynamics {
        scale: 200,
        ..checker()
    }
    .tile()
    .unwrap();
    assert_eq!(doubled.height_at(70, 9), plain.height_at(35, 4));
    let bright = TextureDynamics {
        brightness: 150,
        ..checker()
    }
    .tile()
    .unwrap();
    assert!((0..64).all(|x| bright.height_at(x, 0) >= plain.height_at(x, 0)));
    let flat = TextureDynamics {
        contrast: -100,
        ..checker()
    }
    .tile()
    .unwrap();
    assert!((0..64).all(|x| (flat.height_at(x, 0) - 0.5).abs() < 1e-6));
}

#[test]
fn the_tile_repeats_in_both_directions() {
    let tile = checker().tile().unwrap();
    assert_eq!(tile.height_at(-1, -1), tile.height_at(63, 63));
    assert_eq!(tile.height_at(64, 128), tile.height_at(0, 0));
}

#[test]
fn each_tip_depth_varies_between_minimum_and_depth() {
    let fixed = TextureDynamics {
        depth: 80,
        depth_jitter: 100,
        ..checker()
    };
    let mut rng = 7;
    assert_eq!(fixed.dab_depth(DynamicsInput::default(), 0, &mut rng), 0.8);
    assert_eq!(rng, 7, "a fixed depth draws nothing");

    let each = TextureDynamics {
        each_tip: true,
        min_depth: 30,
        ..fixed
    };
    let depths: Vec<f32> = (0..32)
        .map(|dab| each.dab_depth(DynamicsInput::default(), dab, &mut rng))
        .collect();
    assert!(depths.iter().all(|d| (0.3..=0.8).contains(d)), "{depths:?}");
    assert!(depths.iter().any(|&d| d < 0.75), "jitter lowers some dabs");

    let pressured = TextureDynamics {
        depth_jitter: 0,
        depth_control: Control::PenPressure,
        ..each
    };
    let soft = pressured.dab_depth(DynamicsInput::from_pressure(0.0), 0, &mut rng);
    let firm = pressured.dab_depth(DynamicsInput::from_pressure(1.0), 0, &mut rng);
    assert!((soft - 0.3).abs() < 1e-6 && (firm - 0.8).abs() < 1e-6);
}

#[test]
fn sanitize_clamps_every_field() {
    let t = TextureDynamics {
        pattern: 200,
        scale: 0,
        depth: 250,
        brightness: -400,
        contrast: 400,
        ..checker()
    }
    .sanitized();
    assert_eq!(t.pattern as usize, crate::pattern::PATTERN_NAMES.len() - 1);
    assert_eq!(
        (t.scale, t.depth, t.brightness, t.contrast),
        (1, 100, -150, 150)
    );
    let d = DualBrushDynamics {
        diameter: 0,
        spacing: 0,
        count: 40,
        scatter: 5000,
        ..DualBrushDynamics::default()
    }
    .sanitized();
    assert_eq!(
        (d.diameter, d.spacing, d.count, d.scatter),
        (1, 1, 16, 1000)
    );
}

fn dual(on: bool) -> DualBrushDynamics {
    DualBrushDynamics {
        enabled: on,
        diameter: 6,
        spacing: 200,
        ..DualBrushDynamics::default()
    }
}

#[test]
fn the_trail_stamps_at_its_own_spacing_and_keeps_two_samples() {
    assert!(DualTrail::new(&dual(false)).is_none());
    let mut trail = DualTrail::new(&dual(true)).unwrap();
    trail.begin_step();
    trail.feed(0.0, 0.0, 0.0);
    trail.begin_step();
    trail.feed(36.0, 0.0, 0.0);
    // 12 px apart (200 % of 6 px) from x = 0.
    assert_eq!(trail.prev, vec![(0.0, 0.0)]);
    assert_eq!(trail.cur, vec![(12.0, 0.0), (24.0, 0.0), (36.0, 0.0)]);
    trail.begin_step();
    assert!(trail.cur.is_empty());
    assert_eq!(
        trail.prev.len(),
        3,
        "the oldest sample's stamps are dropped"
    );
}

#[test]
fn hardness_softens_the_secondary_edge() {
    let hard = dual(true).params();
    let soft = DualBrushDynamics {
        hardness: 0,
        ..dual(true)
    }
    .params();
    assert_eq!(hard.coverage(2.0, 0.0), 1.0);
    assert!(soft.coverage(2.0, 0.0) < 1.0);
}

#[test]
fn interning_keeps_one_copy_per_key() {
    const KEY: u64 = 0x1A7E_0001;
    let first = SampledTip::intern(KEY, || SampledTip::new(2, 1, vec![255, 0])).unwrap();
    let again = SampledTip::intern(KEY, || panic!("decoded twice")).unwrap();
    assert!(std::ptr::eq(first, again));
    assert_eq!(first.size(), 2);
    assert!(SampledTip::intern(0x1A7E_0002, || None).is_none());
    assert!(
        SampledTip::intern(0x1A7E_0002, || SampledTip::new(1, 1, vec![9])).is_some(),
        "a failed decode is not remembered"
    );
}

#[test]
fn the_mask_paints_only_inside_a_secondary_stamp() {
    let mut trail = DualTrail::new(&dual(true)).unwrap();
    trail.begin_step();
    trail.feed(10.0, 10.0, 0.0);
    let mask = trail.near(0.0, 0.0, 20.0, 20.0);
    assert_eq!(mask.apply(1.0, 10.5, 10.5), 1.0);
    assert_eq!(mask.apply(1.0, 18.0, 10.0), 0.0);
    assert!(trail.near(40.0, 40.0, 60.0, 60.0).stamps.is_empty());
}

#[test]
fn scatter_spreads_stamps_across_the_path_only_by_default() {
    let mut trail = DualTrail::new(&DualBrushDynamics {
        scatter: 200,
        count: 4,
        ..dual(true)
    })
    .unwrap();
    trail.begin_step();
    trail.feed(0.0, 0.0, 0.0);
    assert_eq!(trail.cur.len(), 4);
    assert!(
        trail.cur.iter().all(|&(x, _)| x.abs() < 1e-4),
        "{:?}",
        trail.cur
    );
    assert!(trail.cur.iter().any(|&(_, y)| y.abs() > 0.5));
}
