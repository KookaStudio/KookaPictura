//! Reduced tiles filled from solid blocks against the same tiles read from
//! the display source (#1610).

use super::super::display_region;
use super::*;
use pictura_core::{BitDepth, BlendMode, Channel, ColorMode, LayerStack, Plane};
use std::sync::Arc;

/// Three levels deep (1100 → 550 → 275), five tile columns.
const W: u32 = 1100;
const H: u32 = 600;

fn rect(left: i32, top: i32, right: i32, bottom: i32) -> PsdRect {
    PsdRect {
        top,
        left,
        bottom,
        right,
    }
}

/// A one-colour plane with a dense patch of noise over `patch`.
fn patched(value: u8, patch: PsdRect) -> Plane<u8> {
    let mut plane = Plane::filled(W as usize, H as usize, 1, value);
    let xs = patch.left as usize..patch.right as usize;
    let ys = patch.top as usize..patch.bottom as usize;
    let pw = xs.len();
    let samples: Vec<u8> = (0..pw * ys.len())
        .map(|i| ((i % pw) * 7 + (i / pw) * 13 + 1) as u8)
        .collect();
    plane.write_rect_from(xs, ys, pw, &samples);
    plane.settle();
    plane
}

/// A layerless document whose stored composite is white but for a patch.
fn stored() -> Document {
    let mut data = Plane::filled(W as usize, H as usize, 3, 255u8);
    let samples = vec![9u8; 100 * 50];
    data.write_rect_from(600..700, 300..350, 100, &samples);
    data.settle();
    let mut doc = Document::with_uniform_composite(W, H, ColorMode::Rgb, BitDepth::Eight, 255);
    doc.composite
        .replace_data(data)
        .expect("a composite of its size");
    doc
}

/// A one-colour Background under a layer painted over one patch.
fn layered() -> Document {
    let whole = rect(0, 0, W as i32, H as i32);
    let base = (0..3)
        .map(|id| Channel {
            id,
            data: Plane::filled(W as usize, H as usize, 1, 40 + 50 * id as u8),
        })
        .collect();
    let patch = rect(300, 100, 420, 180);
    let mut stroke: Vec<Channel> = (0..3)
        .map(|id| Channel {
            id,
            data: patched(0, patch),
        })
        .collect();
    stroke.push(Channel {
        id: -1,
        data: patched(0, patch),
    });
    let layer = |channels, blend| {
        pictura_codec::layer_from_parts(pictura_core::LayerParts {
            name: "layer".into(),
            rect: whole,
            blend,
            opacity: 255,
            fill: 255,
            visible: true,
            channels,
            ..Default::default()
        })
    };
    let mut doc = Document::new(W, H, ColorMode::Rgb, BitDepth::Eight);
    doc.layers = LayerStack::from_layers(vec![
        layer(base, BlendMode::Normal),
        layer(stroke, BlendMode::Multiply),
    ]);
    doc
}

fn sorted(mut built: Vec<(TileKey, Arc<[u8]>)>) -> Vec<(TileKey, Arc<[u8]>)> {
    built.sort_by_key(|(key, _)| (key.level, key.ty, key.tx));
    built
}

/// Every reduced tile of `doc`, built with the solid probe and read from
/// `display_region` alone.
fn assert_reduced_tiles_match(doc: &Document) {
    let cache = TilePyramid::new(W, H, u64::MAX);
    for level in 1..cache.level_count() {
        let (lw, lh) = cache.level_size(level);
        let keys = cache.keys_in(
            TileSource::Composite,
            level,
            rect(0, 0, lw as i32, lh as i32),
        );
        let mut probed = TilePyramid::new(W, H, u64::MAX);
        let mut plain = TilePyramid::new(W, H, u64::MAX);
        let level0 = |r: PsdRect| display_region(doc, r, false);
        let with = build_keys(
            doc,
            None,
            false,
            None,
            None,
            false,
            &mut probed,
            &keys,
            None,
        );
        let without = pictura_render::build_keys(&mut plain, &keys, &level0);
        assert_eq!(sorted(with), sorted(without), "level {level}");
    }
}

#[test]
fn reduced_tiles_from_solid_blocks_match_the_display_source() {
    for doc in [stored(), layered()] {
        assert_reduced_tiles_match(&doc);
    }
}

#[test]
fn a_solid_block_reads_as_the_display_shows_it() {
    let doc = stored();
    let probe = DisplaySolid::new(&doc, false).expect("a stored composite");
    assert_eq!(
        probe.solid(&doc, rect(0, 0, 256, 256)),
        Some([255, 255, 255, 255])
    );
    assert_eq!(probe.solid(&doc, rect(512, 256, 768, 512)), None);
    let doc = layered();
    let probe = DisplaySolid::new(&doc, false).expect("8-bit RGB layers");
    assert_eq!(
        probe.solid(&doc, rect(512, 0, 768, 256)),
        Some([40, 90, 140, 255])
    );
    assert_eq!(probe.solid(&doc, rect(256, 0, 512, 256)), None);
}

#[test]
fn a_coarsest_key_expands_to_its_children() {
    let cache = TilePyramid::new(W, H, u64::MAX);
    let coarsest = cache.level_count() - 1;
    let (lw, lh) = cache.level_size(coarsest);
    let keys = cache.keys_in(
        TileSource::Composite,
        coarsest,
        rect(0, 0, lw as i32, lh as i32),
    );
    let mut expanded = keys.clone();
    expand_coarsest_keys(&cache, &mut expanded);
    assert!(expanded
        .iter()
        .any(|key| key.level as usize == coarsest - 1));
    assert_eq!(
        expanded
            .iter()
            .filter(|key| key.level as usize == coarsest)
            .count(),
        keys.len()
    );
}
