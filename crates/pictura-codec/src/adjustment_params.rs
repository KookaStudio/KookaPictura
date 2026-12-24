//! Typed access to PSD adjustment parameters. The caller supplies its Color Lookup
//! preset catalogue and handles the corresponding cube generation.

use crate::layer_content::basic::desc_item;
use crate::{decode_adjustment, DescValue};
use pictura_core::{Adjustment, AdjustmentData, BrightnessContrastParams, ChannelMixerParams};

pub(crate) mod fields;
mod schema;
use fields as loc;
use schema::{layout, note};

/// What a control looks like.
#[derive(Debug, Clone, PartialEq)]
pub enum ParamKind {
    Slider {
        min: f64,
        max: f64,
        decimals: u8,
        unit: &'static str,
    },
    Check,
    /// A menu whose index is the value.
    Choice(&'static [&'static str]),
    /// An RGB colour as `0xRRGGBB`.
    Color,
}

/// One control of an adjustment's Properties page.
#[derive(Debug, Clone, PartialEq)]
pub struct AdjustmentParam {
    pub key: String,
    pub label: String,
    pub kind: ParamKind,
    /// Index into [`AdjustmentEditor::groups`]; `None` shows in every group.
    pub group: Option<usize>,
    pub value: f64,
    /// What the panel's Reset restores.
    pub default: f64,
}

/// An adjustment layer's Properties page.
#[derive(Debug, Clone, PartialEq)]
pub struct AdjustmentEditor {
    /// The adjustment's CS6 name ("Brightness/Contrast"), also used for the
    /// "Modify … Layer" history state.
    pub title: &'static str,
    /// A menu that switches which group's controls show (Color Balance's
    /// tones, Channel Mixer's output channel, Selective Color's colours).
    pub groups: Vec<&'static str>,
    pub params: Vec<AdjustmentParam>,
    /// The page carries the Curves editor (composite, red, green, blue).
    pub curves: bool,
    /// A line of explanation where there is nothing (or not everything) to edit.
    pub note: Option<&'static str>,
}

/// Where a parameter lives in its block.
#[derive(Debug, Clone, Copy)]
enum Field {
    I16(loc::Signed),
    U16(loc::Word),
    /// A `u16` holding the value times 100 (Levels' gamma).
    U16Hundredths(loc::Word),
    U32(loc::Dword),
    F32(loc::Real),
    /// A byte, 0 or 1.
    Flag(usize),
    /// Hue/Saturation's Colorize flag: byte 2, with Kooka's marker in byte 3
    /// so an all-zero colorization triple stays on while legacy Kooka files
    /// (flag 1 with no marker) remain relative.
    HueColorize(bool),
    /// Three `u16` colour components (Photo Filter v2).
    Rgb16([loc::Word; 3]),
    /// A descriptor `long` item, written when absent.
    DescLong(&'static [u8]),
    /// A descriptor `bool` item, written when absent.
    DescBool(&'static [u8]),
    /// A descriptor `RGBC` colour object (`Rd  `/`Grn `/`Bl  ` doubles,
    /// 0..1 as the Black & White decoder reads them), written when absent.
    DescColor(&'static [u8]),
    /// Selection rebuilds the embedded LUT from a caller-owned preset.
    Preset,
    /// Brightness/Contrast's Use Legacy: read from the decoded block, and
    /// switched by rebuilding it in its other form (`brit` or `CgEd`).
    BcLegacy(bool),
    Monochrome,
}

struct Spec {
    key: String,
    label: String,
    field: Field,
    kind: ParamKind,
    group: Option<usize>,
    default: f64,
}

fn read(data: &AdjustmentData, field: Field, presets: &[&str]) -> Option<f64> {
    let d = &data.data;
    Some(match field {
        Field::I16(at) => at.read(d)? as f64,
        Field::U16(at) => at.read(d)? as f64,
        Field::U16Hundredths(at) => at.read(d)? as f64 / 100.0,
        Field::U32(at) => at.read(d)? as f64,
        Field::F32(at) => at.read(d)? as f64,
        Field::Flag(at) => f64::from(u8::from(*d.get(at)? != 0)),
        Field::HueColorize(on) | Field::BcLegacy(on) => f64::from(u8::from(on)),
        Field::Rgb16(rgb) => {
            let [r, g, b] = rgb;
            f64::from(
                (u32::from(r.read(d)?) << 16)
                    | (u32::from(g.read(d)?) << 8)
                    | u32::from(b.read(d)?),
            )
        }
        Field::DescLong(key) | Field::DescBool(key) | Field::DescColor(key) => {
            let obj = crate::read_descriptor(d).ok()?;
            // A missing item reads as the spec's default, as the decoder does.
            match desc_item(&obj, key)? {
                DescValue::Long(n) => *n as f64,
                DescValue::Bool(b) => f64::from(u8::from(*b)),
                color @ DescValue::Object { .. } => {
                    let [r, g, b] = crate::layer_content::basic::decode_tint_color(color)?;
                    f64::from(u32::from_be_bytes([0, r, g, b]))
                }
                _ => return None,
            }
        }
        Field::Preset => preset_index(data, presets)? as f64,
        Field::Monochrome => f64::from(loc::MONOCHROME.read(d)?),
    })
}

fn write(data: &mut AdjustmentData, field: Field, value: f64) -> Option<()> {
    fn put(d: &mut [u8], at: usize, bytes: &[u8]) -> Option<()> {
        d.get_mut(at..at + bytes.len())?.copy_from_slice(bytes);
        Some(())
    }
    let d = &mut data.data;
    match field {
        Field::I16(at) => put(d, at.0, &(value.round() as i16).to_be_bytes()),
        Field::U16(at) => put(d, at.0, &(value.round().max(0.0) as u16).to_be_bytes()),
        Field::U16Hundredths(at) => put(
            d,
            at.0,
            &((value * 100.0).round().max(0.0) as u16).to_be_bytes(),
        ),
        Field::U32(at) => put(d, at.0, &(value.round().max(0.0) as u32).to_be_bytes()),
        Field::F32(at) => put(d, at.0, &(value as f32).to_be_bytes()),
        Field::Flag(at) => put(d, at, &[u8::from(value != 0.0)]),
        Field::HueColorize(_) => {
            let on = value != 0.0;
            put(d, loc::COLORIZE_FLAG, &[u8::from(on)])?;
            put(
                d,
                loc::COLORIZE_MARKER,
                &[if on { crate::HUE2_COLORIZE_MARKER } else { 0 }],
            )?;
            let [h, s, l] = loc::COLORIZE;
            if on && [h.read(d)?, s.read(d)?, l.read(d)?] == [0, 0, 0] {
                put(d, s.0, &25i16.to_be_bytes())?;
            }
            Some(())
        }
        Field::Rgb16(rgb) => {
            for (slot, shift) in rgb.into_iter().zip([16, 8, 0]) {
                put(
                    d,
                    slot.0,
                    &(((value as u32 >> shift) & 0xff) as u16).to_be_bytes(),
                )?;
            }
            Some(())
        }
        Field::DescLong(key) | Field::DescBool(key) | Field::DescColor(key) => {
            let mut obj = crate::read_descriptor(d).ok()?;
            let DescValue::Object { items, .. } = &mut obj else {
                return None;
            };
            let item = match field {
                Field::DescBool(_) => DescValue::Bool(value != 0.0),
                Field::DescColor(_) => {
                    let rgb = value as u32;
                    let c =
                        |shift: u32| DescValue::Double(f64::from((rgb >> shift) & 0xff) / 255.0);
                    DescValue::Object {
                        name: String::new(),
                        class_id: b"RGBC".to_vec(),
                        items: vec![
                            (b"Rd  ".to_vec(), c(16)),
                            (b"Grn ".to_vec(), c(8)),
                            (b"Bl  ".to_vec(), c(0)),
                        ],
                    }
                }
                _ => DescValue::Long(value.round() as i32),
            };
            match items.iter_mut().find(|(k, _)| k.as_slice() == key) {
                Some((_, slot)) => *slot = item,
                None => items.push((key.to_vec(), item)),
            }
            *d = crate::write_descriptor(&obj).into();
            Some(())
        }
        // These operations require a complete block rebuild.
        Field::Preset | Field::BcLegacy(_) | Field::Monochrome => None,
    }
}

/// Index of the stored Color Lookup name in the supplied catalogue.
pub fn preset_index(d: &AdjustmentData, presets: &[&str]) -> Option<usize> {
    let obj = crate::read_descriptor(d.data.get(2..)?).ok()?;
    let name = match desc_item(&obj, b"Nm  ")? {
        DescValue::Text(s) => s.as_str(),
        _ => return None,
    };
    presets.iter().position(|p| *p == name)
}

/// Describe the applicable parameters and their current values in display order.
pub fn describe(
    data: &AdjustmentData,
    cmyk: bool,
    presets: &'static [&'static str],
) -> Option<AdjustmentEditor> {
    let (title, groups, specs, curves, note) = match crate::decode_fill(data) {
        Some(pictura_core::FillContent::Solid(_)) => note("Solid Color")?,
        Some(pictura_core::FillContent::Gradient(_)) => note("Gradient Fill")?,
        Some(pictura_core::FillContent::Pattern(_)) => note("Pattern Fill")?,
        None => layout(data, &decode_adjustment(data)?, cmyk, presets)?,
    };
    let params = specs
        .into_iter()
        .map(|spec| AdjustmentParam {
            key: spec.key,
            label: spec.label,
            kind: spec.kind,
            group: spec.group,
            value: read(data, spec.field, presets).unwrap_or(spec.default),
            default: spec.default,
        })
        .collect();
    Some(AdjustmentEditor {
        title,
        groups,
        params,
        curves,
        note,
    })
}

/// A validated field edit or an operation requiring a caller-owned preset.
pub enum AdjustmentEdit {
    Block(AdjustmentData),
    Preset(usize),
}

/// Resolve a key against this block's schema and apply its range and storage rules.
pub fn edit(
    data: &AdjustmentData,
    key: &str,
    value: f64,
    cmyk: bool,
    presets: &'static [&'static str],
) -> Option<AdjustmentEdit> {
    let adjustment = decode_adjustment(data)?;
    let (_, _, specs, _, _) = layout(data, &adjustment, cmyk, presets)?;
    let spec = specs.into_iter().find(|s| s.key == key)?;
    let value = match spec.kind {
        ParamKind::Slider { min, max, .. } => value.clamp(min, max),
        ParamKind::Check => f64::from(u8::from(value != 0.0)),
        ParamKind::Choice(options) => value
            .round()
            .clamp(0.0, options.len().checked_sub(1)? as f64),
        ParamKind::Color => value.clamp(0.0, f64::from(0xff_ff_ffu32)),
    };
    let out = match (spec.field, adjustment) {
        (Field::Monochrome, Adjustment::ChannelMixer(p)) => {
            set_channel_mixer_monochrome(&p, value != 0.0)
        }
        (Field::Preset, _) => return Some(AdjustmentEdit::Preset(value as usize)),
        (Field::BcLegacy(_), Adjustment::BrightnessContrast(p)) => {
            let use_legacy = value != 0.0;
            if use_legacy == p.use_legacy {
                data.clone()
            } else {
                crate::encode_brightness_contrast_params(&BrightnessContrastParams {
                    use_legacy,
                    ..p
                })
            }
        }
        (field, _) => {
            let mut out = data.clone();
            write(&mut out, field, value)?;
            out
        }
    };
    decode_adjustment(&out).map(|_| AdjustmentEdit::Block(out))
}

fn set_channel_mixer_monochrome(params: &ChannelMixerParams, on: bool) -> AdjustmentData {
    let identity = params.red == [100.0, 0.0, 0.0]
        && params.green == [0.0, 100.0, 0.0]
        && params.blue == [0.0, 0.0, 100.0]
        && params.constant == [0.0, 0.0, 0.0];
    let red = if on && identity {
        [40.0, 40.0, 20.0]
    } else {
        params.red
    };
    crate::encode_channel_mixer(
        on,
        red,
        [0.0, 100.0, 0.0],
        [0.0, 0.0, 100.0],
        [params.constant[0], 0.0, 0.0],
    )
}

/// A Curves layer's points for `channel` (0 composite, 1 red, 2 green,
/// 3 blue, 4 black); an absent channel curve is the identity line.
pub fn curve_points(data: &AdjustmentData, channel: usize) -> Option<Vec<(u8, u8)>> {
    let Some(Adjustment::Curves(curves)) = decode_adjustment(data) else {
        return None;
    };
    let identity = || vec![(0, 0), (255, 255)];
    Some(match channel {
        0 => curves.points,
        1 => curves.red.unwrap_or_else(identity),
        2 => curves.green.unwrap_or_else(identity),
        3 => curves.blue.unwrap_or_else(identity),
        4 => curves.black.unwrap_or_else(identity),
        _ => return None,
    })
}

/// A Curves layer with `channel`'s points replaced (2..=14 increasing inputs or all 256 codes). An identity channel curve is dropped rather than
/// stored. `None` for another kind or invalid points.
pub fn set_curve_points(
    data: &AdjustmentData,
    channel: usize,
    points: &[(u8, u8)],
) -> Option<AdjustmentData> {
    let Some(Adjustment::Curves(mut curves)) = decode_adjustment(data) else {
        return None;
    };
    if (!(2..=14).contains(&points.len()) && points.len() != 256)
        || points.windows(2).any(|w| w[0].0 >= w[1].0)
    {
        return None;
    }
    let channel_curve = (points != [(0, 0), (255, 255)]).then(|| points.to_vec());
    match channel {
        0 => curves.points = points.to_vec(),
        1 => curves.red = channel_curve,
        2 => curves.green = channel_curve,
        3 => curves.blue = channel_curve,
        4 => curves.black = channel_curve,
        _ => return None,
    }
    let out = crate::layer_content::curves::encode_curves_params(&curves, Some(data));
    decode_adjustment(&out).map(|_| out)
}
