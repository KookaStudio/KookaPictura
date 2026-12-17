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

/// Whether [`move_layer_effects`] can apply: two different layers that can
/// carry a style, a target without Lock All (nor a source, for a move), a
/// source that carries the dragged effect, and room on the target for another
/// instance of a repeatable type.
pub fn can_move_layer_effects(
    doc: &Document,
    source: &str,
    effect: &str,
    target: &str,
    copy: bool,
) -> bool {
    if source == target || is_background(doc, source) || is_background(doc, target) {
        return false;
    }
    let takes = |l: &&Layer| styleable(l) && !l.lock.is_all();
    let Some(dst) = resolve_path(doc, target).filter(takes) else {
        return false;
    };
    let Some(src) = resolve_path(doc, source).filter(|l| styleable(l) && (copy || takes(l))) else {
        return false;
    };
    if effect.is_empty() {
        return src.extra_blocks().iter().any(|b| is_style_block(&b.key));
    }
    effect_slot(effect)
        .and_then(|(kind, index)| Some((kind, effect_named(kind)?, index)))
        .zip(read_style(src))
        .is_some_and(|((kind, def, index), top)| {
            effect_instance(&top, def.key, index).is_some() && landing(dst, kind, def.key).is_some()
        })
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
    if !can_move_layer_effects(doc, source, effect, target, copy) {
        return false;
    }
    let (Some(src), Some(mut dst)) = (
        resolve_path(doc, source).cloned(),
        resolve_path(doc, target).cloned(),
    ) else {
        return false;
    };
    let mut moved = src.clone();
    if effect.is_empty() {
        let blocks: Vec<LayerBlock> = src
            .extra_blocks()
            .iter()
            .filter(|b| is_style_block(&b.key))
            .cloned()
            .collect();
        if blocks.is_empty() {
            return false;
        }
        pictura_codec::edit_layer(&mut dst, |parts| {
            parts.extra_blocks.retain(|b| !is_style_block(&b.key));
            parts.extra_blocks.extend(blocks);
        });
        pictura_codec::edit_layer(&mut moved, |parts| {
            parts.extra_blocks.retain(|b| !is_style_block(&b.key));
        });
    } else {
        let Some((kind, index)) = effect_slot(effect) else {
            return false;
        };
        let Some(def) = effect_named(kind) else {
            return false;
        };
        let Some(value) =
            read_style(&src).and_then(|top| effect_instance(&top, def.key, index).cloned())
        else {
            return false;
        };
        if !remove_instance(&mut moved, kind, def.key, index) {
            return false;
        }
        match landing(&dst, kind, def.key) {
            None => return false,
            Some(None) => {
                let mut items = style_items(&dst);
                set_item(&mut items, def.key, value);
                write_style(&mut dst, items);
            }
            Some(Some(n)) => {
                if !edit_layer_style_instances(&mut dst, kind, 0, "add") {
                    return false;
                }
                let mut items = style_items(&dst);
                if !replace_instance(&mut items, def.key, n, value) {
                    return false;
                }
                write_style(&mut dst, items);
            }
        }
    }
    let target_changed = resolve_path(doc, target) != Some(&dst);
    if copy && !target_changed {
        return false;
    }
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
