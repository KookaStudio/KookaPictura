//! Bounded concurrent effect builds: the lane count, and serial-vs-parallel
//! equivalence (#1944).

use super::{lanes, FORCE_LANES};
use crate::layer_effects::planes::{EffectColor, EffectPass};
use crate::layer_source::LayerPasses;
use crate::tests::{doc, full, rect, solid};
use pictura_core::{BlendMode, Document};

const MIB: u64 = 1024 * 1024;

#[test]
fn lanes_follow_the_room() {
    assert_eq!(lanes(10, 100 * MIB, None), 10, "no limit runs every task");
    assert_eq!(lanes(10, 100 * MIB, Some(350 * MIB)), 3);
    assert_eq!(lanes(10, 100 * MIB, Some(50 * MIB)), 1, "never below one");
    assert_eq!(lanes(4, MIB, Some(u64::MAX)), 4, "never above the tasks");
    assert_eq!(lanes(3, 0, Some(0)), 3, "an empty extent holds nothing");
}

fn styled_doc() -> Document {
    let mut layer = solid(
        "Styled",
        rect(40, 30, 90, 100),
        (200, 40, 20),
        255,
        BlendMode::Normal,
        255,
    );
    for key in [
        "dropShadow.on",
        "outerGlow.on",
        "innerShadow.on",
        "innerGlow.on",
        "stroke.on",
        "satin.on",
        "bevel.on",
        "colorOverlay.on",
        "gradientOverlay.on",
        "patternOverlay.on",
    ] {
        crate::set_layer_style_value(&mut layer, key, 1.0);
    }
    let backdrop = solid(
        "Backdrop",
        full(140, 120),
        (255, 255, 255),
        255,
        BlendMode::Normal,
        255,
    );
    doc(140, 120, vec![backdrop, layer])
}

/// Every byte of a pass: its rect, mode, colour, and the bits of its alpha.
fn pass_bytes(pass: &EffectPass) -> Vec<u8> {
    let mut out = format!("{:?} {:?}", pass.rect, pass.mode).into_bytes();
    match &pass.color {
        EffectColor::Constant(c) => c.iter().for_each(|v| out.extend(v.to_bits().to_le_bytes())),
        EffectColor::PerPixel(buffer) => out.extend_from_slice(&buffer.data),
    }
    pass.alpha
        .iter()
        .for_each(|v| out.extend(v.to_bits().to_le_bytes()));
    out
}

fn groups(passes: &LayerPasses) -> [Vec<Vec<u8>>; 3] {
    [&passes.below, &passes.fold, &passes.above].map(|g| g.iter().map(pass_bytes).collect())
}

fn build_in_lanes(d: &Document, lanes: usize) -> LayerPasses {
    let layer = &d.layers[1];
    let effects = crate::layer_source::decoded_effects(layer);
    FORCE_LANES.set(Some(lanes));
    let passes = crate::layer_effects::build_layer_passes(layer, d, &effects, None, None);
    FORCE_LANES.set(None);
    passes
}

// [le_parallel_effects]
#[test]
fn parallel_effect_builds_match_the_serial_build() {
    let d = styled_doc();
    let serial = groups(&build_in_lanes(&d, 1));
    assert!(
        serial.iter().map(Vec::len).sum::<usize>() >= 10,
        "every effect built a pass"
    );
    for lanes in [2, 3, 10] {
        assert_eq!(
            groups(&build_in_lanes(&d, lanes)),
            serial,
            "{lanes} lanes differ from the serial build"
        );
    }
}
