//! The layer's effects descriptor, read and written in one place.
//!
//! In memory a repeatable effect keeps its first instance under the plain class
//! key (`IrSh`, `FrFX`, …) and any further ones, in order, in the Pictura list
//! named by [`repeat_list_key`]. On disk Photoshop CC's layout is used: a style
//! with no repeated type stores `lfx2`; a style with one stores `lmfx`, where
//! every repeatable type present is a `*Multi` list. ag-psd writes one block or
//! the other, never both, and psd-tools reads `lfx2` first, so writing both
//! would hide the extra instances. An `lfx2` carrying the Pictura lists (saved
//! before `lmfx` was written) still reads as is.

use super::repeat_list_key;
use pictura_codec::DescValue;
use pictura_core::{Layer, LayerBlock};

pub(crate) type Items = Vec<(Vec<u8>, DescValue)>;

/// The repeatable effect class keys and their `lmfx` list keys.
const MULTI: [(&[u8], &[u8]); 5] = [
    (b"DrSh", b"dropShadowMulti"),
    (b"IrSh", b"innerShadowMulti"),
    (b"SoFi", b"solidFillMulti"),
    (b"GrFl", b"gradientFillMulti"),
    (b"FrFX", b"frameFXMulti"),
];

/// `lmfx`'s count of effects, which `lfx2` does not carry.
const MODIFYING_COUNT: &[u8] = b"numModifyingFX";

fn plain_of_multi(multi: &[u8]) -> Option<&'static [u8]> {
    MULTI.iter().find(|(_, m)| *m == multi).map(|(p, _)| *p)
}

fn multi_of_plain(plain: &[u8]) -> Option<&'static [u8]> {
    MULTI.iter().find(|(p, _)| *p == plain).map(|(_, m)| *m)
}

fn plain_of_extras(list: &[u8]) -> Option<&'static [u8]> {
    MULTI
        .iter()
        .map(|(p, _)| *p)
        .find(|p| repeat_list_key(p) == Some(list))
}

/// Whether `key` names an object-based effects block.
pub(crate) fn is_effects_key(key: &[u8; 4]) -> bool {
    matches!(key, b"lfx2" | b"lmfx")
}

/// The layer's effects block: `lmfx` when present, otherwise `lfx2`.
pub(crate) fn effects_block(layer: &Layer) -> Option<&LayerBlock> {
    layer
        .extra_block(b"lmfx")
        .or_else(|| layer.extra_block(b"lfx2"))
}

/// The layer's effects object in the in-memory form, or `None` for no block, a
/// short payload, a parse error or a non-object top level.
pub(crate) fn read_effects_object(layer: &Layer) -> Option<DescValue> {
    let block = effects_block(layer)?;
    if block.data.len() < 8 {
        return None;
    }
    let DescValue::Object {
        name,
        class_id,
        items,
    } = pictura_codec::read_descriptor(block.data.get(4..)?).ok()?
    else {
        return None;
    };
    if &block.key == b"lfx2" {
        return Some(DescValue::Object {
            name,
            class_id,
            items,
        });
    }
    let mut expanded = Vec::with_capacity(items.len());
    for (key, value) in items {
        match (plain_of_multi(&key), value) {
            (Some(plain), DescValue::List(list)) => {
                let mut list = list.into_iter();
                if let Some(first) = list.next() {
                    expanded.push((plain.to_vec(), first));
                    let extra: Vec<_> = list.collect();
                    match repeat_list_key(plain) {
                        Some(extras) if !extra.is_empty() => {
                            expanded.push((extras.to_vec(), DescValue::List(extra)));
                        }
                        _ => {}
                    }
                }
            }
            (None, _) if key.as_slice() == MODIFYING_COUNT => {}
            (_, value) => expanded.push((key, value)),
        }
    }
    Some(DescValue::Object {
        name,
        class_id,
        items: expanded,
    })
}

/// Whether some repeatable type in `items` has more than one instance.
fn repeated(items: &Items) -> bool {
    items.iter().any(|(k, v)| {
        plain_of_extras(k).is_some() && matches!(v, DescValue::List(list) if !list.is_empty())
    })
}

/// Replace the layer's effects block with `items`, dropping it when no effect
/// is left. A repeated type selects `lmfx`; otherwise `lfx2`. The block keeps
/// the place of the one it replaces.
pub(crate) fn write_effects_object(layer: &mut Layer, items: Items) {
    let has_effects = items
        .iter()
        .any(|(k, _)| !matches!(k.as_slice(), b"Scl " | b"masterFXSwitch"));
    let at = layer
        .extra_blocks()
        .iter()
        .position(|b| is_effects_key(&b.key));
    pictura_codec::edit_layer(layer, |parts| {
        parts.extra_blocks.retain(|b| !is_effects_key(&b.key))
    });
    if !has_effects {
        return;
    }
    let (key, items) = if repeated(&items) {
        (*b"lmfx", collapse(items))
    } else {
        let items = items
            .into_iter()
            .filter(|(k, _)| plain_of_extras(k).is_none())
            .collect();
        (*b"lfx2", items)
    };
    let mut data = 0u32.to_be_bytes().to_vec();
    data.extend_from_slice(&pictura_codec::write_descriptor(&DescValue::Object {
        name: String::new(),
        class_id: b"null".to_vec(),
        items,
    }));
    let block = LayerBlock {
        key,
        data: data.into(),
    };
    pictura_codec::edit_layer(layer, |parts| match at {
        Some(i) if i <= parts.extra_blocks.len() => parts.extra_blocks.insert(i, block),
        _ => parts.extra_blocks.push(block),
    });
}

/// Fold each repeatable type's first instance and its Pictura extras into one
/// `*Multi` list, placed where the first instance was. Extras without a first
/// instance are dropped, as the in-memory form never produces them.
fn collapse(items: Items) -> Items {
    let mut extras: Vec<(&'static [u8], Vec<DescValue>)> = Vec::new();
    let mut rest = Vec::with_capacity(items.len());
    for (key, value) in items {
        match (plain_of_extras(&key), value) {
            (Some(plain), DescValue::List(list)) => extras.push((plain, list)),
            (Some(_), _) => {}
            (None, value) => rest.push((key, value)),
        }
    }
    rest.into_iter()
        .map(|(key, value)| match multi_of_plain(&key) {
            Some(multi) => {
                let mut list = vec![value];
                if let Some(i) = extras.iter().position(|(p, _)| *p == key.as_slice()) {
                    list.extend(extras.swap_remove(i).1);
                }
                (multi.to_vec(), DescValue::List(list))
            }
            None => (key, value),
        })
        .collect()
}
