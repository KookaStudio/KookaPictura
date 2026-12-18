use super::{
    default_effect, effect_named, read_style, set_item, style_items, styleable, write_style,
};
use crate::composite::desc_item;
use crate::layer_effects::block::effects_block;
use crate::layer_effects::{repeat_list_key, MAX_STYLE_INSTANCES};
use pictura_codec::DescValue;
use pictura_core::Layer;

pub(super) fn effect_slot(group: &str) -> Option<(&str, usize)> {
    match group.split_once('#') {
        None => Some((group, 0)),
        Some((kind, suffix)) => {
            let index: usize = suffix.parse().ok()?;
            let effect = effect_named(kind)?;
            repeat_list_key(effect.key)?;
            (index > 0 && index < MAX_STYLE_INSTANCES).then_some((kind, index))
        }
    }
}

pub(super) fn effect_instance<'a>(
    top: &'a DescValue,
    key: &[u8],
    index: usize,
) -> Option<&'a DescValue> {
    if index == 0 {
        return desc_item(top, key);
    }
    let DescValue::List(extras) = desc_item(top, repeat_list_key(key)?)? else {
        return None;
    };
    extras.get(index - 1)
}

pub(super) fn replace_instance(
    items: &mut Vec<(Vec<u8>, DescValue)>,
    key: &[u8],
    index: usize,
    value: DescValue,
) -> bool {
    if index == 0 {
        set_item(items, key, value);
        return true;
    }
    let Some(list) = repeat_list_key(key) else {
        return false;
    };
    let Some((_, DescValue::List(extras))) = items.iter_mut().find(|(k, _)| k.as_slice() == list)
    else {
        return false;
    };
    let Some(slot) = extras.get_mut(index - 1) else {
        return false;
    };
    *slot = value;
    true
}

/// A repeatable type's instances in order, or `None` when authoring them would
/// alter data Pictura cannot read.
pub(super) fn instances(layer: &Layer, kind: &str) -> Option<Vec<DescValue>> {
    let effect = effect_named(kind)?;
    let list = repeat_list_key(effect.key)?;
    if !styleable(layer) {
        return None;
    }
    let Some(top) = read_style(layer) else {
        return (layer.extra_block(b"lrFX").is_none() && effects_block(layer).is_none())
            .then(Vec::new);
    };
    let mut values = Vec::new();
    if let Some(first) = desc_item(&top, effect.key) {
        values.push(first.clone());
    }
    if let Some(extra) = desc_item(&top, list) {
        match extra {
            DescValue::List(extra) if !values.is_empty() && extra.len() < MAX_STYLE_INSTANCES => {
                values.extend(extra.iter().cloned());
            }
            _ => return None,
        }
    }
    values.iter().all(|v| {
        matches!(v, DescValue::Object { class_id, .. } if class_id.as_slice() == effect.key)
    }).then_some(values)
}

/// Number of stored rows, or -1 when repeat authoring would alter unsupported data.
pub fn layer_style_instance_count(layer: &Layer, kind: &str) -> i32 {
    instances(layer, kind).map_or(-1, |values| values.len() as i32)
}

pub fn edit_layer_style_instances(
    layer: &mut Layer,
    kind: &str,
    index: usize,
    action: &str,
) -> bool {
    let Some(effect) = effect_named(kind) else {
        return false;
    };
    let Some(list) = repeat_list_key(effect.key) else {
        return false;
    };
    let Some(mut values) = instances(layer, kind) else {
        return false;
    };
    match action {
        "add" if values.len() < MAX_STYLE_INSTANCES => {
            let mut instance = values
                .get(index)
                .cloned()
                .unwrap_or_else(|| default_effect(effect));
            let DescValue::Object { items, .. } = &mut instance else {
                return false;
            };
            set_item(items, b"enab", DescValue::Bool(true));
            set_item(items, b"present", DescValue::Bool(true));
            values.push(instance);
        }
        "up" if index > 0 && index < values.len() => values.swap(index, index - 1),
        "down" if index < values.len().saturating_sub(1) => values.swap(index, index + 1),
        "delete" if index < values.len() => {
            values.remove(index);
        }
        _ => return false,
    }
    let mut top = style_items(layer);
    put_instances(&mut top, effect.key, Some(list), values);
    write_style(layer, top);
    true
}

/// Replace a type's items in the effects object with `values`: the first as the
/// type's own item, the rest in its `list` (repeatable types only). The type
/// keeps its place among the other effects; no values removes it.
pub(super) fn put_instances(
    top: &mut Vec<(Vec<u8>, DescValue)>,
    key: &[u8],
    list: Option<&[u8]>,
    values: Vec<DescValue>,
) {
    let at = top.iter().position(|(k, _)| k.as_slice() == key);
    top.retain(|(k, _)| k.as_slice() != key && Some(k.as_slice()) != list);
    let mut values = values.into_iter();
    if let Some(first) = values.next() {
        let at = at.unwrap_or(top.len()).min(top.len());
        top.insert(at, (key.to_vec(), first));
        let extra: Vec<_> = values.collect();
        if let (Some(list), false) = (list, extra.is_empty()) {
            top.insert(at + 1, (list.to_vec(), DescValue::List(extra)));
        }
    }
}
