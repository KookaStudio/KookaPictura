//! Style presets: effects (`Lefx`) plus optional Blending Options
//! (`blendOptions`), and the typed view of the published Blending Options
//! object.

use super::key_bytes;
use crate::action_descriptor::{
    ActionClass, ActionDescriptor, ActionKey, ActionReferenceItem, ActionValue, ReferenceForm,
    ReferenceValue,
};
use crate::smart_object::{blend_mode_descriptor_key, blend_mode_from_descriptor};
use pictura_core::{BlendIf, BlendMode, Knockout};

/// One style preset's two descriptors.
#[derive(Debug, Clone, PartialEq)]
pub struct Style {
    pub effects: Option<ActionDescriptor>,
    pub blend_options: Option<ActionDescriptor>,
}

/// The typed Blending Options of a style preset. Defaults are CS6's layer
/// defaults.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct StyleBlendOptions {
    pub mode: BlendMode,
    pub opacity: u8,
    pub fill_opacity: u8,
    pub knockout: Knockout,
    pub blend_clipped: bool,
    pub blend_interior: bool,
    pub transparency_shapes: bool,
    pub layer_mask_hides_effects: bool,
    pub vector_mask_hides_effects: bool,
    pub blend_if: BlendIf,
    pub restricted_channels: Vec<u32>,
}

impl Default for StyleBlendOptions {
    fn default() -> Self {
        Self {
            mode: BlendMode::Normal,
            opacity: 100,
            fill_opacity: 100,
            knockout: Knockout::None,
            blend_clipped: true,
            blend_interior: false,
            transparency_shapes: true,
            layer_mask_hides_effects: false,
            vector_mask_hides_effects: false,
            blend_if: full_blend_if(),
            restricted_channels: Vec::new(),
        }
    }
}

fn full_blend_if() -> BlendIf {
    BlendIf {
        composite_source: (0, 65535),
        composite_dest: (0, 65535),
        channel_ranges: Vec::new(),
    }
}

fn item<'a>(desc: &'a ActionDescriptor, key: &[u8]) -> Option<&'a ActionValue> {
    desc.items
        .iter()
        .find_map(|(id, value)| (key_bytes(id) == key).then_some(value))
}

fn key(bytes: &[u8]) -> ActionKey {
    match <[u8; 4]>::try_from(bytes) {
        Ok(code) => ActionKey::Code(code),
        Err(_) => ActionKey::String(bytes.to_vec()),
    }
}

fn code(key: &[u8; 4]) -> ActionKey {
    ActionKey::Code(*key)
}

fn string(key: &str) -> ActionKey {
    ActionKey::String(key.as_bytes().to_vec())
}

fn enum_value(kind: &[u8], value: &[u8]) -> ActionValue {
    ActionValue::Enumerated {
        kind: key(kind),
        value: key(value),
    }
}

fn percent(value: u8) -> ActionValue {
    ActionValue::UnitFloat {
        unit: *b"#Prc",
        value: f64::from(value.min(100)),
    }
}

fn percent_value(value: Option<&ActionValue>) -> Option<u8> {
    match value? {
        ActionValue::UnitFloat { unit, value } if unit == b"#Prc" && value.is_finite() => {
            Some(value.round().clamp(0.0, 100.0) as u8)
        }
        _ => None,
    }
}

fn bool_value(value: Option<&ActionValue>, default: bool) -> bool {
    match value {
        Some(ActionValue::Boolean(value)) => *value,
        _ => default,
    }
}

fn channel_from_key(bytes: &[u8]) -> Option<Channel> {
    Some(match bytes {
        b"Cmps" | b"Gry " => Channel::Composite,
        b"Rd  " => Channel::Index(0),
        b"Grn " => Channel::Index(1),
        b"Bl  " => Channel::Index(2),
        _ => return None,
    })
}

#[derive(Clone, Copy, PartialEq, Eq)]
enum Channel {
    Composite,
    Index(usize),
}

fn channel_key(channel: Channel) -> ActionKey {
    match channel {
        Channel::Composite => code(b"Cmps"),
        Channel::Index(0) => code(b"Rd  "),
        Channel::Index(1) => code(b"Grn "),
        Channel::Index(2) => code(b"Bl  "),
        Channel::Index(_) => code(b"    "),
    }
}

fn parse_channel_ref(value: Option<&ActionValue>) -> Option<Channel> {
    match value? {
        ActionValue::Reference(items) => items.iter().find_map(|item| {
            (item.form == ReferenceForm::Enumerated)
                .then_some(&item.value)
                .and_then(|value| match value {
                    ReferenceValue::Key(value) => channel_from_key(key_bytes(value)),
                    _ => None,
                })
        }),
        ActionValue::Enumerated { value, .. } => channel_from_key(key_bytes(value)),
        _ => None,
    }
}

fn range_byte(desc: &ActionDescriptor, key: &[u8]) -> Option<u8> {
    match item(desc, key)? {
        ActionValue::Integer(value) if (0..=255).contains(value) => Some(*value as u8),
        ActionValue::Double(value) | ActionValue::UnitFloat { value, .. }
            if value.is_finite() && (0.0..=255.0).contains(value) =>
        {
            Some(value.round() as u8)
        }
        _ => None,
    }
}

fn parse_blend_if(desc: &ActionDescriptor) -> BlendIf {
    let mut view = full_blend_if();
    let Some(ActionValue::List(ranges)) = item(desc, b"Blnd") else {
        return view;
    };
    for range in ranges {
        let ActionValue::Descriptor(range) = range else {
            continue;
        };
        let Some(channel) = parse_channel_ref(item(range, b"Chnl")) else {
            continue;
        };
        let Some(bytes) = [
            b"SrcB", b"Srcl", b"SrcW", b"Srcm", b"DstB", b"Dstl", b"DstW", b"Dstt",
        ]
        .map(|key| range_byte(range, key))
        .into_iter()
        .collect::<Option<Vec<u8>>>() else {
            continue;
        };
        let Ok([src_b, src_l, src_w, src_m, dst_b, dst_l, dst_w, dst_m]) =
            <[u8; 8]>::try_from(bytes)
        else {
            continue;
        };
        let source = (
            u16::from_be_bytes([src_b, src_l]),
            u16::from_be_bytes([src_w, src_m]),
        );
        let dest = (
            u16::from_be_bytes([dst_b, dst_l]),
            u16::from_be_bytes([dst_w, dst_m]),
        );
        match channel {
            Channel::Composite => {
                view.composite_source = source;
                view.composite_dest = dest;
            }
            Channel::Index(index) => {
                view.channel_ranges
                    .resize(index + 1, ((0, 65535), (0, 65535)));
                view.channel_ranges[index] = (source, dest);
            }
        }
    }
    view
}

fn parse_restricted_channels(desc: &ActionDescriptor) -> Vec<u32> {
    let Some(ActionValue::List(values)) = item(desc, b"channelRestrictions") else {
        return Vec::new();
    };
    let mut channels: Vec<u32> = values
        .iter()
        .filter_map(|value| match value {
            ActionValue::Enumerated { value, .. } => match channel_from_key(key_bytes(value)) {
                Some(Channel::Index(index)) => Some(index as u32),
                _ => None,
            },
            _ => None,
        })
        .collect();
    channels.sort_unstable();
    channels.dedup();
    channels
}

impl StyleBlendOptions {
    /// Read a `blendOptions` descriptor into the typed view, defaulting absent
    /// or malformed fields to CS6's layer defaults.
    pub fn from_descriptor(desc: &ActionDescriptor) -> Self {
        let mut out = Self::default();
        if let Some(ActionValue::Enumerated { value, .. }) = item(desc, b"Md  ") {
            if let Some(mode) = blend_mode_from_descriptor(key_bytes(value)) {
                if mode != BlendMode::PassThrough {
                    out.mode = mode;
                }
            }
        }
        if let Some(value) = percent_value(item(desc, b"Opct")) {
            out.opacity = value;
        }
        if let Some(value) = percent_value(item(desc, b"fillOpacity")) {
            out.fill_opacity = value;
        }
        if let Some(ActionValue::Enumerated { value, .. }) = item(desc, b"knockout") {
            out.knockout = match key_bytes(value) {
                b"None" | b"none" => Knockout::None,
                b"shallow" => Knockout::Shallow,
                b"deep" => Knockout::Deep,
                _ => out.knockout,
            };
        }
        out.blend_clipped = bool_value(item(desc, b"blendClipped"), out.blend_clipped);
        out.blend_interior = bool_value(item(desc, b"blendInterior"), out.blend_interior);
        out.transparency_shapes = bool_value(
            item(desc, b"transparencyShapesLayer"),
            out.transparency_shapes,
        );
        out.layer_mask_hides_effects = bool_value(
            item(desc, b"layerMaskAsGlobalMask"),
            out.layer_mask_hides_effects,
        );
        out.vector_mask_hides_effects = bool_value(
            item(desc, b"vectorMaskAsGlobalMask"),
            out.vector_mask_hides_effects,
        );
        out.blend_if = parse_blend_if(desc);
        out.restricted_channels = parse_restricted_channels(desc);
        out
    }

    /// Write the complete Blending Options descriptor in a deterministic order.
    pub fn to_descriptor(&self) -> ActionDescriptor {
        let mut items = vec![
            (
                code(b"Md  "),
                enum_value(b"BlnM", blend_mode_descriptor_key(self.mode)),
            ),
            (code(b"Opct"), percent(self.opacity)),
            (string("fillOpacity"), percent(self.fill_opacity)),
            (
                string("knockout"),
                match self.knockout {
                    Knockout::None => enum_value(b"knockout", b"None"),
                    Knockout::Shallow => enum_value(b"knockout", b"shallow"),
                    Knockout::Deep => enum_value(b"knockout", b"deep"),
                },
            ),
            (
                string("blendClipped"),
                ActionValue::Boolean(self.blend_clipped),
            ),
            (
                string("blendInterior"),
                ActionValue::Boolean(self.blend_interior),
            ),
            (
                string("transparencyShapesLayer"),
                ActionValue::Boolean(self.transparency_shapes),
            ),
            (
                string("layerMaskAsGlobalMask"),
                ActionValue::Boolean(self.layer_mask_hides_effects),
            ),
            (
                string("vectorMaskAsGlobalMask"),
                ActionValue::Boolean(self.vector_mask_hides_effects),
            ),
        ];
        let mut ranges = Vec::new();
        let full = ((0u16, 65535u16), (0u16, 65535u16));
        if (self.blend_if.composite_source, self.blend_if.composite_dest) != full {
            ranges.push(blend_range(
                Channel::Composite,
                self.blend_if.composite_source,
                self.blend_if.composite_dest,
            ));
        }
        for (index, (source, dest)) in self.blend_if.channel_ranges.iter().enumerate().take(3) {
            if (*source, *dest) != full {
                ranges.push(blend_range(Channel::Index(index), *source, *dest));
            }
        }
        if !ranges.is_empty() {
            items.push((code(b"Blnd"), ActionValue::List(ranges)));
        }
        if !self.restricted_channels.is_empty() {
            let mut channels: Vec<u32> = self
                .restricted_channels
                .iter()
                .copied()
                .filter(|channel| *channel <= 2)
                .collect();
            channels.sort_unstable();
            channels.dedup();
            items.push((
                string("channelRestrictions"),
                ActionValue::List(
                    channels
                        .into_iter()
                        .map(|channel| {
                            enum_value(
                                b"Chnl",
                                key_bytes(&channel_key(Channel::Index(channel as usize))),
                            )
                        })
                        .collect(),
                ),
            ));
        }
        ActionDescriptor {
            name: String::new(),
            class: ActionClass {
                name: String::new(),
                id: string("blendOptions"),
            },
            items,
        }
    }
}

fn blend_range(channel: Channel, source: (u16, u16), dest: (u16, u16)) -> ActionValue {
    let [src_b, src_l] = source.0.to_be_bytes();
    let [src_w, src_m] = source.1.to_be_bytes();
    let [dst_b, dst_l] = dest.0.to_be_bytes();
    let [dst_w, dst_m] = dest.1.to_be_bytes();
    let reference = ActionValue::Reference(vec![ActionReferenceItem {
        form: ReferenceForm::Enumerated,
        class: ActionClass {
            name: String::new(),
            id: code(b"Chnl"),
        },
        key: Some(code(b"Chnl")),
        value: ReferenceValue::Key(channel_key(channel)),
    }]);
    let integer = |value: u8| ActionValue::Integer(i32::from(value));
    ActionValue::Descriptor(Box::new(ActionDescriptor {
        name: String::new(),
        class: ActionClass {
            name: String::new(),
            id: code(b"Blnd"),
        },
        items: vec![
            (code(b"Chnl"), reference),
            (code(b"SrcB"), integer(src_b)),
            (code(b"Srcl"), integer(src_l)),
            (code(b"SrcW"), integer(src_w)),
            (code(b"Srcm"), integer(src_m)),
            (code(b"DstB"), integer(dst_b)),
            (code(b"Dstl"), integer(dst_l)),
            (code(b"DstW"), integer(dst_w)),
            (code(b"Dstt"), integer(dst_m)),
        ],
    }))
}
