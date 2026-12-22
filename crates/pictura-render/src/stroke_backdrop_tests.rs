//! The stroke backdrop against the plain region composite (#1944).

use pictura_core::{BlendMode, Channel, Document, Layer, PixelBuffer, PsdRect};

use super::*;
use crate::tests::{doc, full, rect, solid};

const W: u32 = 1300;
const H: u32 = 900;

/// A layer over `r` whose channels vary with position; `holes` cuts
/// transparent stripes so effects have edges to draw.
fn varied(name: &str, r: PsdRect, seed: u32, holes: bool) -> Layer {
    let mut layer = solid(name, r, (0, 0, 0), 255, BlendMode::Normal, 255);
    let w = r.width() as u32;
    let n = w * r.height() as u32;
    for (c, channel) in layer.channels_mut().iter_mut().enumerate() {
        let data: Vec<u8> = (0..n)
            .map(|i| {
                let (x, y) = (i % w, i / w);
                if channel.id == -1 {
                    if holes && (x / 90 + y / 70) % 3 == 0 {
                        0
                    } else {
                        (150 + (x + y + seed) % 106) as u8
                    }
                } else {
                    ((x * 7 + y * 13 + seed + c as u32 * 61) % 251) as u8
                }
            })
            .collect();
        *channel = Channel {
            id: channel.id,
            data: data.into(),
        };
    }
    layer
}

/// A varied base, a full-canvas layer with several effects, and a top layer:
/// the reported stack in miniature.
fn styled_stack() -> Document {
    let mut styled = varied("Background copy", full(W, H), 5, true);
    for key in [
        "dropShadow.on",
        "outerGlow.on",
        "innerGlow.on",
        "stroke.on",
        "bevel.on",
    ] {
        crate::set_layer_style_value(&mut styled, key, 1.0);
    }
    let mut top = varied("Layer 1", rect(120, 200, 820, 1180), 41, true);
    top.blend = BlendMode::Multiply;
    doc(
        W,
        H,
        vec![varied("Background", full(W, H), 3, false), styled, top],
    )
}

fn plain(d: &Document, r: PsdRect) -> PixelBuffer {
    crate::composite::composite_rgba_region(
        d,
        r.left as u32,
        r.top as u32,
        r.width() as u32,
        r.height() as u32,
    )
}

fn assert_served(backdrop: &mut StrokeBackdrop, d: &Document, r: PsdRect) {
    let frame = backdrop
        .composite_region(d, 2, r)
        .expect("the backdrop serves");
    let reference = plain(d, r);
    assert_eq!(
        (frame.width, frame.height),
        (reference.width, reference.height)
    );
    assert!(
        frame.data.as_ref() == reference.data.as_ref(),
        "region {r:?} differs from the plain composite"
    );
}

/// Regions inside one block, across a vertical, a horizontal and a corner
/// border, and along the right and bottom edges.
fn regions() -> [PsdRect; 4] {
    [
        rect(40, 60, 140, 200),
        rect(470, 480, 560, 540),
        rect(300, 900, 520, 1300),
        rect(820, 0, 900, 700),
    ]
}

// [sb_exact]
#[test]
fn backdrop_regions_match_the_plain_composite() {
    let d = styled_stack();
    let mut backdrop = StrokeBackdrop::default();
    for r in regions() {
        assert_served(&mut backdrop, &d, r);
    }
    assert!(backdrop.block_builds() > 0);
}

// [sb_reuse]
#[test]
fn an_edit_above_reuses_the_blocks() {
    let mut d = styled_stack();
    let mut backdrop = StrokeBackdrop::default();
    let r = rect(470, 480, 560, 540);
    assert_served(&mut backdrop, &d, r);
    let (builds, hits) = (backdrop.block_builds(), backdrop.block_hits());
    let n = d.layers[2].channels()[0].data.len();
    d.layers[2].channels_mut()[0].data = vec![200u8; n].into();
    d.layers[2].opacity = 180;
    assert_served(&mut backdrop, &d, r);
    assert_eq!(backdrop.block_builds(), builds, "no block is rebuilt");
    assert!(backdrop.block_hits() > hits, "the blocks are reused");
}

// [sb_invalidate]
#[test]
fn an_edit_below_rebuilds_the_blocks() {
    let mut d = styled_stack();
    let mut backdrop = StrokeBackdrop::default();
    let r = rect(470, 480, 560, 540);
    assert_served(&mut backdrop, &d, r);
    let builds = backdrop.block_builds();
    let n = d.layers[0].channels()[1].data.len();
    d.layers[0].channels_mut()[1].data = vec![17u8; n].into();
    assert_served(&mut backdrop, &d, r);
    assert!(backdrop.block_builds() > builds, "the blocks are rebuilt");

    let builds = backdrop.block_builds();
    crate::set_layer_style_value(d.layers[1].as_mut(), "dropShadow.on", 0.0);
    assert_served(&mut backdrop, &d, r);
    assert!(
        backdrop.block_builds() > builds,
        "an effect toggle below rebuilds"
    );
}

// [sb_decline]
#[test]
fn unsupported_requests_decline() {
    let mut d = styled_stack();
    let r = rect(40, 60, 140, 200);
    let mut backdrop = StrokeBackdrop::default();
    assert!(
        backdrop.composite_region(&d, 0, r).is_none(),
        "bottom layer"
    );
    assert!(
        backdrop.composite_region(&d, 2, full(W, H)).is_none(),
        "whole document"
    );
    assert!(
        backdrop
            .composite_region(&d, 2, rect(-10, 60, 140, 200))
            .is_none(),
        "outside the document"
    );
    let mut small = StrokeBackdrop::with_budget(1024);
    assert!(small.composite_region(&d, 2, r).is_none(), "over budget");
    assert_eq!(small.resident_bytes(), 0);
    d.layers[2].clipping = true;
    assert!(
        backdrop.composite_region(&d, 2, r).is_none(),
        "clipped layer"
    );
}

#[test]
fn a_lower_budget_evicts_old_blocks() {
    let d = styled_stack();
    let mut backdrop = StrokeBackdrop::default();
    assert_served(&mut backdrop, &d, rect(40, 60, 140, 200));
    assert_served(&mut backdrop, &d, rect(600, 600, 700, 700));
    let block = (BACKDROP_BLOCK * BACKDROP_BLOCK) as usize * std::mem::size_of::<Px>();
    backdrop.set_budget(block);
    assert!(backdrop.resident_bytes() <= block);
    assert_served(&mut backdrop, &d, rect(40, 60, 140, 200));
}
