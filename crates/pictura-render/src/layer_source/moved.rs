//! Effect passes that follow a moved layer (#1956).
//!
//! A plain pixel layer whose effects read no document position builds the
//! same passes at any origin, shifted, as long as nothing it reads or writes
//! meets the canvas edge (every effect clips its source to the canvas). Such
//! passes are keyed without the origin, tagged with the origin they were built
//! at, and replayed at another origin shifted by the offset.

use std::collections::hash_map::DefaultHasher;
use std::hash::{Hash, Hasher};
use std::sync::Arc;

use pictura_core::{Document, Layer, PsdRect};

use super::{key, pass_key_with, LayerPasses};
use crate::layer_effects::{build_reach, translation_invariant, EffectPass, LayerEffects};

pub(super) fn shift(rect: PsdRect, dx: i32, dy: i32) -> PsdRect {
    PsdRect {
        top: rect.top.saturating_add(dy),
        left: rect.left.saturating_add(dx),
        bottom: rect.bottom.saturating_add(dy),
        right: rect.right.saturating_add(dx),
    }
}

/// `passes` tagged with the origin `layer` is at while they are built.
pub(super) fn tagged(mut passes: LayerPasses, layer: &Layer) -> LayerPasses {
    passes.origin = key::origin(layer);
    passes
}

/// `passes` as they fall with the layer at `origin`: the same value when they
/// were built there, else a copy shifted by the offset sharing every plane.
pub(super) fn placed(passes: Arc<LayerPasses>, origin: [i32; 2]) -> Arc<LayerPasses> {
    if passes.origin == origin {
        return passes;
    }
    let (dx, dy) = (origin[0] - passes.origin[0], origin[1] - passes.origin[1]);
    Arc::new(translated(&passes, dx, dy))
}

fn translated(passes: &LayerPasses, dx: i32, dy: i32) -> LayerPasses {
    let group = |group: &[EffectPass]| -> Vec<EffectPass> {
        group
            .iter()
            .map(|pass| EffectPass {
                rect: shift(pass.rect, dx, dy),
                ..pass.clone()
            })
            .collect()
    };
    LayerPasses {
        below: group(&passes.below),
        fold: group(&passes.fold),
        above: group(&passes.above),
        blocks: passes
            .blocks
            .iter()
            .map(|block| Arc::new(translated(block, dx, dy)))
            .collect(),
        origin: [passes.origin[0] + dx, passes.origin[1] + dy],
    }
}

/// Whether a pass over `rect`, which reads and writes within `rect` grown by
/// the effects' reach, meets no canvas edge.
pub(super) fn inside_canvas(rect: PsdRect, effects: &LayerEffects, doc: &Document) -> bool {
    let grown = rect.grow(build_reach(effects, doc));
    grown.left >= 0
        && grown.top >= 0
        && i64::from(grown.right) <= i64::from(doc.width)
        && i64::from(grown.bottom) <= i64::from(doc.height)
        && !grown.is_empty()
}

/// The key of `layer`'s whole-layer passes: position-free when its effects
/// read no document position and its grown rectangle lies inside the canvas,
/// else the absolute key.
pub(super) fn whole_pass_key(layer: &Layer, doc: &Document, effects: &LayerEffects) -> u64 {
    if translation_invariant(layer, effects) && inside_canvas(layer.rect, effects, doc) {
        let mut hasher = DefaultHasher::new();
        b"moved".hash(&mut hasher);
        pass_key_with(layer, doc, key::relative_content_key(layer, doc)).hash(&mut hasher);
        hasher.finish()
    } else {
        super::pass_key_hash(layer, doc)
    }
}
