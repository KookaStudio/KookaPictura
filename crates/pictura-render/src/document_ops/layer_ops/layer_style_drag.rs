//! Dragging layer effects between layers (#692): one effect row, or a layer's
//! whole Effects bar, moved or (`Alt`) copied onto another layer. Blending
//! Options never travel with a drag; Copy / Paste Layer Style carries those.

use super::*;

fn is_style_block(key: &[u8; 4]) -> bool {
    matches!(key, b"lfx2" | b"lmfx" | b"lrFX")
}

/// Where a dragged effect of `kind` lands on `target`: `Some(None)` replaces
/// (or creates) its first instance; `Some(Some(n))` appends instance `n`, as a
/// repeatable type the target already shows gains another (Stroke 1, Stroke 2,
/// ...); `None` when the type already has its maximum number of instances.
fn landing(target: &Layer, kind: &str, key: &[u8]) -> Option<Option<usize>> {
    let shown = layer_style_value(target, &format!("{kind}.exists")) == Some(1.0);
    if !shown || crate::layer_effects::repeat_list_key(key).is_none() {
        return Some(None);
    }
    match usize::try_from(layer_style_instance_count(target, kind)) {
        Err(_) => Some(None),
        Ok(n) if n < crate::layer_effects::MAX_STYLE_INSTANCES => Some(Some(n)),
        Ok(_) => None,
    }
}

/// Whether [`move_layer_effects`] would apply, so hovering and dropping agree.
pub fn can_move_layer_effects(
    doc: &Document,
    source: &str,
    effect: &str,
    target: &str,
    copy: bool,
) -> bool {
    plan(doc, source, effect, target, copy).is_some()
}

/// Move (or, with `copy`, copy) effects from the layer at `source` to the one
/// at `target`. `effect` is a panel effect key (`dropShadow`, `dropShadow#1`)
/// or empty for the whole Effects bar. One effect of a repeatable type the
/// target already shows is added as another instance; any other effect
/// replaces the target's effect of that type, or is added. The Effects bar
/// replaces the target's whole effect set. False, with the document untouched, when nothing applies.
///
/// ponytail: a source carrying only a legacy `lrFX` block drags as a whole
/// Effects bar but not one effect at a time.
pub fn move_layer_effects(
    doc: &mut Document,
    source: &str,
    effect: &str,
    target: &str,
    copy: bool,
) -> bool {
    let Some((moved, dst)) = plan(doc, source, effect, target, copy) else {
        return false;
    };
    if let Some(layer) = resolve_path_mut(doc, target) {
        *layer = dst;
    }
    if !copy {
        if let Some(layer) = resolve_path_mut(doc, source) {
            *layer = moved;
        }
    }
    true
}

/// The source layer without the dragged effects and the target layer with them.
/// `None` unless they are two different layers that can carry a style, the
/// target (and the source, for a move) is free of Lock All, the source carries
/// the dragged effect, the target has room for it, and a copy changes the target.
fn plan(
    doc: &Document,
    source: &str,
    effect: &str,
    target: &str,
    copy: bool,
) -> Option<(Layer, Layer)> {
    if source == target {
        return None;
    }
    let before = resolve_path(doc, target).filter(|l| styleable(l) && !l.lock.is_all())?;
    let src = resolve_path(doc, source).filter(|l| styleable(l) && (copy || !l.lock.is_all()))?;
    let (mut moved, mut dst) = (src.clone(), before.clone());
    if effect.is_empty() {
        let blocks: Vec<LayerBlock> = src
            .extra_blocks()
            .iter()
            .filter(|b| is_style_block(&b.key))
            .cloned()
            .collect();
        if blocks.is_empty() {
            return None;
        }
        pictura_codec::edit_layer(&mut dst, |parts| {
            parts.extra_blocks.retain(|b| !is_style_block(&b.key));
            parts.extra_blocks.extend(blocks);
        });
        pictura_codec::edit_layer(&mut moved, |parts| {
            parts.extra_blocks.retain(|b| !is_style_block(&b.key));
        });
    } else {
        let (kind, index) = effect_slot(effect)?;
        let def = effect_named(kind)?;
        let value = effect_instance(&read_style(src)?, def.key, index)?.clone();
        if !remove_instance(&mut moved, kind, def.key, index) {
            return None;
        }
        let slot = landing(&dst, kind, def.key)?;
        if slot.is_some() && !edit_layer_style_instances(&mut dst, kind, 0, "add") {
            return None;
        }
        let mut items = style_items(&dst);
        if !replace_instance(&mut items, def.key, slot.unwrap_or(0), value) {
            return None;
        }
        write_style(&mut dst, items);
    }
    // Only the style blocks can differ; comparing them skips the pixels.
    (!copy || dst.extra_blocks() != before.extra_blocks()).then_some((moved, dst))
}

/// Delete instance `index` of `kind` from `layer`; a later instance of a
/// repeatable type moves up to close the gap.
fn remove_instance(layer: &mut Layer, kind: &str, key: &[u8], index: usize) -> bool {
    if crate::layer_effects::repeat_list_key(key).is_some() {
        return edit_layer_style_instances(layer, kind, index, "delete");
    }
    if index != 0 {
        return false;
    }
    let mut items = style_items(layer);
    items.retain(|(k, _)| k.as_slice() != key);
    write_style(layer, items);
    true
}

#[cfg(test)]
#[path = "layer_style_drag_tests.rs"]
mod tests;
