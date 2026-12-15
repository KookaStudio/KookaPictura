//! Fill acts inside the blend for the eight special modes (#1835): a
//! composited layer follows `blend_fill`, Fill 0 hides it, and over a
//! transparent backdrop its coverage still scales by Fill.

use super::*;
use pictura_core::blend::blend_fill;

const SPECIAL: [BlendMode; 8] = [
    BlendMode::ColorBurn,
    BlendMode::LinearBurn,
    BlendMode::ColorDodge,
    BlendMode::LinearDodge,
    BlendMode::VividLight,
    BlendMode::LinearLight,
    BlendMode::HardMix,
    BlendMode::Difference,
];
const TOP: (u8, u8, u8) = (230, 90, 90);
const W: u32 = 256;

/// A 256×1 grey ramp under a solid `TOP` layer in `mode` at `fill`.
fn ramp_doc(mode: BlendMode, fill: u8) -> Document {
    let rgba: Vec<u8> = (0..W)
        .flat_map(|x| [x as u8, x as u8, x as u8, 255])
        .collect();
    let mut d = Document::from_rgba("Background", W, 1, &rgba);
    let mut top = solid("Fill", rect(0, 0, 1, W as i32), TOP, 255, mode, 255);
    top.fill = fill;
    let _ = d.layers.push(top);
    d
}

fn unit(v: u8) -> f32 {
    v as f32 / 255.0
}

#[test]
fn special_modes_follow_blend_fill() {
    let cs = [unit(TOP.0), unit(TOP.1), unit(TOP.2)];
    for mode in SPECIAL {
        let out = composite_rgba(&ramp_doc(mode, 128));
        let f = unit(128);
        for x in 0..W {
            let a = unit(x as u8);
            let want = blend_fill(mode, [a; 3], cs, f);
            let got = rgb(&out, x, 0);
            for i in 0..3 {
                let w = (want[i] * 255.0).round() as i32;
                assert!(
                    (got[i] as i32 - w).abs() <= 1,
                    "{mode:?} x {x} [{i}]: got {} want {w}",
                    got[i]
                );
            }
        }
    }
}

#[test]
fn half_fill_hard_mix_is_smooth() {
    let out = composite_rgba(&ramp_doc(BlendMode::HardMix, 128));
    let reds: std::collections::BTreeSet<u8> = (0..W).map(|x| rgb(&out, x, 0)[0]).collect();
    assert!(reds.len() > 100, "only {} red levels: {reds:?}", reds.len());
}

#[test]
fn fill_differs_from_opacity_for_special_modes() {
    for mode in SPECIAL {
        let by_fill = composite_rgba(&ramp_doc(mode, 128));
        let mut d = ramp_doc(mode, 255);
        d.layers[1].opacity = 128;
        let by_opacity = composite_rgba(&d);
        assert_ne!(by_fill.data, by_opacity.data, "{mode:?}");
    }
}

#[test]
fn fill_equals_opacity_for_other_modes() {
    for mode in [BlendMode::Multiply, BlendMode::Screen, BlendMode::Overlay] {
        let by_fill = composite_rgba(&ramp_doc(mode, 128));
        let mut d = ramp_doc(mode, 255);
        d.layers[1].opacity = 128;
        assert_eq!(by_fill.data, composite_rgba(&d).data, "{mode:?}");
    }
}

#[test]
fn zero_fill_hides_a_special_layer() {
    let base = composite_rgba(&ramp_doc(BlendMode::Normal, 0));
    for mode in SPECIAL {
        assert_eq!(
            composite_rgba(&ramp_doc(mode, 0)).data,
            base.data,
            "{mode:?}"
        );
    }
}

#[test]
fn fill_scales_coverage_over_transparency() {
    for mode in SPECIAL {
        let mut top = solid("Fill", rect(0, 0, 2, 2), TOP, 255, mode, 255);
        top.fill = 128;
        let out = composite_rgba(&doc(2, 2, vec![top]));
        let p = px(&out, 0, 0);
        assert!((127..=129).contains(&p[3]), "{mode:?} alpha {}", p[3]);
        assert_eq!([p[0], p[1], p[2]], [TOP.0, TOP.1, TOP.2], "{mode:?}");
    }
}
