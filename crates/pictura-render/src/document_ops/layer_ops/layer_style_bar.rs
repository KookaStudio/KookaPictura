//! The Layer Style dialog's control bar (#694): the fx menu's list commands,
//! each one rewrite of the layer's effects object, and the effect fields the
//! dialog's Make Default / Reset to Default store and restore.

use super::instances::{instances, put_instances};
use super::{effect_named, read_style, set_item, style_items, styleable, write_style, EFFECTS};
use crate::composite::desc_item;
use crate::layer_effects::repeat_list_key;
use pictura_codec::DescValue;
use pictura_core::Layer;

fn is_on(effect: &DescValue) -> bool {
    let flag = |key: &[u8]| matches!(desc_item(effect, key), Some(DescValue::Bool(true)));
    flag(b"enab") && flag(b"present")
}

fn switch_on(effect: &mut DescValue) -> bool {
    if is_on(effect) {
        return false;
    }
    let DescValue::Object { items, .. } = effect else {
        return false;
    };
    set_item(items, b"enab", DescValue::Bool(true));
    set_item(items, b"present", DescValue::Bool(true));
    true
}

/// Run an fx-menu list command on `layer`'s style: `showAll` switches the
/// master switch and every instance on, `deleteHidden` removes every instance
/// that is off, and `resetList` removes the off instances after each type's
/// first. False, changing nothing, when nothing applies, the action is
/// unknown, or the effects block does not parse (a legacy-only `lrFX` style
/// included); a repeatable type whose instances cannot be authored is skipped.
pub fn edit_layer_style_list(layer: &mut Layer, action: &str) -> bool {
    if !matches!(action, "showAll" | "deleteHidden" | "resetList")
        || !styleable(layer)
        || read_style(layer).is_none()
    {
        return false;
    }
    let mut top = style_items(layer);
    let mut changed = false;
    if action == "showAll" {
        let shown = top.iter().any(|(key, value)| {
            key.as_slice() == b"masterFXSwitch" && matches!(value, DescValue::Bool(true))
        });
        if !shown {
            set_item(&mut top, b"masterFXSwitch", DescValue::Bool(true));
            changed = true;
        }
    }
    for effect in EFFECTS {
        let list = repeat_list_key(effect.key);
        let values = if list.is_some() {
            match instances(layer, effect.name) {
                Some(values) => values,
                None => continue,
            }
        } else {
            top.iter()
                .filter(|(key, _)| key.as_slice() == effect.key)
                .map(|(_, value)| value.clone())
                .collect()
        };
        let count = values.len();
        let next: Vec<DescValue> = match action {
            "showAll" => values
                .into_iter()
                .map(|mut value| {
                    changed |= switch_on(&mut value);
                    value
                })
                .collect(),
            "deleteHidden" => values.into_iter().filter(is_on).collect(),
            _ => values
                .into_iter()
                .enumerate()
                .filter(|(index, value)| *index == 0 || is_on(value))
                .map(|(_, value)| value)
                .collect(),
        };
        if next.len() != count {
            changed = true;
        }
        if count > 0 {
            put_instances(&mut top, effect.key, list, next);
        }
    }
    if changed {
        write_style(layer, top);
    }
    changed
}

/// The names of `kind`'s fields (`"size"`, `"color"`, …), as the dialog keys
/// them after `"<effect>."`; empty for an unknown effect.
pub fn layer_style_field_names(kind: &str) -> Vec<&'static str> {
    effect_named(kind).map_or_else(Vec::new, |effect| {
        effect.fields.iter().map(|f| f.name).collect()
    })
}

/// CS6's factory value of `kind`'s `field`, the value a new effect starts at.
pub fn layer_style_field_default(kind: &str, field: &str) -> Option<f64> {
    effect_named(kind)?
        .fields
        .iter()
        .find(|f| f.name == field)
        .map(|f| f.default)
}

#[cfg(test)]
#[path = "layer_style_bar_tests.rs"]
mod tests;
