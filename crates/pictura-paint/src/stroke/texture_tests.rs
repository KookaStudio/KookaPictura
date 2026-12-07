//! Whole strokes through the Texture, Dual Brush, Noise, and Smoothing sets.

use super::*;
use crate::dynamics::{DualBrushDynamics, Dynamics, TextureDynamics};
use crate::spacing::SpacingMode;
use pictura_core::{Channel, LayerStack};

const W: u32 = 128;

fn doc() -> Document {
    let mut doc = Document::new(W, W, ColorMode::Rgb, BitDepth::Eight);
    let n = (W * W) as usize;
    let _ = doc.layers.push(pictura_core::Layer::from_parts(
        pictura_core::LayerParts {
            rect: PsdRect {
                top: 0,
                left: 0,
                bottom: W as i32,
                right: W as i32,
            },
            channels: [0, 1, 2, -1]
                .map(|id| Channel {
                    id,
                    data: vec![0; n].into(),
                })
                .into(),
            children: LayerStack::default(),
            ..Default::default()
        },
        pictura_core::LayerContent::Pixel,
    ));
    doc
}

fn hard(diameter: u32) -> StrokeConfig {
    StrokeConfig {
        diameter,
        hardness: 100,
        spacing: SpacingMode::Fixed(10),
        ..StrokeConfig::default()
    }
}

fn at(x: f32, y: f32) -> StrokeSample {
    StrokeSample {
        x,
        y,
        pressure: 1.0,
    }
}

/// The alpha plane after one stroke through `points`.
fn stroke(cfg: StrokeConfig, points: &[(f32, f32)]) -> Vec<u8> {
    let mut doc = doc();
    let samples: Vec<_> = points.iter().map(|&(x, y)| at(x, y)).collect();
    paint_stroke(&mut doc, "0", &cfg, &samples);
    channel_data(&doc.layers[0], -1).expect("alpha").to_vec()
}

fn alpha(plane: &[u8], x: usize, y: usize) -> u8 {
    plane[y * W as usize + x]
}

/// The checkerboard at exactly 0 (dark cells: x < 32 xor y < 32 in each
/// 64-px tile) and 1.
fn binary_checker() -> TextureDynamics {
    TextureDynamics {
        enabled: true,
        pattern: 0,
        contrast: 150,
        brightness: -50,
        ..TextureDynamics::default()
    }
}

fn textured(texture: TextureDynamics) -> StrokeConfig {
    StrokeConfig {
        dynamics: Dynamics {
            texture,
            ..Dynamics::default()
        },
        ..hard(40)
    }
}

const ROW: [(f32, f32); 2] = [(8.0, 48.0), (120.0, 48.0)];

#[test]
fn a_set_that_is_off_paints_as_before() {
    let plain = stroke(hard(40), &ROW);
    let off = StrokeConfig {
        dynamics: Dynamics {
            texture: TextureDynamics {
                enabled: false,
                ..binary_checker()
            },
            dual: DualBrushDynamics {
                diameter: 3,
                ..DualBrushDynamics::default()
            },
            ..Dynamics::default()
        },
        ..hard(40)
    };
    assert!(Dynamics::default().is_default());
    assert!(
        !off.dynamics.is_default(),
        "stored values still leave the GPU path"
    );
    assert_eq!(stroke(off, &ROW), plain);
}

#[test]
fn full_depth_leaves_the_patterns_low_points_unpainted() {
    let painted = stroke(textured(binary_checker()), &ROW);
    assert_eq!(alpha(&painted, 16, 48), 0, "dark cell");
    assert_eq!(alpha(&painted, 48, 48), 255, "light cell");
    assert_eq!(alpha(&painted, 80, 48), 0, "the tile repeats");
}

#[test]
fn zero_depth_is_the_untextured_stroke() {
    let shallow = textured(TextureDynamics {
        depth: 0,
        ..binary_checker()
    });
    assert_eq!(stroke(shallow, &ROW), stroke(hard(40), &ROW));
}

#[test]
fn texture_each_tip_varies_the_depth_per_dab() {
    let fixed = binary_checker();
    let each = TextureDynamics {
        each_tip: true,
        depth_jitter: 100,
        ..fixed
    };
    let no_jitter = TextureDynamics {
        each_tip: true,
        ..fixed
    };
    assert_eq!(alpha(&stroke(textured(fixed), &ROW), 16, 48), 0);
    assert_eq!(alpha(&stroke(textured(no_jitter), &ROW), 16, 48), 0);
    assert!(
        alpha(&stroke(textured(each), &ROW), 16, 48) > 0,
        "shallower dabs reach the low points"
    );
}

fn dual(cfg: StrokeConfig) -> StrokeConfig {
    StrokeConfig {
        dynamics: Dynamics {
            dual: DualBrushDynamics {
                enabled: true,
                diameter: 6,
                spacing: 400,
                ..DualBrushDynamics::default()
            },
            ..Dynamics::default()
        },
        ..cfg
    }
}

#[test]
fn dual_brush_paints_only_the_intersection() {
    let path = [(10.0, 32.0), (110.0, 32.0)];
    let plain = stroke(hard(20), &path);
    let both = stroke(dual(hard(20)), &path);
    assert!(
        both.iter().zip(&plain).all(|(&d, &p)| d == 0 || p > 0),
        "a subset"
    );
    // Secondary stamps every 24 px from x = 10.
    assert!(alpha(&both, 10, 32) > 0);
    assert!(alpha(&both, 34, 32) > 0);
    assert_eq!(alpha(&both, 22, 32), 0, "between stamps");
    assert!(alpha(&plain, 22, 32) > 0);
}

/// A 16 px sampled secondary tip covering only its left half, stamped every
/// 64 px from x = 10, interned under `key`.
fn half_tip_dual(key: u64, flip: bool) -> StrokeConfig {
    let tip = SampledTip::intern(key, || {
        let coverage = (0..16 * 16)
            .map(|i| if i % 16 < 8 { 255 } else { 0 })
            .collect();
        SampledTip::new(16, 16, coverage)
    });
    StrokeConfig {
        dynamics: Dynamics {
            dual: DualBrushDynamics {
                enabled: true,
                diameter: 16,
                spacing: 400,
                flip,
                sampled: tip,
                ..DualBrushDynamics::default()
            },
            ..Dynamics::default()
        },
        ..hard(40)
    }
}

#[test]
fn a_sampled_secondary_tip_shapes_the_stamps() {
    let both = stroke(
        half_tip_dual(0x5A3D_0001, false),
        &[(10.0, 32.0), (110.0, 32.0)],
    );
    assert!(alpha(&both, 70, 32) > 0, "left of the stamp at x = 74");
    assert_eq!(alpha(&both, 78, 32), 0, "right of it");
}

#[test]
fn flip_mirrors_a_sampled_secondary_tip() {
    let both = stroke(
        half_tip_dual(0x5A3D_0002, true),
        &[(10.0, 32.0), (110.0, 32.0)],
    );
    assert_eq!(alpha(&both, 70, 32), 0, "left of the stamp at x = 74");
    assert!(alpha(&both, 78, 32) > 0, "right of it");
}

#[test]
fn flip_leaves_a_round_secondary_tip_unchanged() {
    let path = [(10.0, 32.0), (110.0, 32.0)];
    let plain = dual(hard(20));
    let mut flipped = plain;
    flipped.dynamics.dual.flip = true;
    assert_eq!(stroke(flipped, &path), stroke(plain, &path));
}

#[test]
fn dual_brush_leaves_the_primary_jitter_alone() {
    let jittered = StrokeConfig {
        size_jitter: 60,
        ..hard(20)
    };
    let path = [(10.0, 32.0), (110.0, 32.0)];
    let plain = stroke(jittered, &path);
    let both = stroke(dual(jittered), &path);
    assert!(both.iter().zip(&plain).all(|(&d, &p)| d == 0 || p > 0));
}

#[test]
fn noise_roughens_the_soft_edge_only() {
    let soft = StrokeConfig {
        hardness: 0,
        ..hard(40)
    };
    let plain = stroke(soft, &ROW);
    let noisy = stroke(
        StrokeConfig {
            noise: true,
            ..soft
        },
        &ROW,
    );
    assert_ne!(plain, noisy);
    for (&p, &n) in plain.iter().zip(&noisy) {
        if p == 0 || p == 255 {
            assert_eq!(p, n);
        }
    }
}

#[test]
fn smoothing_rounds_the_corner_between_samples() {
    let corner = [(20.0, 20.0), (80.0, 20.0), (80.0, 100.0)];
    let sharp = stroke(hard(6), &corner);
    let smooth = stroke(
        StrokeConfig {
            smoothing: true,
            ..hard(6)
        },
        &corner,
    );
    assert_ne!(sharp, smooth);
    // The curve bows past the corner's outer edge (x = 83) to about x = 87.
    let past = |plane: &[u8]| (86..W as usize).any(|x| alpha(plane, x, 40) > 0);
    assert!(!past(&sharp));
    assert!(past(&smooth));
    let line = [(10.0, 64.0), (60.0, 64.0), (118.0, 64.0)];
    let straight = stroke(
        StrokeConfig {
            smoothing: true,
            ..hard(6)
        },
        &line,
    );
    assert!(
        (0..W as usize).all(|x| alpha(&straight, x, 70) == 0),
        "collinear stays straight"
    );
}
