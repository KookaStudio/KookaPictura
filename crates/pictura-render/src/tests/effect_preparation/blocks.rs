//! Block-retained effect passes against whole-layer passes (#1952).

use std::collections::HashSet;

use pictura_core::{BlendMode, Channel, Document, Layer, LayerMask, PixelBuffer, PsdRect};

use super::probe::{count, layer_id, Event, Guard, Record};
use crate::layer_effects::{EffectColor, EffectPass};
use crate::layer_source::{cache_test_guard, TestBudget, PASS_BLOCK, PASS_PIXEL_BYTES};
use crate::tests::{doc, full, px, rect, solid};

/// Large enough that every layer here keeps one whole-layer pass.
pub(super) const WHOLE: usize = usize::MAX / 8;
/// Small enough that the 1200×900 full-canvas layer takes blocks, large
/// enough that its blocks stay resident.
pub(super) const BLOCKS: usize = 200 * 1024 * 1024;
/// Small enough that every styled layer here takes blocks (none stays
/// resident).
const ALL_BLOCKS: usize = 8 * 1024 * 1024;

/// A layer over `r` whose channels vary with position, with transparent
/// stripes so the effects have edges; `tiled` stores its planes in tiles.
pub(super) fn varied(name: &str, r: PsdRect, seed: u32, tiled: bool) -> Layer {
    let mut layer = solid(name, r, (0, 0, 0), 255, BlendMode::Normal, 255);
    let (w, h) = (r.width() as u32, r.height() as u32);
    for (c, channel) in layer.channels_mut().iter_mut().enumerate() {
        let data: Vec<u8> = (0..w * h)
            .map(|i| {
                let (x, y) = (i % w, i / w);
                if channel.id == -1 {
                    if (x / 90 + y / 70) % 3 == 0 {
                        0
                    } else {
                        (150 + (x + y + seed) % 106) as u8
                    }
                } else {
                    ((x * 7 + y * 13 + seed + c as u32 * 61) % 251) as u8
                }
            })
            .collect();
        let mut data: pictura_core::Plane<u8> = data.into();
        if tiled {
            assert!(data.tile(w as usize, h as usize));
        }
        *channel = Channel {
            id: channel.id,
            data,
        };
    }
    layer
}

pub(super) fn style(layer: &mut Layer, keys: &[&str]) {
    for key in keys {
        assert!(crate::set_layer_style_value(layer, key, 1.0), "{key}");
    }
}

/// A varied base; a full-canvas layer with every edge and overlay effect; a
/// layer with Blend Interior Effects whose mask hides its effects; and a
/// layer covering part of the canvas.
fn styled_document() -> Document {
    let (w, h) = (1200, 900);
    let mut full_layer = varied("full", full(w, h), 5, true);
    style(
        &mut full_layer,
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
    let mut interior = varied("interior", rect(100, 150, 700, 1000), 17, true);
    style(
        &mut interior,
        &[
            "dropShadow.on",
            "colorOverlay.on",
            "satin.on",
            "innerGlow.on",
        ],
    );
    interior.blend_interior = true;
    interior.blend = BlendMode::Multiply;
    let mask_rect = interior.rect;
    let (mw, mh) = (mask_rect.width() as usize, mask_rect.height() as usize);
    interior.mask = Some(LayerMask {
        rect: mask_rect,
        default_color: 0,
        data: Some(
            (0..mw * mh)
                .map(|i| if (i % mw) * 2 < mw { 255 } else { 40 })
                .collect::<Vec<u8>>()
                .into(),
        ),
        ..Default::default()
    });
    interior.layer_mask_hides_effects = true;
    let mut partial = varied("partial", rect(560, 600, 880, 1150), 29, false);
    style(&mut partial, &["dropShadow.on", "bevel.on"]);
    doc(
        w,
        h,
        vec![
            varied("base", full(w, h), 3, false),
            full_layer,
            interior,
            partial,
        ],
    )
}

pub(super) fn whole_reference(d: &Document) -> PixelBuffer {
    let _budget = TestBudget::new(WHOLE);
    crate::purge_source_cache();
    crate::composite_rgba(d)
}

pub(super) fn region(d: &Document, r: PsdRect) -> PixelBuffer {
    crate::composite::composite_rgba_region(
        d,
        r.left as u32,
        r.top as u32,
        r.width() as u32,
        r.height() as u32,
    )
}

fn assert_crop(part: &PixelBuffer, whole: &PixelBuffer, r: PsdRect) {
    for y in 0..r.height() as u32 {
        for x in 0..r.width() as u32 {
            assert_eq!(
                px(part, x, y),
                px(whole, x + r.left as u32, y + r.top as u32),
                "region {r:?} pixel ({x},{y})"
            );
        }
    }
}

/// The block rectangles whose builds started for `layer`.
pub(super) fn built(records: &[Record], layer: &Layer) -> HashSet<[i32; 4]> {
    records
        .iter()
        .filter(|r| r.layer == layer_id(layer))
        .filter_map(|r| match r.event {
            Event::BuildStart(Some(b)) => Some([b.left, b.top, b.right, b.bottom]),
            _ => None,
        })
        .collect()
}

// [epb_exact]
#[test]
fn block_passes_match_whole_passes() {
    let _cache = cache_test_guard();
    let d = styled_document();
    let whole = whole_reference(&d);
    let _budget = TestBudget::new(ALL_BLOCKS);
    crate::purge_source_cache();
    let guard = Guard::new(&d, vec![]);
    for r in [
        rect(40, 60, 140, 200),
        rect(300, 470, 420, 560),
        rect(470, 100, 560, 300),
        rect(480, 480, 560, 540),
        rect(700, 1000, 900, 1200),
        rect(850, 0, 900, 700),
    ] {
        assert_crop(&region(&d, r), &whole, r);
    }
    let blocked = crate::composite_rgba(&d);
    let records = guard.probe.snapshot();
    drop(guard);
    assert!(
        blocked.data.as_ref() == whole.data.as_ref(),
        "the block-served whole canvas differs from the whole-layer composite"
    );
    for layer in d.layers.iter().skip(1) {
        assert!(
            built(&records, layer).len() > 1,
            "{} is served from blocks",
            layer.name
        );
        assert_eq!(
            count(&records, layer, |e| matches!(e, Event::BuildStart(None))),
            0,
            "{} builds no whole-layer pass",
            layer.name
        );
    }
}

// [epb_unshaped]
#[test]
fn overlays_without_transparency_shapes_cover_the_canvas_in_blocks() {
    let _cache = cache_test_guard();
    let (w, h) = (1200, 900);
    let mut layer = varied("unshaped", rect(150, 200, 650, 900), 9, true);
    style(&mut layer, &["colorOverlay.on", "gradientOverlay.on"]);
    layer.transparency_shapes = false;
    layer.opacity = 160;
    let base = varied("base", full(w, h), 3, false);
    let d = doc(w, h, vec![base.clone(), layer]);
    let whole = whole_reference(&d);
    let plain = whole_reference(&doc(w, h, vec![base]));
    assert_ne!(
        px(&whole, 60, 40),
        px(&plain, 60, 40),
        "the overlays land outside the layer's rectangle"
    );
    let _budget = TestBudget::new(ALL_BLOCKS);
    crate::purge_source_cache();
    let guard = Guard::new(&d, vec![]);
    for r in [rect(20, 30, 120, 160), rect(100, 150, 700, 950)] {
        assert_crop(&region(&d, r), &whole, r);
    }
    let blocked = crate::composite_rgba(&d);
    let records = guard.probe.snapshot();
    drop(guard);
    assert!(
        blocked.data.as_ref() == whole.data.as_ref(),
        "the block-served canvas differs from the whole-layer composite"
    );
    assert!(
        built(&records, &d.layers[1]).len() > 1,
        "served from blocks"
    );
}

/// What `(x, y)` meets in `passes`, in order: each covering pass's mode,
/// alpha, and colour as the 8-bit word the GPU packs.
fn pixel_passes(passes: &[EffectPass], x: i32, y: i32) -> Vec<(BlendMode, u32, [u8; 3])> {
    let q = |v: f32| (v.clamp(0.0, 1.0) * 255.0).round() as u8;
    passes
        .iter()
        .filter_map(|p| {
            let r = p.rect;
            if x < r.left || x >= r.right || y < r.top || y >= r.bottom {
                return None;
            }
            let (w, n) = (r.width() as usize, (r.width() * r.height()) as usize);
            let i = (y - r.top) as usize * w + (x - r.left) as usize;
            let alpha = p.alpha[i];
            let color = match &p.color {
                EffectColor::Constant(c) => c.map(q),
                EffectColor::PerPixel(b) => [b.data[i], b.data[n + i], b.data[2 * n + i]],
            };
            (alpha > 0.0).then_some((p.mode, alpha.to_bits(), color))
        })
        .collect()
}

// [epb_gpu_merge]
#[test]
fn merged_slots_keep_every_pixels_passes() {
    let _cache = cache_test_guard();
    let d = styled_document();
    let _budget = TestBudget::new(ALL_BLOCKS);
    crate::purge_source_cache();
    let layer = &d.layers[1];
    let effects = crate::layer_source::decoded_effects(layer);
    let view = rect(400, 400, 700, 700);
    let passes = crate::layer_source::effect_passes(layer, &d, &effects, Some(view));
    let merged = crate::layer_source::merged_over(&passes, view).expect("block passes merge");
    let total = |p: &crate::layer_source::LayerPasses| p.below.len() + p.fold.len() + p.above.len();
    assert!(
        total(&merged) * 4 <= total(&passes),
        "four blocks replay as one pass per slot: {} of {}",
        total(&merged),
        total(&passes)
    );
    for (group, stitched, merged) in [
        ("below", &passes.below, &merged.below),
        ("fold", &passes.fold, &merged.fold),
        ("above", &passes.above, &merged.above),
    ] {
        for pass in merged {
            assert!(
                pass.rect.intersect(view) == Some(pass.rect),
                "{group} stays in the view"
            );
        }
        for y in view.top..view.bottom {
            for x in view.left..view.right {
                assert_eq!(
                    pixel_passes(merged, x, y),
                    pixel_passes(stitched, x, y),
                    "{group} ({x},{y})"
                );
            }
        }
    }
}

// [epb_reuse]
#[test]
fn resident_blocks_are_reused() {
    let _cache = cache_test_guard();
    let d = styled_document();
    let _budget = TestBudget::new(BLOCKS);
    crate::purge_source_cache();
    let layer = &d.layers[1];
    let first = rect(100, 100, 400, 400);
    let guard = Guard::new(&d, vec![]);
    let _ = region(&d, first);
    let cold = built(&guard.probe.snapshot(), layer);
    drop(guard);
    assert!(!cold.is_empty(), "the first composite builds its blocks");

    let guard = Guard::new(&d, vec![]);
    let _ = region(&d, first);
    let warm = built(&guard.probe.snapshot(), layer);
    drop(guard);
    assert!(warm.is_empty(), "a repeat builds no block: {warm:?}");

    let guard = Guard::new(&d, vec![]);
    let _ = region(&d, rect(100, 300, 400, 800));
    let more = built(&guard.probe.snapshot(), layer);
    drop(guard);
    assert!(!more.is_empty(), "the overlap builds its new blocks");
    assert!(
        more.is_disjoint(&cold),
        "the overlap rebuilds no resident block: {more:?} vs {cold:?}"
    );
}

// [epb_small]
#[test]
fn small_layers_keep_the_whole_pass() {
    let _cache = cache_test_guard();
    let mut layer = varied("small", rect(20, 30, 180, 280), 7, true);
    style(&mut layer, &["dropShadow.on", "innerGlow.on", "bevel.on"]);
    let d = doc(
        300,
        200,
        vec![varied("base", full(300, 200), 3, false), layer],
    );
    crate::purge_source_cache();
    let guard = Guard::new(&d, vec![]);
    let _ = crate::composite_rgba(&d);
    let records = guard.probe.snapshot();
    drop(guard);
    let layer = &d.layers[1];
    assert_eq!(
        count(&records, layer, |e| matches!(e, Event::BuildStart(None))),
        1
    );
    assert!(built(&records, layer).is_empty(), "no block is built");
}

/// A 2048×512 canvas (four blocks in a row) under one styled layer, its
/// planes tiled or flat.
fn strip_document(tiled: bool) -> Document {
    let (w, h) = (4 * PASS_BLOCK as u32, PASS_BLOCK as u32);
    let mut layer = varied("strip", full(w, h), 11, tiled);
    style(&mut layer, &["dropShadow.on", "innerGlow.on", "bevel.on"]);
    doc(w, h, vec![varied("base", full(w, h), 3, false), layer])
}

/// Overwrite the red channel of `layer` over columns `xs` × rows `ys`.
fn paint(layer: &mut Layer, xs: std::ops::Range<usize>, ys: std::ops::Range<usize>) {
    let width = layer.rect.width() as usize;
    let plane = &mut layer.channels_mut()[0].data;
    let src: Vec<u8> = (0..xs.len() * ys.len())
        .map(|i| (i * 3 + 101) as u8)
        .collect();
    plane.write_rect_from(xs, ys, width, &src);
    plane.settle();
}

/// The blocks a whole-canvas composite rebuilds after `edit`, with the
/// output checked against the whole-layer composite of the edited document.
fn rebuilt_after(mut d: Document, edit: impl FnOnce(&mut Layer)) -> HashSet<[i32; 4]> {
    // The strip's whole-layer passes exceed a quarter of this, and its four
    // blocks fit the blocks' half of it, so every block stays resident.
    let budget = TestBudget::new(80 * 1024 * 1024);
    crate::purge_source_cache();
    let _ = crate::composite_rgba(&d);
    edit(&mut d.layers[1]);
    let guard = Guard::new(&d, vec![]);
    let out = crate::composite_rgba(&d);
    let rebuilt = built(&guard.probe.snapshot(), &d.layers[1]);
    drop(guard);
    drop(budget);
    let whole = whole_reference(&d);
    assert!(
        out.data.as_ref() == whole.data.as_ref(),
        "the edited document differs from its whole-layer composite"
    );
    rebuilt
}

fn block_rects(d: &Document) -> Vec<PsdRect> {
    (0..d.width as i32 / PASS_BLOCK)
        .map(|bx| rect(0, bx * PASS_BLOCK, PASS_BLOCK, (bx + 1) * PASS_BLOCK))
        .collect()
}

// [epb_paint_local]
#[test]
fn an_edit_rebuilds_nearby_blocks_only() {
    let _cache = cache_test_guard();
    let d = strip_document(true);
    let effects = crate::layer_source::decoded_effects(&d.layers[1]);
    let reach = crate::layer_effects::build_reach(&effects, &d);
    let tile = rect(0, 256, 256, 512);
    let expected: HashSet<[i32; 4]> = block_rects(&d)
        .into_iter()
        .filter(|b| b.grow(reach).intersect(tile).is_some())
        .map(|b| [b.left, b.top, b.right, b.bottom])
        .collect();
    assert!(
        expected.len() < block_rects(&d).len(),
        "the edit is out of reach of some block"
    );
    let rebuilt = rebuilt_after(d, |layer| paint(layer, 256..512, 0..256));
    assert_eq!(rebuilt, expected);
}

// [epb_feather]
#[test]
fn a_feathered_mask_edit_rebuilds_blocks_in_feather_reach() {
    let _cache = cache_test_guard();
    let mut d = strip_document(true);
    let r = d.layers[1].rect;
    let (w, h) = (r.width() as usize, r.height() as usize);
    let mut data: pictura_core::Plane<u8> = (0..w * h)
        .map(|i| {
            if (i % w / 100 + i / w / 80) % 2 == 0 {
                255
            } else {
                60
            }
        })
        .collect::<Vec<u8>>()
        .into();
    assert!(data.tile(w, h));
    let mut mask = LayerMask {
        rect: r,
        default_color: 255,
        data: Some(data),
        ..Default::default()
    };
    mask.set_feather(250.0);
    let feather = crate::mask_refine::mask_feather_reach(&mask);
    d.layers[1].mask = Some(mask);
    let effects = crate::layer_source::decoded_effects(&d.layers[1]);
    let reach = crate::layer_effects::build_reach(&effects, &d);
    let tile = rect(0, 768, 256, 1024);
    let near = |pad: i32| -> HashSet<[i32; 4]> {
        block_rects(&d)
            .into_iter()
            .filter(|b| b.grow(pad).intersect(tile).is_some())
            .map(|b| [b.left, b.top, b.right, b.bottom])
            .collect()
    };
    let expected = near(reach + feather);
    assert_ne!(
        expected,
        near(reach),
        "the feather reaches past the effects"
    );
    let rebuilt = rebuilt_after(d, |layer| {
        let mask = layer.mask.as_mut().expect("mask");
        let width = mask.rect.width() as usize;
        let plane = mask.data.as_mut().expect("mask plane");
        plane.write_rect_from(768..1024, 0..256, width, &vec![0u8; 256 * 256]);
        plane.settle();
    });
    assert_eq!(rebuilt, expected);
}

// [epb_request_cap]
#[test]
fn one_request_retains_only_the_block_share() {
    let _cache = cache_test_guard();
    let d = strip_document(true);
    let effects = crate::layer_source::decoded_effects(&d.layers[1]);
    let block = (PASS_BLOCK * PASS_BLOCK) as usize
        * crate::layer_source::pass_count(&effects)
        * PASS_PIXEL_BYTES;
    // The blocks' share (half the budget) holds two of the four blocks.
    let _budget = TestBudget::new(4 * block);
    crate::purge_source_cache();
    let builds = || {
        let guard = Guard::new(&d, vec![]);
        let _ = crate::composite_rgba(&d);
        built(&guard.probe.snapshot(), &d.layers[1])
    };
    let every: HashSet<[i32; 4]> = block_rects(&d)
        .into_iter()
        .map(|b| [b.left, b.top, b.right, b.bottom])
        .collect();
    assert_eq!(builds(), every, "the first composite builds every block");
    let rest = builds();
    assert_eq!(rest.len(), 2, "two blocks stay resident: {rest:?}");
    assert_eq!(builds(), rest, "the resident blocks are not evicted");
}

// [epb_whole_key]
#[test]
fn untiled_content_rebuilds_every_block() {
    let _cache = cache_test_guard();
    let d = strip_document(false);
    let every: HashSet<[i32; 4]> = block_rects(&d)
        .into_iter()
        .map(|b| [b.left, b.top, b.right, b.bottom])
        .collect();
    let rebuilt = rebuilt_after(d, |layer| paint(layer, 256..512, 0..256));
    assert_eq!(rebuilt, every);
}

/// Region composite times on a 6000×3000 layer carrying the reported effect
/// set: the transient region build every composite paid before blocks, then
/// blocks cold, warm, and after a one-tile edit. Run with `--release`.
#[test]
#[ignore = "profiling: run with --release --ignored --nocapture"]
fn profile_block_passes() {
    use std::time::Instant;
    let _cache = cache_test_guard();
    let (w, h) = (6000, 3000);
    let mut layer = varied("large", full(w, h), 5, true);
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
    for (key, value) in [
        ("dropShadow.size", 20.0),
        ("outerGlow.size", 30.0),
        ("innerGlow.size", 20.0),
        ("satin.size", 20.0),
        ("bevel.size", 30.0),
    ] {
        assert!(
            crate::set_layer_style_value(&mut layer, key, value),
            "{key}"
        );
    }
    let mut d = doc(w, h, vec![varied("base", full(w, h), 3, false), layer]);
    let time = |label: &str, d: &Document, view: PsdRect| {
        let t = Instant::now();
        let _ = region(d, view);
        eprintln!(
            "{label} {}x{}: {:.1} ms",
            view.width(),
            view.height(),
            t.elapsed().as_secs_f64() * 1e3
        );
    };
    let view = rect(1000, 2000, 2024, 3024);
    let wide = rect(500, 1000, 2500, 4000);
    {
        let _budget = TestBudget::new(WHOLE);
        crate::purge_source_cache();
        time("transient region build (before)", &d, view);
        time("transient region build again (before)", &d, view);
        time("transient region build (before)", &d, wide);
    }
    let _budget = TestBudget::new(1024 * 1024 * 1024);
    crate::purge_source_cache();
    time("blocks cold", &d, view);
    time("blocks warm", &d, view);
    time("blocks cold", &d, wide);
    time("blocks warm", &d, wide);
    paint(&mut d.layers[1], 2100..2200, 1100..1200);
    time("blocks after a one-tile edit", &d, view);
    time("blocks warm again", &d, view);
}

// [epb_part]
#[test]
fn small_requests_build_their_part() {
    let _cache = cache_test_guard();
    let d = styled_document();
    let _budget = TestBudget::new(BLOCKS);
    crate::purge_source_cache();
    let layer = &d.layers[1];
    let dab = rect(200, 220, 240, 260);
    let builds = |r: PsdRect| {
        let guard = Guard::new(&d, vec![]);
        let _ = region(&d, r);
        built(&guard.probe.snapshot(), layer)
    };
    let part = HashSet::from([[dab.left, dab.top, dab.right, dab.bottom]]);
    assert_eq!(builds(dab), part, "the dab builds only its part");
    assert_eq!(builds(dab), part, "nothing was retained");
    let block = rect(0, 0, PASS_BLOCK, PASS_BLOCK);
    assert_eq!(
        builds(block),
        HashSet::from([[0, 0, PASS_BLOCK, PASS_BLOCK]]),
        "a whole-block request builds the block"
    );
    assert!(builds(dab).is_empty(), "the resident block serves the dab");
}
