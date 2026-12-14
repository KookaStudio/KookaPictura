//! W3C Compositing and Blending Level 1 blend functions, plus the reference-only
//! separable modes. Non-separable modes use the PDF/CSS triplet math.

use crate::nonseparable::{lum, sat, set_lum, set_sat};
use crate::{BitDepth, BlendMode, ColorMode};

impl BlendMode {
    /// Whether CS6 offers this layer mode in a document of `mode` and `depth`.
    ///
    /// The restrictions are conjunctive: Bitmap/Indexed offer Normal only, Lab
    /// excludes eight modes, and a 32-bit document offers the 15-mode HDR
    /// subset. It covers the 27 layer modes only; `PassThrough` is group-only
    /// and is not part of the table.
    pub fn allowed(self, mode: ColorMode, depth: BitDepth) -> bool {
        if matches!(mode, ColorMode::Bitmap | ColorMode::Indexed) {
            return self == BlendMode::Normal;
        }
        let lab_allowed = mode != ColorMode::Lab
            || !matches!(
                self,
                BlendMode::ColorDodge
                    | BlendMode::ColorBurn
                    | BlendMode::Darken
                    | BlendMode::Lighten
                    | BlendMode::Difference
                    | BlendMode::Exclusion
                    | BlendMode::Subtract
                    | BlendMode::Divide
            );
        let hdr_allowed = depth != BitDepth::ThirtyTwo
            || matches!(
                self,
                BlendMode::Normal
                    | BlendMode::Dissolve
                    | BlendMode::Darken
                    | BlendMode::Multiply
                    | BlendMode::Lighten
                    | BlendMode::DarkerColor
                    | BlendMode::LinearDodge
                    | BlendMode::LighterColor
                    | BlendMode::Difference
                    | BlendMode::Subtract
                    | BlendMode::Divide
                    | BlendMode::Hue
                    | BlendMode::Saturation
                    | BlendMode::Color
                    | BlendMode::Luminosity
            );
        lab_allowed && hdr_allowed
    }

    /// Whether the layer's Fill acts inside this mode's blend instead of as
    /// plain coverage. These are the eight modes for which Photoshop documents
    /// that Fill gives a different result from Opacity.
    pub fn fill_inside(self) -> bool {
        matches!(
            self,
            BlendMode::ColorBurn
                | BlendMode::LinearBurn
                | BlendMode::ColorDodge
                | BlendMode::LinearDodge
                | BlendMode::VividLight
                | BlendMode::LinearLight
                | BlendMode::HardMix
                | BlendMode::Difference
        )
    }
}

/// [`blend`] with the layer's `fill` applied inside the blend, for the modes
/// where [`BlendMode::fill_inside`] holds; other modes ignore `fill`.
///
/// Fill pulls the source toward the mode's neutral colour (white for the
/// burns, black for the dodges and Difference, 50 % grey for Vivid and Linear
/// Light) before the blend. Hard Mix softens its threshold into the ramp
/// `(cb - f·(1 - cs)) / (1 - f)`, which is Linear Light's form at f = ½. Fill 0
/// leaves the backdrop unchanged and Fill 1 equals [`blend`].
/// ponytail: Adobe's formulas are unpublished; these are the community
/// reverse-engineered forms, approximate until checked against CS6 renders.
#[inline]
pub fn blend_fill(mode: BlendMode, cb: [f32; 3], cs: [f32; 3], fill: f32) -> [f32; 3] {
    if fill >= 1.0 || !mode.fill_inside() {
        return blend(mode, cb, cs);
    }
    let f = fill.max(0.0);
    if mode == BlendMode::HardMix {
        return [0, 1, 2].map(|i| ((cb[i] - f * (1.0 - cs[i])) / (1.0 - f)).clamp(0.0, 1.0));
    }
    let toward = |c: f32| match mode {
        BlendMode::ColorBurn | BlendMode::LinearBurn => 1.0 - f * (1.0 - c),
        BlendMode::VividLight | BlendMode::LinearLight => 0.5 + f * (c - 0.5),
        _ => f * c,
    };
    blend(mode, cb, cs.map(toward))
}

#[inline]
pub fn blend(mode: BlendMode, cb: [f32; 3], cs: [f32; 3]) -> [f32; 3] {
    match mode {
        BlendMode::Hue => set_lum(set_sat(cs, sat(cb)), lum(cb)),
        BlendMode::Saturation => set_lum(set_sat(cb, sat(cs)), lum(cb)),
        BlendMode::Color => set_lum(cs, lum(cb)),
        BlendMode::Luminosity => set_lum(cb, lum(cs)),
        BlendMode::DarkerColor => {
            if sum(cb) <= sum(cs) {
                cb
            } else {
                cs
            }
        }
        BlendMode::LighterColor => {
            if sum(cb) >= sum(cs) {
                cb
            } else {
                cs
            }
        }
        _ => [
            sep(mode, cb[0], cs[0]),
            sep(mode, cb[1], cs[1]),
            sep(mode, cb[2], cs[2]),
        ],
    }
}

#[inline]
fn sep(mode: BlendMode, cb: f32, cs: f32) -> f32 {
    match mode {
        BlendMode::Normal | BlendMode::Dissolve => cs,
        BlendMode::Darken => cb.min(cs),
        BlendMode::Multiply => cb * cs,
        BlendMode::ColorBurn => color_burn(cb, cs),
        BlendMode::LinearBurn => (cb + cs - 1.0).max(0.0),
        BlendMode::Lighten => cb.max(cs),
        BlendMode::Screen => 1.0 - (1.0 - cb) * (1.0 - cs),
        BlendMode::ColorDodge => color_dodge(cb, cs),
        BlendMode::LinearDodge => (cb + cs).min(1.0),
        BlendMode::Overlay => hard_light(cs, cb),
        BlendMode::SoftLight => soft_light(cb, cs),
        BlendMode::HardLight => hard_light(cb, cs),
        BlendMode::VividLight => vivid_light(cb, cs),
        BlendMode::LinearLight => (cb + 2.0 * cs - 1.0).clamp(0.0, 1.0),
        BlendMode::PinLight => pin_light(cb, cs),
        BlendMode::HardMix => {
            if cb + cs >= 1.0 {
                1.0
            } else {
                0.0
            }
        }
        BlendMode::Difference => (cb - cs).abs(),
        BlendMode::Exclusion => cb + cs - 2.0 * cb * cs,
        BlendMode::Subtract => (cb - cs).max(0.0),
        BlendMode::Divide => {
            if cs == 0.0 {
                1.0
            } else {
                (cb / cs).min(1.0)
            }
        }
        // Non-separable modes never reach the per-channel path.
        _ => cs,
    }
}

fn color_burn(cb: f32, cs: f32) -> f32 {
    if cb >= 1.0 {
        1.0
    } else if cs <= 0.0 {
        0.0
    } else {
        1.0 - ((1.0 - cb) / cs).min(1.0)
    }
}

fn color_dodge(cb: f32, cs: f32) -> f32 {
    if cb <= 0.0 {
        0.0
    } else if cs >= 1.0 {
        1.0
    } else {
        (cb / (1.0 - cs)).min(1.0)
    }
}

fn hard_light(cb: f32, cs: f32) -> f32 {
    if cs <= 0.5 {
        2.0 * cb * cs
    } else {
        1.0 - 2.0 * (1.0 - cb) * (1.0 - cs)
    }
}

fn soft_light(cb: f32, cs: f32) -> f32 {
    if cs <= 0.5 {
        cb - (1.0 - 2.0 * cs) * cb * (1.0 - cb)
    } else {
        cb + (2.0 * cs - 1.0) * (soft_light_d(cb) - cb)
    }
}

fn soft_light_d(x: f32) -> f32 {
    if x <= 0.25 {
        ((16.0 * x - 12.0) * x + 4.0) * x
    } else {
        x.sqrt()
    }
}

fn vivid_light(cb: f32, cs: f32) -> f32 {
    if cs <= 0.5 {
        color_burn(cb, 2.0 * cs)
    } else {
        color_dodge(cb, 2.0 * cs - 1.0)
    }
}

fn pin_light(cb: f32, cs: f32) -> f32 {
    if cs <= 0.5 {
        cb.min(2.0 * cs)
    } else {
        cb.max(2.0 * cs - 1.0)
    }
}

fn sum(c: [f32; 3]) -> f32 {
    c[0] + c[1] + c[2]
}

#[cfg(test)]
mod fill_tests {
    use super::*;

    const INSIDE: [BlendMode; 8] = [
        BlendMode::ColorBurn,
        BlendMode::LinearBurn,
        BlendMode::ColorDodge,
        BlendMode::LinearDodge,
        BlendMode::VividLight,
        BlendMode::LinearLight,
        BlendMode::HardMix,
        BlendMode::Difference,
    ];

    fn samples() -> impl Iterator<Item = ([f32; 3], [f32; 3])> {
        (0..=8).flat_map(|i| {
            (0..=8).map(move |j| {
                let (a, b) = (i as f32 / 8.0, j as f32 / 8.0);
                ([a, b, 1.0 - a], [b, a, 0.5])
            })
        })
    }

    #[test]
    fn the_fill_inside_set_is_the_special_eight() {
        for mode in BlendMode::LAYER_MODES {
            assert_eq!(mode.fill_inside(), INSIDE.contains(&mode), "{mode:?}");
        }
    }

    #[test]
    fn full_fill_equals_the_plain_blend() {
        for mode in BlendMode::LAYER_MODES {
            for (cb, cs) in samples() {
                assert_eq!(
                    blend_fill(mode, cb, cs, 1.0),
                    blend(mode, cb, cs),
                    "{mode:?}"
                );
            }
        }
    }

    #[test]
    fn zero_fill_leaves_the_backdrop() {
        for mode in INSIDE {
            for (cb, cs) in samples() {
                let got = blend_fill(mode, cb, cs, 0.0);
                for i in 0..3 {
                    assert!(
                        (got[i] - cb[i]).abs() < 1e-6,
                        "{mode:?} {cb:?} {cs:?}: {got:?}"
                    );
                }
            }
        }
    }

    #[test]
    fn other_modes_ignore_fill() {
        for mode in BlendMode::LAYER_MODES
            .into_iter()
            .filter(|m| !m.fill_inside())
        {
            for (cb, cs) in samples() {
                assert_eq!(
                    blend_fill(mode, cb, cs, 0.5),
                    blend(mode, cb, cs),
                    "{mode:?}"
                );
            }
        }
    }

    #[test]
    fn half_fill_hard_mix_is_a_smooth_ramp() {
        // At Fill ½ Hard Mix is clamp(2·cb + cs − 1): not only 0 and 1.
        let cs = [0.9, 0.35, 0.35];
        let mut levels = std::collections::BTreeSet::new();
        for step in 0..=255 {
            let a = step as f32 / 255.0;
            let got = blend_fill(BlendMode::HardMix, [a; 3], cs, 0.5);
            for i in 0..3 {
                let want = (2.0 * a + cs[i] - 1.0).clamp(0.0, 1.0);
                assert!(
                    (got[i] - want).abs() < 1e-5,
                    "cb {a} [{i}]: {} vs {want}",
                    got[i]
                );
            }
            levels.insert((got[0] * 255.0).round() as u8);
        }
        assert!(levels.len() > 100, "only {} red levels", levels.len());
    }

    #[test]
    fn fill_pulls_the_source_toward_the_neutral_colour() {
        let (cb, cs, f) = ([0.4; 3], [0.8; 3], 0.5);
        let cases = [
            (BlendMode::LinearDodge, 0.4 + 0.5 * 0.8),
            (BlendMode::LinearBurn, 0.4 - 0.5 * 0.2),
            (BlendMode::ColorDodge, 0.4 / (1.0 - 0.4)),
            (BlendMode::ColorBurn, 1.0 - 0.6 / 0.9),
            (BlendMode::Difference, 0.0),
            (BlendMode::LinearLight, 0.4 + 0.5 * 0.6),
            (BlendMode::VividLight, 0.4 / (1.0 - 0.3)),
        ];
        for (mode, want) in cases {
            let got = blend_fill(mode, cb, cs, f)[0];
            assert!((got - want).abs() < 1e-5, "{mode:?}: {got} vs {want}");
        }
    }
}
