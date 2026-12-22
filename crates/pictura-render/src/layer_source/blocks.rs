//! Effect passes of a large layer, retained per document block (#1952).
//!
//! A whole-layer pass on a large canvas is several GB, larger than the whole
//! cache budget, so it was never retained and every region composite rebuilt
//! its effects. A block's passes are the region passes of that block, which
//! read content only within the block grown by the effects' reach and clip to
//! the block, so replaying the blocks a region meets is byte-identical to the
//! whole-layer pass. Blocks are ordinary cache entries: a revisited region
//! finds them resident, and a block keys only the layer tiles its reach can
//! read, so painting leaves blocks away from the stroke resident.

use std::collections::hash_map::DefaultHasher;
use std::hash::{Hash, Hasher};
use std::sync::Arc;

use pictura_core::{Document, Layer, PsdRect};
use rayon::prelude::*;

use super::{key, lookup, moved, pass_key_with, Artifact, Key, Kind, LayerPasses};
use crate::layer_effects::{build_layer_passes, build_reach, translation_invariant, LayerEffects};
#[cfg(any(feature = "gpu", test))]
use {
    crate::layer_effects::{EffectColor, EffectPass},
    pictura_core::PixelBuffer,
};

/// The block side in document pixels: a 30 px reach adds about a quarter to
/// a block's build, and a 1:1 viewport meets about fifteen blocks.
pub(crate) const PASS_BLOCK: i32 = 512;
/// Alpha (`f32`) plus three per-pixel colour bytes: the most one pass holds
/// per pixel.
pub(crate) const PASS_PIXEL_BYTES: usize = 7;

/// Whether `layer`'s whole-layer passes would take more than a quarter of the
/// source budget, over an extent wider than one block.
pub(super) fn wants_blocks(layer: &Layer, doc: &Document, effects: &LayerEffects) -> bool {
    let extent = pass_extent(layer, doc, effects);
    if extent.width() <= PASS_BLOCK && extent.height() <= PASS_BLOCK {
        return false;
    }
    area(extent)
        .saturating_mul(pass_count(effects))
        .saturating_mul(PASS_PIXEL_BYTES)
        > super::budget() / 4
}

/// The layer's passes over `region` (the whole canvas when `None`), served
/// from the blocks it meets; missing blocks are built in parallel.
pub(super) fn block_passes(
    layer: &Layer,
    doc: &Document,
    effects: &LayerEffects,
    region: Option<PsdRect>,
    fill: Option<&pictura_core::FillContent>,
) -> Arc<LayerPasses> {
    let canvas = canvas_rect(doc);
    let extent = pass_extent(layer, doc, effects);
    let Some(want) = region
        .map_or(Some(canvas), |r| r.intersect(canvas))
        .and_then(|r| r.intersect(extent))
    else {
        return Arc::new(LayerPasses::default());
    };
    let reach = build_reach(effects, doc);
    // A layer whose effects read no document position keeps its blocks on a
    // grid anchored at its origin, so after a move its interior blocks are
    // the same layer-relative blocks, shifted (#1956).
    let movable = translation_invariant(layer, effects);
    let origin = key::origin(layer);
    let anchor = if movable { origin } else { [0, 0] };
    let whole = key::content_key(layer, doc);
    let relative_whole = movable.then(|| key::relative_content_key(layer, doc));
    let cells: Vec<(PsdRect, PsdRect, Key)> = block_rects(want, canvas, anchor)
        .into_iter()
        .filter_map(|rect| {
            let part = rect.intersect(want)?;
            let footprint = rect.grow(reach);
            let key = match relative_whole {
                Some(relative) if moved::inside_canvas(rect, effects, doc) => {
                    let content =
                        key::relative_footprint_key(layer, doc, footprint).unwrap_or(relative);
                    let local = moved::shift(rect, -origin[0], -origin[1]);
                    moved_block_key(layer, doc, content, local)
                }
                _ => {
                    let content = key::footprint_key(layer, doc, footprint).unwrap_or(whole);
                    block_key(layer, doc, content, rect)
                }
            };
            Some((rect, part, Key::new(Kind::PassBlock, key)))
        })
        .collect();
    let build = |rect: PsdRect| {
        #[cfg(test)]
        crate::tests::effect_preparation::probe::observe(
            doc,
            Some(layer),
            crate::tests::effect_preparation::probe::Event::BuildStart(Some(rect)),
        );
        Arc::new(moved::tagged(
            build_layer_passes(layer, doc, effects, Some(rect), fill),
            layer,
        ))
    };
    // One request retains at most the blocks' share of the budget; the rest
    // are built as transient region passes, so a request larger than the
    // share does not evict its own earlier blocks.
    let per_block = pass_count(effects).saturating_mul(PASS_PIXEL_BYTES);
    let mut retained = 0usize;
    let retain: Vec<bool> = cells
        .iter()
        .map(|&(rect, _, _)| {
            retained = retained.saturating_add(area(rect).saturating_mul(per_block));
            retained <= super::block_budget()
        })
        .collect();
    let built: Vec<Arc<LayerPasses>> = cells
        .par_iter()
        .zip(retain)
        .map(|(&(rect, part, key), retain)| {
            // A request that takes a small part of a missing block (a brush
            // frame's dab) builds only that part, as a transient region pass
            // would: the stroke invalidates the block again on its next dab.
            if area(part) * 4 < area(rect) || !retain {
                return super::ready_pass(key)
                    .map(|passes| moved::placed(passes, origin))
                    .unwrap_or_else(|| build(part));
            }
            match lookup(key, || Artifact::Passes(build(rect))) {
                Artifact::Passes(passes) => moved::placed(passes, origin),
                Artifact::Missing | Artifact::Buffer(_) | Artifact::Effects(_) => {
                    Arc::new(LayerPasses::default())
                }
            }
        })
        .collect();
    if let [only] = built.as_slice() {
        return Arc::clone(only);
    }
    Arc::new(stitch(&built))
}

/// The blocks' groups concatenated in block order. Blocks are disjoint and
/// each keeps its own pass order, so every pixel meets the same passes in the
/// same order as in the whole-layer pass; the planes are shared, not copied.
fn stitch(blocks: &[Arc<LayerPasses>]) -> LayerPasses {
    let mut out = LayerPasses::default();
    for block in blocks {
        out.below.extend(block.below.iter().cloned());
        out.fold.extend(block.fold.iter().cloned());
        out.above.extend(block.above.iter().cloned());
    }
    out.blocks = blocks.to_vec();
    out.origin = blocks.first().map_or([0, 0], |block| block.origin);
    out
}

/// Block-served `passes` with each group's `i`-th pass of every block merged
/// into one pass over `region`, for a replay that costs a region-wide
/// dispatch per pass (the GPU). Blocks are disjoint, so a pixel still meets
/// its own block's passes in order, and a block without an `i`-th pass gives
/// alpha 0, which blends to nothing. Colour is merged as the 8-bit word the
/// GPU packs. `None` when the passes are not block-served or the blocks
/// disagree on a slot's blend mode; the caller then replays them unmerged.
#[cfg(any(feature = "gpu", test))]
pub(crate) fn merged_over(passes: &LayerPasses, region: PsdRect) -> Option<LayerPasses> {
    if passes.blocks.len() < 2 {
        return None;
    }
    let group = |pick: fn(&LayerPasses) -> &Vec<EffectPass>| -> Option<Vec<EffectPass>> {
        let slots = passes.blocks.iter().map(|b| pick(b).len()).max()?;
        let mut out = Vec::new();
        for i in 0..slots {
            let slot: Vec<&EffectPass> = passes
                .blocks
                .iter()
                .filter_map(|b| pick(b).get(i))
                .collect();
            out.extend(merge_slot(&slot, region)?);
        }
        Some(out)
    };
    Some(LayerPasses {
        below: group(|p| &p.below)?,
        fold: group(|p| &p.fold)?,
        above: group(|p| &p.above)?,
        blocks: Vec::new(),
        origin: passes.origin,
    })
}

/// One slot's passes merged over their union within `region`: `None` when
/// their modes or plane sizes disagree, `Some(None)` when none meets
/// `region`.
#[cfg(any(feature = "gpu", test))]
fn merge_slot(slot: &[&EffectPass], region: PsdRect) -> Option<Option<EffectPass>> {
    let mode = slot.first()?.mode;
    let whole = |p: &EffectPass| {
        let n = area(p.rect);
        p.alpha.len() >= n
            && match &p.color {
                EffectColor::Constant(_) => true,
                EffectColor::PerPixel(buffer) => buffer.data.len() >= 3 * n,
            }
    };
    if slot.iter().any(|p| p.mode != mode || !whole(p)) {
        return None;
    }
    let Some(rect) = slot
        .iter()
        .filter_map(|p| p.rect.intersect(region))
        .reduce(PsdRect::union)
    else {
        return Some(None);
    };
    let bits = |c: &[f32; 3]| c.map(f32::to_bits);
    let constant = match &slot[0].color {
        EffectColor::Constant(c) => slot
            .iter()
            .all(|p| matches!(&p.color, EffectColor::Constant(d) if bits(d) == bits(c)))
            .then_some(*c),
        EffectColor::PerPixel(_) => None,
    };
    let (w, n) = (rect.width() as usize, area(rect));
    let mut alpha = vec![0.0f32; n];
    let mut color = constant
        .is_none()
        .then(|| PixelBuffer::new(w as u32, rect.height() as u32, 3));
    for pass in slot {
        let Some(part) = pass.rect.intersect(rect) else {
            continue;
        };
        let (pw, pn, len) = (
            pass.rect.width() as usize,
            area(pass.rect),
            part.width() as usize,
        );
        for y in part.top..part.bottom {
            let s = (y - pass.rect.top) as usize * pw + (part.left - pass.rect.left) as usize;
            let d = (y - rect.top) as usize * w + (part.left - rect.left) as usize;
            alpha[d..d + len].copy_from_slice(&pass.alpha[s..s + len]);
            let Some(buffer) = color.as_mut() else {
                continue;
            };
            for c in 0..3 {
                let out = &mut buffer.data[c * n + d..c * n + d + len];
                match &pass.color {
                    EffectColor::PerPixel(src) => {
                        out.copy_from_slice(&src.data[c * pn + s..c * pn + s + len]);
                    }
                    EffectColor::Constant(k) => {
                        out.fill((k[c].clamp(0.0, 1.0) * 255.0).round() as u8)
                    }
                }
            }
        }
    }
    Some(Some(EffectPass {
        rect,
        mode,
        color: match color {
            Some(buffer) => EffectColor::PerPixel(Arc::new(buffer)),
            None => EffectColor::Constant(constant.unwrap_or_default()),
        },
        alpha: Arc::new(alpha),
    }))
}

fn block_key(layer: &Layer, doc: &Document, content: u64, rect: PsdRect) -> u64 {
    let mut hasher = DefaultHasher::new();
    pass_key_with(layer, doc, content).hash(&mut hasher);
    [rect.left, rect.top, rect.right, rect.bottom].hash(&mut hasher);
    hasher.finish()
}

/// [`block_key`] over a position-free content key and the block's rectangle
/// relative to the layer origin (#1956).
fn moved_block_key(layer: &Layer, doc: &Document, content: u64, local: PsdRect) -> u64 {
    let mut hasher = DefaultHasher::new();
    b"moved".hash(&mut hasher);
    block_key(layer, doc, content, local).hash(&mut hasher);
    hasher.finish()
}

/// The blocks of the grid anchored at `anchor` meeting `want`, clipped to
/// `canvas`, row by row.
fn block_rects(want: PsdRect, canvas: PsdRect, anchor: [i32; 2]) -> Vec<PsdRect> {
    let [ax, ay] = anchor.map(i64::from);
    let cell = i64::from(PASS_BLOCK);
    let index = |v: i32, a: i64| (i64::from(v) - a).div_euclid(cell);
    let (bx0, by0) = (index(want.left, ax), index(want.top, ay));
    let (bx1, by1) = (index(want.right - 1, ax), index(want.bottom - 1, ay));
    let edge =
        |i: i64, a: i64| (a + i * cell).clamp(i64::from(i32::MIN), i64::from(i32::MAX)) as i32;
    (by0..=by1)
        .flat_map(|by| (bx0..=bx1).map(move |bx| (bx, by)))
        .filter_map(|(bx, by)| {
            PsdRect {
                top: edge(by, ay),
                left: edge(bx, ax),
                bottom: edge(by + 1, ay),
                right: edge(bx + 1, ax),
            }
            .intersect(canvas)
        })
        .collect()
}

/// Where the layer's passes can land: its rectangle grown by the reach, or
/// the whole canvas for generated content (a fill covers the canvas whatever
/// its rectangle) and with Transparency Shapes Layer off (the canvas is then
/// the effects' source).
fn pass_extent(layer: &Layer, doc: &Document, effects: &LayerEffects) -> PsdRect {
    let canvas = canvas_rect(doc);
    if layer.has_adjustment_content() || layer.rect.is_empty() || !layer.transparency_shapes {
        return canvas;
    }
    layer
        .rect
        .grow(build_reach(effects, doc))
        .intersect(canvas)
        .unwrap_or_default()
}

fn canvas_rect(doc: &Document) -> PsdRect {
    PsdRect {
        top: 0,
        left: 0,
        bottom: doc.height.min(i32::MAX as u32) as i32,
        right: doc.width.min(i32::MAX as u32) as i32,
    }
}

fn area(rect: PsdRect) -> usize {
    rect.width().max(0) as usize * rect.height().max(0) as usize
}

/// An upper bound on the passes [`build_layer_passes`] emits for `effects`
/// (a bevel emits a highlight and a shadow pass).
pub(crate) fn pass_count(effects: &LayerEffects) -> usize {
    let on = |enabled: bool, present: bool| enabled && present;
    effects
        .drop_shadows()
        .filter(|e| on(e.enabled, e.present))
        .count()
        + effects
            .inner_shadows()
            .filter(|e| on(e.enabled, e.present))
            .count()
        + effects
            .strokes()
            .filter(|e| on(e.enabled, e.present))
            .count()
        + effects
            .color_overlays()
            .filter(|e| on(e.enabled, e.present))
            .count()
        + effects
            .gradient_overlays()
            .filter(|e| on(e.enabled, e.present))
            .count()
        + usize::from(
            effects
                .outer_glow
                .as_ref()
                .is_some_and(|e| on(e.enabled, e.present)),
        )
        + usize::from(
            effects
                .inner_glow
                .as_ref()
                .is_some_and(|e| on(e.enabled, e.present)),
        )
        + usize::from(
            effects
                .satin
                .as_ref()
                .is_some_and(|e| on(e.enabled, e.present)),
        )
        + usize::from(
            effects
                .pattern_overlay
                .as_ref()
                .is_some_and(|e| on(e.enabled, e.present)),
        )
        + 2 * usize::from(
            effects
                .bevel
                .as_ref()
                .is_some_and(|e| on(e.enabled, e.present)),
        )
}
