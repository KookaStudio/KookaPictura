//! Sampled brush tips from Brushes library rows.

use cxx_qt::CxxQtType;
use cxx_qt_lib::QString;
use pictura_codec::action_descriptor::{ActionClass, ActionDescriptor, ActionKey, ActionValue};
use pictura_codec::preset_library::{
    decode, encode_native, Brush, Format, Kind, Library, Payload, Preset,
};
use pictura_paint::bristle_preview::PreviewPose;
use pictura_paint::media_tip::{AirbrushTip, ErodibleShape, ErodibleTip, MediaTip};
use pictura_paint::stroke::SampledTip;
use pictura_paint::Stroke;
use pictura_paint::{BristleShape, BristleTip};
use std::hash::{DefaultHasher, Hash, Hasher};

use super::ffi::{BrushPresetOptions, PaintTip};
use super::PictureView;

pub(super) fn media_config(tip: &PaintTip) -> Option<MediaTip> {
    let percent = |value: i32| value.clamp(0, 100) as u8;
    match tip.media.kind {
        1 => Some(MediaTip::Erodible(ErodibleTip {
            shape: match tip.media.shape {
                1 => ErodibleShape::Flat,
                2 => ErodibleShape::Round,
                _ => ErodibleShape::Point,
            },
            softness: percent(tip.media.softness),
            wear: tip.media.wear as f32,
        })),
        2 => Some(MediaTip::Airbrush(AirbrushTip {
            distortion: percent(tip.media.distortion),
            granularity: percent(tip.media.granularity),
            spatter_size: percent(tip.media.spatter_size),
            spatter_amount: percent(tip.media.spatter_amount),
        })),
        _ => None,
    }
}

pub(super) fn brush_erodible_wear(view: &PictureView) -> f64 {
    let live = &view.rust().session.live;
    live.stroke_session()
        .and_then(|session| {
            session
                .stroke
                .as_ref()
                .or_else(|| session.mask_stroke.as_ref().map(|mask| &mask.stroke))
                .or_else(|| session.quick_mask.as_ref().map(|mask| &mask.stroke))
        })
        .and_then(Stroke::erodible_wear)
        .map_or(-1.0, f64::from)
}

/// Native Brushes library bytes for a new preset from the current tip. A
/// sampled selection reuses its stored coverage. A generated tip is rendered
/// before angle and roundness so those settings can be applied on selection. A
/// bristle tip keeps its settings instead of a picture of one dab.
pub(super) fn brush_preset_from_tip(
    name: &QString,
    tip: &PaintTip,
    options: &BrushPresetOptions,
    sampled: &[u8],
) -> Vec<u8> {
    let name = name.to_string();
    let name = name.trim();
    if name.is_empty() {
        return Vec::new();
    }
    let size = tip.diameter.clamp(1, 5000);
    let render_tip = || {
        let edge = size.min(2500);
        let mut cfg = super::imp::tip_config(tip);
        cfg.diameter = edge as u32;
        cfg.angle_deg = 0;
        cfg.roundness = 100;
        cfg.spacing = pictura_paint::spacing::SpacingMode::Fixed(100);
        cfg.scatter = 0;
        cfg.count = 1;
        cfg.size_jitter = 0;
        cfg.angle_jitter = 0;
        cfg.roundness_jitter = 0;
        cfg.dynamics = Default::default();
        cfg.media_tip = media_config(tip);
        let centre = pictura_paint::StrokeSample {
            x: edge as f32 / 2.0,
            y: edge as f32 / 2.0,
            pressure: 1.0,
        };
        let rgba = super::imp::white_preview(cfg, edge, edge, &[centre]);
        let coverage = rgba.as_chunks::<4>().0.iter().map(|px| px[3]).collect();
        (edge as u32, edge as u32, coverage)
    };
    let sampled_tip = if sampled.is_empty() {
        None
    } else {
        let Ok(mut parsed) = decode(Kind::Brushes, Format::Native, sampled) else {
            return Vec::new();
        };
        let Some(row) = parsed.library.entries.pop() else {
            return Vec::new();
        };
        match row.payload {
            Payload::Brush(brush) => Some((brush.width, brush.height, brush.coverage)),
            _ => return Vec::new(),
        }
    };
    let sampled_tip = sampled_tip.filter(|(_, _, mask)| mask.iter().any(|&value| value != 0));
    let bristle = super::imp::tip_config(tip)
        .bristle
        .filter(|_| sampled_tip.is_none());
    let mut tip_items = vec![
        (ActionKey::Code(*b"Spcn"), ActionValue::Integer(tip.spacing)),
        (ActionKey::Code(*b"Angl"), ActionValue::Integer(tip.angle)),
        (
            ActionKey::Code(*b"Rndn"),
            ActionValue::Integer(tip.roundness),
        ),
    ];
    for (name, value) in [("flipX", options.flip_x), ("flipY", options.flip_y)] {
        tip_items.push((
            ActionKey::String(name.as_bytes().to_vec()),
            ActionValue::Boolean(value),
        ));
    }
    let mut tip_class = ActionKey::Code(*b"Brsh");
    if let Some(bristle) = bristle {
        tip_class = ActionKey::String(b"dBrush".to_vec());
        tip_items.extend(bristle_items(bristle));
    }
    let procedural = sampled_tip.is_none() && tip.media.kind != 0;
    if procedural {
        let class = if tip.media.kind == 1 {
            "dTips"
        } else {
            "airbrushTip"
        };
        tip_class = ActionKey::String(class.as_bytes().to_vec());
        for (key, value) in [
            ("shape", tip.media.shape),
            ("softness", tip.media.softness),
            ("distortion", tip.media.distortion),
            ("granularity", tip.media.granularity),
            ("spatterSize", tip.media.spatter_size),
            ("spatterAmount", tip.media.spatter_amount),
        ] {
            tip_items.push((
                ActionKey::String(key.as_bytes().to_vec()),
                ActionValue::Integer(value),
            ));
        }
    }
    if options.capture_size {
        tip_items.push((ActionKey::Code(*b"Dmtr"), ActionValue::Integer(size)));
    }
    let mut settings_items = vec![(
        ActionKey::Code(*b"Brsh"),
        ActionValue::Descriptor(Box::new(ActionDescriptor {
            name: String::new(),
            class: ActionClass {
                name: String::new(),
                id: tip_class,
            },
            items: tip_items,
        })),
    )];
    settings_items.push((
        ActionKey::Code(*b"PDyn"),
        ActionValue::Text(options.dynamics.to_string()),
    ));
    for (name, value) in [
        ("airbrush", options.airbrush),
        ("useTipDynamics", tip.dynamics.shape_enabled),
        ("useScatter", tip.dynamics.scatter_enabled),
        ("useColorDynamics", tip.dynamics.color_enabled),
        ("usePaintDynamics", tip.dynamics.transfer_enabled),
        ("useBrushPose", tip.dynamics.pose_enabled),
        ("bothAxes", tip.dynamics.both_axes),
    ] {
        settings_items.push((
            ActionKey::String(name.as_bytes().to_vec()),
            ActionValue::Boolean(value),
        ));
    }
    for (name, value) in [
        ("sizeJitter", tip.size_jitter),
        ("angleJitter", tip.angle_jitter),
        ("roundnessJitter", tip.roundness_jitter),
        ("scatter", tip.scatter),
        ("count", tip.count),
        ("countJitter", tip.dynamics.count_jitter),
        ("minimumDiameter", tip.dynamics.min_diameter),
        ("minimumRoundness", tip.dynamics.min_roundness),
        ("tiltScale", tip.dynamics.tilt_scale),
        ("hueJitter", tip.dynamics.hue_jitter),
        ("opacityJitter", tip.dynamics.opacity_jitter),
        ("flowJitter", tip.dynamics.flow_jitter),
    ] {
        settings_items.push((
            ActionKey::String(name.as_bytes().to_vec()),
            ActionValue::Integer(value),
        ));
    }
    for (code, value) in [
        (*b"Wtdg", tip.wet_edges),
        (*b"Nose", tip.noise),
        (*b"Rpt ", tip.smoothing),
    ] {
        settings_items.push((ActionKey::Code(code), ActionValue::Boolean(value)));
    }
    if !options.capture_size {
        // Presets without this native marker historically use their sample
        // width or height when the diameter field is absent.
        settings_items.push((ActionKey::Code(*b"PszK"), ActionValue::Boolean(true)));
    }
    if options.include_tool_settings {
        settings_items.push((
            ActionKey::Code(*b"POpt"),
            ActionValue::Descriptor(Box::new(ActionDescriptor {
                name: String::new(),
                class: ActionClass {
                    name: String::new(),
                    id: ActionKey::Code(*b"POpt"),
                },
                items: vec![
                    (
                        ActionKey::Code(*b"Opct"),
                        ActionValue::Integer(options.opacity),
                    ),
                    (
                        ActionKey::Code(*b"Flw "),
                        ActionValue::Integer(options.flow),
                    ),
                    (
                        ActionKey::Code(*b"Md  "),
                        ActionValue::Text(options.mode.to_string()),
                    ),
                ],
            })),
        ));
    }
    let color = options.color.to_string();
    if !color.is_empty() {
        settings_items.push((ActionKey::Code(*b"Clr "), ActionValue::Text(color)));
    }
    let settings = ActionDescriptor {
        name: String::new(),
        class: ActionClass {
            name: String::new(),
            id: ActionKey::Code(*b"Brsh"),
        },
        items: settings_items,
    };
    let payload = if procedural {
        Payload::Procedural(settings)
    } else if bristle.is_some() {
        Payload::Bristle(settings)
    } else {
        let (width, height, coverage) = sampled_tip.unwrap_or_else(render_tip);
        if coverage.iter().all(|&value| value == 0) {
            return Vec::new();
        }
        Payload::Brush(Brush {
            width,
            height,
            coverage,
            settings,
        })
    };
    encode_native(&Library {
        kind: Kind::Brushes,
        entries: vec![Preset {
            name: name.to_owned(),
            payload,
            opaque: Vec::new(),
        }],
    })
    .unwrap_or_default()
}

/// The tip descriptor entries `bristle_settings` reads back.
fn bristle_items(tip: BristleTip) -> [(ActionKey, ActionValue); 5] {
    let code = (0..)
        .take_while(|&code| BristleShape::from_abr_code(code).is_some())
        .find(|&code| BristleShape::from_abr_code(code) == Some(tip.shape))
        .unwrap_or_default();
    let text = |key: &str| ActionKey::String(key.as_bytes().to_vec());
    [
        (ActionKey::Code(*b"Shp "), ActionValue::Integer(code)),
        (
            ActionKey::Code(*b"Dnst"),
            ActionValue::Integer(tip.bristles.into()),
        ),
        (
            ActionKey::Code(*b"Lngt"),
            ActionValue::Integer(tip.length.into()),
        ),
        (
            text("thickness"),
            ActionValue::Integer(tip.thickness.into()),
        ),
        (
            text("stiffness"),
            ActionValue::Integer(tip.stiffness.into()),
        ),
    ]
}

pub(super) fn bristle_preview(tip: &PaintTip, yaw: f64, pitch: f64) -> Vec<f32> {
    let cfg = super::imp::tip_config(tip);
    let Some(bristle) = cfg.bristle else {
        return Vec::new();
    };
    let input = cfg.dynamics.effective_input(Default::default());
    let pose = PreviewPose {
        yaw: yaw as f32,
        pitch: pitch as f32,
        angle: cfg.angle_deg as f32,
        pressure: input.pressure,
        lean: cfg.dynamics.bristle_lean(input),
    };
    bristle
        .preview_strands(pose)
        .iter()
        .flat_map(|s| {
            [
                s.root[0],
                s.root[1],
                s.control[0],
                s.control[1],
                s.tip[0],
                s.tip[1],
                s.half_width,
                s.nearness,
            ]
        })
        .collect()
}

/// The sampled tip of one native Brushes library row, or `None` when the row
/// is not a sampled brush.
pub(super) fn sampled_tip(preset: &[u8]) -> Option<SampledTip> {
    let mut parsed = decode(Kind::Brushes, Format::Native, preset).ok()?;
    let Some(Payload::Brush(brush)) = parsed.library.entries.pop().map(|row| row.payload) else {
        return None;
    };
    SampledTip::new(brush.width, brush.height, brush.coverage)
}

/// The intern key of `preset`'s sampled tip, decoding it the first time, and
/// its sample size in `sample_size`; 0 (and size 0) when it is not one.
pub(super) fn intern_brush_tip(preset: &[u8], sample_size: &mut i32) -> u64 {
    *sample_size = 0;
    if preset.is_empty() {
        return 0;
    }
    let mut hasher = DefaultHasher::new();
    preset.hash(&mut hasher);
    // 0 means "round tip" on the bridge, so a key is never 0.
    let key = hasher.finish().max(1);
    match SampledTip::intern(key, || sampled_tip(preset)) {
        Some(tip) => {
            *sample_size = tip.size().min(i32::MAX as u32) as i32;
            key
        }
        None => 0,
    }
}

/// The interned tip under `key`, or `None` for 0 or a key never interned.
pub(super) fn interned_tip(key: u64) -> Option<&'static SampledTip> {
    if key == 0 {
        return None;
    }
    SampledTip::intern(key, || None)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_non_brush_row_has_no_key() {
        let mut size = 7;
        assert_eq!(intern_brush_tip(&[], &mut size), 0);
        assert_eq!(size, 0);
        assert_eq!(intern_brush_tip(b"not a preset", &mut size), 0);
        assert!(interned_tip(0).is_none());
        assert!(interned_tip(0xDEAD_BEEF).is_none());
    }
}
