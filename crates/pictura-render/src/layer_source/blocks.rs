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

use super::{key, lookup, pass_key_with, Artifact, Key, Kind, LayerPasses};
use crate::layer_effects::{build_layer_passes, build_reach, LayerEffects};

/// The block side in document pixels: a 30 px reach adds about a quarter to
/// a block's build, and a 1:1 viewport meets about fifteen blocks.
pub(crate) const PASS_BLOCK: i32 = 512;
/// Alpha (`f32`) plus three per-pixel colour bytes: the most one pass holds
/// per pixel.
const PASS_PIXEL_BYTES: usize = 7;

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
    let whole = key::content_key(layer, doc);
    let cells: Vec<(PsdRect, PsdRect, Key)> = block_rects(want, canvas)
        .into_iter()
        .filter_map(|rect| {
            let part = rect.intersect(want)?;
            let content = key::footprint_key(layer, doc, rect.grow(reach)).unwrap_or(whole);
            let key = Key::new(Kind::PassBlock, block_key(layer, doc, content, rect));
            Some((rect, part, key))
        })
        .collect();
    let build = |rect: PsdRect| {
        #[cfg(test)]
        crate::tests::effect_preparation::probe::observe(
            doc,
            Some(layer),
            crate::tests::effect_preparation::probe::Event::BuildStart(Some(rect)),
        );
        Arc::new(build_layer_passes(layer, doc, effects, Some(rect), fill))
    };
    let built: Vec<Arc<LayerPasses>> = cells
        .par_iter()
        .map(|&(rect, part, key)| {
            // A request that takes a small part of a missing block (a brush
            // frame's dab) builds only that part, as a transient region pass
            // would: the stroke invalidates the block again on its next dab.
            if area(part) * 4 < area(rect) {
                return super::ready_pass(key).unwrap_or_else(|| build(part));
            }
            match lookup(key, || Artifact::Passes(build(rect))) {
                Artifact::Passes(passes) => passes,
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
        out.block_depth = out.block_depth.max(block.depth());
    }
    out.block_depth = out.block_depth.max(1);
    out
}

fn block_key(layer: &Layer, doc: &Document, content: u64, rect: PsdRect) -> u64 {
    let mut hasher = DefaultHasher::new();
    pass_key_with(layer, doc, content).hash(&mut hasher);
    [rect.left, rect.top, rect.right, rect.bottom].hash(&mut hasher);
    hasher.finish()
}

/// The grid blocks meeting `want`, clipped to `canvas`, row by row.
fn block_rects(want: PsdRect, canvas: PsdRect) -> Vec<PsdRect> {
    let (bx0, by0) = (
        want.left.div_euclid(PASS_BLOCK),
        want.top.div_euclid(PASS_BLOCK),
    );
    let (bx1, by1) = (
        (want.right - 1).div_euclid(PASS_BLOCK),
        (want.bottom - 1).div_euclid(PASS_BLOCK),
    );
    (by0..=by1)
        .flat_map(|by| (bx0..=bx1).map(move |bx| (bx, by)))
        .filter_map(|(bx, by)| {
            PsdRect {
                top: by * PASS_BLOCK,
                left: bx * PASS_BLOCK,
                bottom: (by + 1) * PASS_BLOCK,
                right: (bx + 1) * PASS_BLOCK,
            }
            .intersect(canvas)
        })
        .collect()
}

/// Where the layer's passes can land: its rectangle grown by the reach, or
/// the whole canvas for generated content (a fill covers the canvas whatever
/// its rectangle).
fn pass_extent(layer: &Layer, doc: &Document, effects: &LayerEffects) -> PsdRect {
    let canvas = canvas_rect(doc);
    if layer.has_adjustment_content() || layer.rect.is_empty() {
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
fn pass_count(effects: &LayerEffects) -> usize {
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
