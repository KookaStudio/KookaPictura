//! A moved layer replays its effect passes translated (#1956).

use std::collections::HashSet;

use pictura_core::{Document, Layer, PsdRect};

use super::blocks::{built, style, varied, whole_reference, BLOCKS, WHOLE};
use super::probe::{count, Event, Guard};
use crate::layer_source::{cache_test_guard, decoded_effects, TestBudget, PASS_BLOCK};
use crate::tests::{doc, full, rect};

/// Set a style value, accepting a key already at `value`.
fn set(layer: &mut Layer, key: &str, value: f64) {
    if !crate::set_layer_style_value(layer, key, value) {
        assert_eq!(crate::layer_style_value(layer, key), Some(value), "{key}");
    }
}

const EDGE_AND_OVERLAY: &[&str] = &[
    "dropShadow.on",
    "outerGlow.on",
    "innerShadow.on",
    "innerGlow.on",
    "satin.on",
    "colorOverlay.on",
    "gradientOverlay.on",
    "stroke.on",
    "bevel.on",
];

/// A 640×480 document: a varied base and a tiled 200×150 layer at (180, 140)
/// carrying `keys`.
fn moving_document(keys: &[&str]) -> Document {
    let mut layer = varied("moving", rect(140, 180, 290, 380), 11, true);
    style(&mut layer, keys);
    doc(
        640,
        480,
        vec![varied("base", full(640, 480), 3, false), layer],
    )
}

fn translate(d: &mut Document, dx: i32, dy: i32) {
    assert!(crate::translate_layer_path(d, "1", dx, dy), "moved");
}

/// Composite `d` with the cache as it is: the pass builds the moving layer
/// started, and whether the output equals a fresh composite. The reference
/// purges the cache, so `d` is composited once more to leave its passes
/// resident at its current origin for the next move.
fn composite_after_move(d: &Document) -> (usize, bool) {
    let guard = Guard::new(d, vec![]);
    let out = crate::composite_rgba(d);
    let builds = count(&guard.probe.snapshot(), &d.layers[1], |e| {
        matches!(e, Event::BuildStart(_))
    });
    drop(guard);
    let fresh = whole_reference(d);
    let _ = crate::composite_rgba(d);
    (builds, out.data.as_ref() == fresh.data.as_ref())
}

fn invariant(layer: &Layer) -> bool {
    crate::layer_effects::translation_invariant(layer, &decoded_effects(layer))
}

// [mlp_whole]
#[test]
fn moved_layer_reuses_its_passes() {
    let _cache = cache_test_guard();
    let mut d = moving_document(EDGE_AND_OVERLAY);
    set(&mut d.layers[1], "bevel.textureOn", 1.0);
    set(&mut d.layers[1], "bevel.textureLink", 1.0);
    assert!(
        decoded_effects(&d.layers[1])
            .bevel
            .as_ref()
            .and_then(|bevel| bevel.texture)
            .is_some_and(|texture| texture.linked),
        "the bevel carries a linked texture"
    );
    assert!(invariant(&d.layers[1]), "the layer's passes move with it");
    let _budget = TestBudget::new(WHOLE);
    crate::purge_source_cache();
    let _ = crate::composite_rgba(&d);
    for (dx, dy) in [(37, -11), (-60, 45), (23, -34)] {
        translate(&mut d, dx, dy);
        let (builds, exact) = composite_after_move(&d);
        assert_eq!(builds, 0, "a move by ({dx}, {dy}) rebuilt the passes");
        assert!(exact, "a move by ({dx}, {dy}) differs from a fresh build");
    }
}

// [mlp_edge]
#[test]
fn a_move_to_the_canvas_edge_rebuilds() {
    let _cache = cache_test_guard();
    let mut d = moving_document(EDGE_AND_OVERLAY);
    let _budget = TestBudget::new(WHOLE);
    crate::purge_source_cache();
    let _ = crate::composite_rgba(&d);
    translate(&mut d, -175, 0);
    let (builds, exact) = composite_after_move(&d);
    assert!(builds > 0, "a move to the edge rebuilds its passes");
    assert!(exact, "the move to the edge differs from a fresh build");
    translate(&mut d, 175, 20);
    let (_, exact) = composite_after_move(&d);
    assert!(exact, "the move back inside differs from a fresh build");
}

/// A name, the effects to turn on, and the values that anchor one of them.
type Variant = (
    &'static str,
    &'static [&'static str],
    &'static [(&'static str, f64)],
);

// [mlp_anchored]
#[test]
fn document_anchored_effects_rebuild_after_a_move() {
    let _cache = cache_test_guard();
    let variants: [Variant; 3] = [
        (
            "unaligned gradient",
            &["gradientOverlay.on"],
            &[("gradientOverlay.align", 0.0)],
        ),
        (
            "unlinked texture",
            &["bevel.on"],
            &[("bevel.textureOn", 1.0), ("bevel.textureLink", 0.0)],
        ),
        (
            "shadow noise",
            &["dropShadow.on"],
            &[("dropShadow.noise", 40.0)],
        ),
    ];
    for (name, keys, values) in variants {
        let mut d = moving_document(keys);
        for &(key, value) in values {
            set(&mut d.layers[1], key, value);
        }
        assert!(!invariant(&d.layers[1]), "{name}: reads document position");
        let _budget = TestBudget::new(WHOLE);
        crate::purge_source_cache();
        let _ = crate::composite_rgba(&d);
        translate(&mut d, 23, 17);
        let (builds, exact) = composite_after_move(&d);
        assert!(builds > 0, "{name}: the move rebuilds its passes");
        assert!(exact, "{name}: the move differs from a fresh build");
    }
}

// [mlp_vector_mask]
#[test]
fn a_vector_masked_layer_rebuilds_after_a_move() {
    let _cache = cache_test_guard();
    let p = |x: i32, y: i32| [x * 256, y * 256];
    let variants: [&[&str]; 2] = [&["dropShadow.on", "stroke.on"], &["colorOverlay.on"]];
    for keys in variants {
        let mut d = moving_document(keys);
        d.layers[1].vector_mask = Some(pictura_core::VectorMask {
            subpaths: vec![pictura_core::VectorSubpath {
                closed: true,
                points: vec![p(0, 0), p(280, 0), p(280, 480), p(0, 480)],
                ..Default::default()
            }],
            ..Default::default()
        });
        assert!(!invariant(&d.layers[1]), "{keys:?}: the mask stays put");
        let _budget = TestBudget::new(WHOLE);
        crate::purge_source_cache();
        let _ = crate::composite_rgba(&d);
        translate(&mut d, 37, -11);
        let (builds, exact) = composite_after_move(&d);
        assert!(builds > 0, "{keys:?}: the move rebuilds its passes");
        assert!(exact, "{keys:?}: the move differs from a fresh build");
    }
}

/// Whether a block over `r`, read and written within `r` grown by `reach`,
/// meets no edge of a `w × h` canvas.
fn interior(r: PsdRect, reach: i32, w: u32, h: u32) -> bool {
    let g = r.grow(reach);
    g.left >= 0 && g.top >= 0 && g.right <= w as i32 && g.bottom <= h as i32
}

/// The blocks of the grid anchored at `origin` that meet the canvas, as
/// rectangles relative to `origin` (unclipped) with their canvas clip.
fn layer_blocks(origin: [i32; 2], w: u32, h: u32) -> Vec<(PsdRect, PsdRect)> {
    let canvas = full(w, h);
    let first = |o: i32| -(o.div_euclid(PASS_BLOCK) + 1);
    let last = |o: i32, size: u32| (size as i32 - o).div_euclid(PASS_BLOCK) + 1;
    let mut out = Vec::new();
    for by in first(origin[1])..last(origin[1], h) {
        for bx in first(origin[0])..last(origin[0], w) {
            let local = rect(
                by * PASS_BLOCK,
                bx * PASS_BLOCK,
                (by + 1) * PASS_BLOCK,
                (bx + 1) * PASS_BLOCK,
            );
            let placed = rect(
                local.top + origin[1],
                local.left + origin[0],
                local.bottom + origin[1],
                local.right + origin[0],
            );
            if let Some(clip) = placed.intersect(canvas) {
                out.push((local, clip));
            }
        }
    }
    out
}

// [mlp_blocks]
#[test]
fn a_moved_layer_rebuilds_only_its_edge_blocks() {
    let _cache = cache_test_guard();
    let (w, h) = (1200, 900);
    let mut layer = varied("large", rect(40, 40, 860, 1160), 5, true);
    style(
        &mut layer,
        &[
            "dropShadow.on",
            "outerGlow.on",
            "gradientOverlay.on",
            "colorOverlay.on",
            "satin.on",
            "innerGlow.on",
            "stroke.on",
            "bevel.on",
        ],
    );
    let mut d = doc(w, h, vec![varied("base", full(w, h), 3, false), layer]);
    assert!(invariant(&d.layers[1]));
    let reach = crate::layer_effects::build_reach(&decoded_effects(&d.layers[1]), &d);
    let (dx, dy) = (37, 23);
    assert!(dx % PASS_BLOCK != 0 && dy % PASS_BLOCK != 0);
    let before = [40, 40];
    let after = [before[0] + dx, before[1] + dy];
    let inside_before: HashSet<[i32; 4]> = layer_blocks(before, w, h)
        .into_iter()
        .filter(|&(local, clip)| {
            let placed = rect(
                local.top + before[1],
                local.left + before[0],
                local.bottom + before[1],
                local.right + before[0],
            );
            placed == clip && interior(clip, reach, w, h)
        })
        .map(|(l, _)| [l.left, l.top, l.right, l.bottom])
        .collect();
    // A request covering less than a quarter of a missing block builds only
    // its part (#1952).
    let want = rect(40 + dy, 40 + dx, 860 + dy, 1160 + dx)
        .grow(reach)
        .intersect(full(w, h))
        .expect("on canvas");
    let area = |r: PsdRect| r.width() as i64 * r.height() as i64;
    let expected: HashSet<[i32; 4]> = layer_blocks(after, w, h)
        .into_iter()
        .filter(|&(local, clip)| {
            !(interior(clip, reach, w, h)
                && inside_before.contains(&[local.left, local.top, local.right, local.bottom]))
        })
        .filter_map(|(_, clip)| {
            let part = clip.intersect(want)?;
            let b = if area(part) * 4 < area(clip) {
                part
            } else {
                clip
            };
            Some([b.left, b.top, b.right, b.bottom])
        })
        .collect();
    let reused = layer_blocks(after, w, h).len() - expected.len();
    assert!(reused >= 2, "the test moves interior blocks ({reused})");

    let budget = TestBudget::new(BLOCKS);
    crate::purge_source_cache();
    let _ = crate::composite_rgba(&d);
    translate(&mut d, dx, dy);
    let guard = Guard::new(&d, vec![]);
    let moved = crate::composite_rgba(&d);
    let records = guard.probe.snapshot();
    drop(guard);
    assert_eq!(
        count(&records, &d.layers[1], |e| matches!(
            e,
            Event::BuildStart(None)
        )),
        0,
        "the layer is served from blocks"
    );
    assert_eq!(built(&records, &d.layers[1]), expected);
    drop(budget);
    let fresh = whole_reference(&d);
    assert!(
        moved.data.as_ref() == fresh.data.as_ref(),
        "the moved block-served canvas differs from the whole-layer composite"
    );
}

/// The composite after moving a large styled layer, cold (every pass built,
/// as before #1956) and with its passes translated. Run with `--release`.
#[test]
#[ignore = "profiling: run with --release --ignored --nocapture"]
fn profile_moved_layer() {
    use std::time::Instant;
    let _cache = cache_test_guard();
    let (w, h) = (6000, 3000);
    let mut layer = varied("large", rect(100, 100, 2900, 5900), 5, true);
    style(
        &mut layer,
        &[
            "dropShadow.on",
            "outerGlow.on",
            "gradientOverlay.on",
            "colorOverlay.on",
            "satin.on",
            "innerGlow.on",
            "bevel.on",
        ],
    );
    let mut d = doc(w, h, vec![varied("base", full(w, h), 3, false), layer]);
    let time = |label: &str, d: &Document, r: PsdRect| {
        let t = Instant::now();
        let _ = super::blocks::region(d, r);
        eprintln!(
            "{label} {}x{}: {:.1} ms",
            r.width(),
            r.height(),
            t.elapsed().as_secs_f64() * 1e3
        );
    };
    for r in [rect(1000, 2000, 2024, 3024), rect(500, 1000, 2500, 5000)] {
        let _budget = TestBudget::new(1024 * 1024 * 1024);
        crate::purge_source_cache();
        time("cold", &d, r);
        time("warm", &d, r);
        for (dx, dy) in [(37, 23), (-120, 64), (5, -3)] {
            translate(&mut d, dx, dy);
            time(&format!("after a move by ({dx}, {dy})"), &d, r);
        }
        crate::purge_source_cache();
        time("after the moves, cold (rebuilt as before)", &d, r);
    }
}
