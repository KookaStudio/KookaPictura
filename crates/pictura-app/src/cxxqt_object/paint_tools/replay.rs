use super::super::hit_testing::mask_editing;
use super::super::impl_paint::tool_recording;
use super::super::layer_codec::{active_layer_visible, active_pixel_layer, rgba_from_argb};
use super::brush_tip::sampled_tip;
use super::imp::{restricted_depth, sampled_surface, unlocked_background};
use super::PictureView;
use core::pin::Pin;
use cxx_qt::CxxQtType;
use cxx_qt_lib::QString;
use pictura_paint::art_history::{ArtHistoryOptions, ArtStyle};
use pictura_paint::eraser::{begin_erase, BackgroundEraseOptions, EraserMode};
use pictura_paint::focus::{Focus, FocusOptions, RetouchMode};
use pictura_paint::mixer::MixerOptions;
use pictura_paint::replace::{Limits, ReplaceMode, ReplaceOptions, Sampling};
use pictura_paint::smudge::SmudgeOptions;
use pictura_paint::stamp::{
    layer_surface, sample_scope, surface_from_composite, CloneSampling, SourceTransform,
    StampSource,
};
use pictura_paint::tone::{SpongeMode, Tone, ToneOptions, ToneRange};
use pictura_paint::{Stroke, StrokeKind};

pub(super) fn replay_tool_stroke(mut view: Pin<&mut PictureView>, payload: &QString) -> bool {
    view.as_mut().settle_pending_composite();
    let text = payload.to_string();
    let Ok(stroke) = pictura_script::action::ToolStroke::from_json(&text) else {
        let mut rust = view.as_mut().rust_mut();
        return tool_recording::replay_tool_stroke_json(&mut rust, &text).is_ok();
    };
    let settings = stroke.settings();
    if settings.get_str("replay_kind") != Some("native") {
        let mut rust = view.as_mut().rust_mut();
        return tool_recording::replay_tool_stroke_json(&mut rust, &text).is_ok();
    }
    let Ok(step) = tool_recording::ToolStrokeStep::from_engine_stroke(&stroke) else {
        return false;
    };
    if step.kind != tool_recording::ToolStrokeKind::Native {
        return false;
    }
    let native = settings.get_str("native_tool").unwrap_or("");
    let depth_gate = match native {
        "focus" | "smudge" | "art_history_brush" => Some(true),
        "tone" | "background_eraser" => Some(false),
        _ => None,
    };
    if depth_gate.is_some_and(|sixteen| restricted_depth(&view, sixteen)) {
        return false;
    }
    let integer = |key: &str, default: i64| {
        settings
            .get(key)
            .and_then(serde_json::Value::as_i64)
            .unwrap_or(default) as i32
    };
    let unsigned = |key: &str, default: u64| {
        settings
            .get(key)
            .and_then(serde_json::Value::as_u64)
            .unwrap_or(default)
    };
    let number = |key: &str, default: f64| {
        settings
            .get(key)
            .and_then(serde_json::Value::as_f64)
            .unwrap_or(default)
    };
    let flag = |key: &str, default: bool| {
        settings
            .get(key)
            .and_then(serde_json::Value::as_bool)
            .unwrap_or(default)
    };
    let cfg = step.settings;
    let label = step.tool.as_str();
    let began = {
        let mut rust = view.as_mut().rust_mut();
        let rust = &mut *rust;
        match native {
            "focus" => {
                let options = FocusOptions {
                    focus: if flag("sharpen", false) {
                        Focus::Sharpen
                    } else {
                        Focus::Blur
                    },
                    strength: integer("strength", 50).clamp(0, 100) as f32 / 100.0,
                    mode: RetouchMode::from_i32(integer("mode", 0)).unwrap_or_default(),
                    protect_detail: flag("protect_detail", false),
                };
                let sample_all = flag("sample_all", false);
                rust.begin_stroke(
                    crate::cxxqt_object::document_session::SessionKind::Paint,
                    label,
                    &cfg,
                    tool_recording::ToolStrokeKind::Paint,
                    Default::default(),
                    |rust| {
                        let doc = rust.session.doc.as_ref()?;
                        let path = rust.layer_target.single()?;
                        if mask_editing(rust)
                            || active_pixel_layer(doc, Some(path)).is_none()
                            || !active_layer_visible(doc, Some(path))
                        {
                            return None;
                        }
                        let sampled = sample_all
                            .then(|| sampled_surface(doc, path, rust))
                            .flatten();
                        let stroke = Stroke::begin_focus(doc, path, cfg, options, sampled).ok()?;
                        Some(crate::cxxqt_object::document_session::StrokePlan::layer(
                            path, stroke,
                        ))
                    },
                )
            }
            "smudge" => {
                let options = SmudgeOptions {
                    strength: integer("strength", 50).clamp(0, 100) as f32 / 100.0,
                    mode: RetouchMode::from_i32(integer("mode", 0)).unwrap_or_default(),
                    finger_painting: flag("finger_painting", false),
                };
                let sample_all = flag("sample_all", false);
                rust.begin_stroke(
                    crate::cxxqt_object::document_session::SessionKind::Paint,
                    label,
                    &cfg,
                    tool_recording::ToolStrokeKind::Paint,
                    Default::default(),
                    |rust| {
                        let doc = rust.session.doc.as_ref()?;
                        let path = rust.layer_target.single()?;
                        if mask_editing(rust)
                            || active_pixel_layer(doc, Some(path)).is_none()
                            || !active_layer_visible(doc, Some(path))
                        {
                            return None;
                        }
                        let sampled = sample_all
                            .then(|| sampled_surface(doc, path, rust))
                            .flatten();
                        let stroke = Stroke::begin_smudge(doc, path, cfg, options, sampled).ok()?;
                        Some(crate::cxxqt_object::document_session::StrokePlan::layer(
                            path, stroke,
                        ))
                    },
                )
            }
            "tone" => {
                let tone = match integer("tool", 0) {
                    1 => Tone::Burn,
                    2 => Tone::Sponge,
                    _ => Tone::Dodge,
                };
                let options = ToneOptions {
                    tone,
                    range: ToneRange::from_i32(integer("range", 1)).unwrap_or_default(),
                    amount: integer("amount", 50).clamp(0, 100) as f32 / 100.0,
                    protect_tones: flag("protect_tones", true),
                    sponge: SpongeMode::from_i32(integer("sponge", 0)).unwrap_or_default(),
                    vibrance: flag("vibrance", true),
                    airbrush: flag("airbrush", false),
                    grayscale: false,
                };
                rust.begin_stroke(
                    crate::cxxqt_object::document_session::SessionKind::Paint,
                    label,
                    &cfg,
                    tool_recording::ToolStrokeKind::Paint,
                    Default::default(),
                    |rust| {
                        let doc = rust.session.doc.as_ref()?;
                        let path = rust.layer_target.single()?;
                        if mask_editing(rust)
                            || active_pixel_layer(doc, Some(path)).is_none()
                            || !active_layer_visible(doc, Some(path))
                        {
                            return None;
                        }
                        let stroke = Stroke::begin_tone(doc, path, cfg, options).ok()?;
                        Some(crate::cxxqt_object::document_session::StrokePlan::layer(
                            path, stroke,
                        ))
                    },
                )
            }
            "color_replacement" => {
                let options = ReplaceOptions {
                    mode: ReplaceMode::from_i32(integer("mode", 0)).unwrap_or_default(),
                    sampling: Sampling::from_i32(integer("sampling", 0)).unwrap_or_default(),
                    limits: Limits::from_i32(integer("limits", 0)).unwrap_or_default(),
                    tolerance: (integer("tolerance", 30).clamp(0, 100) as f32 * 2.55).round() as u8,
                    antialias: flag("antialias", true),
                };
                rust.begin_stroke(
                    crate::cxxqt_object::document_session::SessionKind::Paint,
                    label,
                    &cfg,
                    tool_recording::ToolStrokeKind::Paint,
                    Default::default(),
                    |rust| {
                        let doc = rust.session.doc.as_ref()?;
                        let path = rust.layer_target.single()?;
                        if mask_editing(rust)
                            || active_pixel_layer(doc, Some(path)).is_none()
                            || !active_layer_visible(doc, Some(path))
                        {
                            return None;
                        }
                        let mode =
                            crate::cxxqt_object::channels::mode_name(doc.document_color_mode());
                        if !super::imp::color_replacement_available(&QString::from(mode)) {
                            return None;
                        }
                        let stroke =
                            Stroke::begin_kind(doc, path, cfg, StrokeKind::Replace(options))
                                .ok()?;
                        Some(crate::cxxqt_object::document_session::StrokePlan::layer(
                            path, stroke,
                        ))
                    },
                )
            }
            "mixer_brush" => {
                let unit = |v: i32| v.clamp(0, 100) as f32 / 100.0;
                let options = MixerOptions {
                    wet: unit(integer("wet", 0)),
                    load: unit(integer("load", 50)),
                    mix: unit(integer("mix", 0)),
                    flow: unit(integer("flow", 100)),
                };
                let reservoir = rgba_from_argb(unsigned("reservoir", 0xff00_0000) as u32);
                let sample_all = flag("sample_all", false);
                rust.begin_stroke(
                    crate::cxxqt_object::document_session::SessionKind::Paint,
                    label,
                    &cfg,
                    tool_recording::ToolStrokeKind::Paint,
                    Default::default(),
                    |rust| {
                        let doc = rust.session.doc.as_ref()?;
                        let path = rust.layer_target.single()?;
                        if mask_editing(rust)
                            || active_pixel_layer(doc, Some(path)).is_none()
                            || !active_layer_visible(doc, Some(path))
                        {
                            return None;
                        }
                        let sampled = sample_all
                            .then(|| sampled_surface(doc, path, rust))
                            .flatten();
                        let stroke =
                            Stroke::begin_mixer(doc, path, cfg, options, reservoir, sampled)
                                .ok()?;
                        Some(crate::cxxqt_object::document_session::StrokePlan::layer(
                            path, stroke,
                        ))
                    },
                )
            }
            "clone_stamp" => {
                // A recorded offset alone cannot identify another open document.
                if flag("external_source", false) {
                    return false;
                }
                let transform = SourceTransform {
                    scale_x: number("scale_x", 1.0) as f32,
                    scale_y: number("scale_y", 1.0) as f32,
                    angle_deg: number("angle", 0.0) as f32,
                };
                let offset_x = integer("offset_x", 0);
                let offset_y = integer("offset_y", 0);
                let anchor_x = number("anchor_x", 0.0);
                let anchor_y = number("anchor_y", 0.0);
                let sampling = CloneSampling::from_i32(integer("sampling", 0)).unwrap_or_default();
                let ignore_adjustments = flag("ignore_adjustments", false);
                rust.begin_stroke(
                    crate::cxxqt_object::document_session::SessionKind::Paint,
                    label,
                    &cfg,
                    tool_recording::ToolStrokeKind::Paint,
                    Default::default(),
                    |rust| {
                        let doc = rust.session.doc.as_ref()?;
                        let path = rust.layer_target.single()?;
                        if mask_editing(rust)
                            || active_pixel_layer(doc, Some(path)).is_none()
                            || !active_layer_visible(doc, Some(path))
                        {
                            return None;
                        }
                        let image = match sample_scope(doc, path, sampling, ignore_adjustments) {
                            Some(scope) => {
                                surface_from_composite(&pictura_render::composite_rgba(&scope))
                            }
                            None => layer_surface(doc, path)?,
                        };
                        let anchor = (anchor_x as f32, anchor_y as f32);
                        let source = StampSource::transformed(
                            image,
                            (offset_x, offset_y),
                            anchor,
                            transform,
                        );
                        let stroke = Stroke::begin_source(doc, path, cfg, source).ok()?;
                        Some(crate::cxxqt_object::document_session::StrokePlan::layer(
                            path, stroke,
                        ))
                    },
                )
            }
            "pattern_stamp" => {
                let pattern_index = integer("pattern", 0);
                let Some(tile) = usize::try_from(pattern_index)
                    .ok()
                    .and_then(pictura_render::builtin_pattern)
                else {
                    return false;
                };
                let tile = pictura_paint::healing::RgbaImage {
                    width: tile.width as i32,
                    height: tile.height as i32,
                    data: tile.rgba.as_chunks::<4>().0.to_vec(),
                };
                let origin = (integer("origin_x", 0), integer("origin_y", 0));
                rust.begin_stroke(
                    crate::cxxqt_object::document_session::SessionKind::Paint,
                    label,
                    &cfg,
                    tool_recording::ToolStrokeKind::Paint,
                    Default::default(),
                    |rust| {
                        let doc = rust.session.doc.as_ref()?;
                        let path = rust.layer_target.single()?;
                        if mask_editing(rust)
                            || active_pixel_layer(doc, Some(path)).is_none()
                            || !active_layer_visible(doc, Some(path))
                        {
                            return None;
                        }
                        let source = StampSource::pattern_with_effect(
                            tile,
                            origin,
                            doc.width,
                            doc.height,
                            flag("impressionist", false),
                        )?;
                        let stroke = Stroke::begin_source(doc, path, cfg, source).ok()?;
                        Some(crate::cxxqt_object::document_session::StrokePlan::layer(
                            path, stroke,
                        ))
                    },
                )
            }
            "pattern_stamp_preset" => {
                let Some(preset) = settings
                    .get_str("preset")
                    .and_then(tool_recording::decode_hex)
                else {
                    return false;
                };
                let Some(tile) = pattern_preset_tile(&preset) else {
                    return false;
                };
                let origin = (integer("origin_x", 0), integer("origin_y", 0));
                rust.begin_stroke(
                    crate::cxxqt_object::document_session::SessionKind::Paint,
                    label,
                    &cfg,
                    tool_recording::ToolStrokeKind::Paint,
                    Default::default(),
                    |rust| {
                        let doc = rust.session.doc.as_ref()?;
                        let path = rust.layer_target.single()?;
                        if mask_editing(rust)
                            || active_pixel_layer(doc, Some(path)).is_none()
                            || !active_layer_visible(doc, Some(path))
                        {
                            return None;
                        }
                        let source = StampSource::pattern_with_effect(
                            tile,
                            origin,
                            doc.width,
                            doc.height,
                            flag("impressionist", false),
                        )?;
                        let stroke = Stroke::begin_source(doc, path, cfg, source).ok()?;
                        Some(crate::cxxqt_object::document_session::StrokePlan::layer(
                            path, stroke,
                        ))
                    },
                )
            }
            "history_brush" => rust.begin_stroke(
                crate::cxxqt_object::document_session::SessionKind::Paint,
                label,
                &cfg,
                tool_recording::ToolStrokeKind::Paint,
                Default::default(),
                |rust| {
                    let doc = rust.session.doc.as_ref()?;
                    let path = rust.layer_target.single()?;
                    if mask_editing(rust)
                        || active_pixel_layer(doc, Some(path)).is_none()
                        || !active_layer_visible(doc, Some(path))
                    {
                        return None;
                    }
                    let source =
                        StampSource::new(rust.session.history.brush_source_surface(path)?, (0, 0));
                    let stroke = Stroke::begin_source(doc, path, cfg, source).ok()?;
                    Some(crate::cxxqt_object::document_session::StrokePlan::layer(
                        path, stroke,
                    ))
                },
            ),
            "art_history_brush" => {
                let options = ArtHistoryOptions {
                    style: ArtStyle::from_i32(integer("style", 0)).unwrap_or_default(),
                    area: integer("area", 0).clamp(0, 500) as u32,
                    tolerance: integer("tolerance", 0).clamp(0, 100) as u8,
                    seed: unsigned("seed", 0),
                };
                rust.begin_stroke(
                    crate::cxxqt_object::document_session::SessionKind::Paint,
                    label,
                    &cfg,
                    tool_recording::ToolStrokeKind::Paint,
                    Default::default(),
                    |rust| {
                        let doc = rust.session.doc.as_ref()?;
                        let path = rust.layer_target.single()?;
                        if mask_editing(rust)
                            || active_pixel_layer(doc, Some(path)).is_none()
                            || !active_layer_visible(doc, Some(path))
                        {
                            return None;
                        }
                        let source = rust.session.history.brush_source_surface(path)?;
                        let stroke =
                            Stroke::begin_art_history(doc, path, cfg, source, options).ok()?;
                        Some(crate::cxxqt_object::document_session::StrokePlan::layer(
                            path, stroke,
                        ))
                    },
                )
            }
            "eraser" => {
                let mode = EraserMode::from_i32(integer("mode", 0)).unwrap_or_default();
                let to_history = flag("to_history", false);
                let zoom = number("zoom", 1.0);
                rust.begin_stroke(
                    crate::cxxqt_object::document_session::SessionKind::Paint,
                    label,
                    &cfg,
                    tool_recording::ToolStrokeKind::Paint,
                    Default::default(),
                    |rust| {
                        let doc = rust.session.doc.as_ref()?;
                        let path = rust.layer_target.single()?;
                        if mask_editing(rust)
                            || active_pixel_layer(doc, Some(path)).is_none()
                            || !active_layer_visible(doc, Some(path))
                        {
                            return None;
                        }
                        let history = if to_history {
                            Some(StampSource::new(
                                rust.session.history.brush_source_surface(path)?,
                                (0, 0),
                            ))
                        } else {
                            None
                        };
                        let stroke = begin_erase(doc, path, cfg, mode, history, zoom).ok()?;
                        Some(crate::cxxqt_object::document_session::StrokePlan::layer(
                            path, stroke,
                        ))
                    },
                )
            }
            "background_eraser" => {
                let options = BackgroundEraseOptions {
                    sampling: Sampling::from_i32(integer("sampling", 0)).unwrap_or_default(),
                    limits: Limits::from_i32(integer("limits", 1)).unwrap_or_default(),
                    tolerance: (integer("tolerance", 50).clamp(0, 100) as f32 * 2.55).round() as u8,
                    protect_foreground: flag("protect_foreground", false),
                    size_control: integer("size_control", 0).clamp(0, 2) as u8,
                    tolerance_control: integer("tolerance_control", 0).clamp(0, 2) as u8,
                };
                let layered = rust
                    .session
                    .doc
                    .as_ref()
                    .zip(rust.layer_target.single())
                    .and_then(|(doc, path)| unlocked_background(doc, path));
                let mut base = None;
                if let Some(layered) = layered {
                    base = rust.session.doc.replace(layered);
                }
                let begun = rust.begin_stroke(
                    crate::cxxqt_object::document_session::SessionKind::Paint,
                    label,
                    &cfg,
                    tool_recording::ToolStrokeKind::Paint,
                    Default::default(),
                    |rust| {
                        let doc = rust.session.doc.as_ref()?;
                        let path = rust.layer_target.single()?;
                        if mask_editing(rust)
                            || active_pixel_layer(doc, Some(path)).is_none()
                            || !active_layer_visible(doc, Some(path))
                        {
                            return None;
                        }
                        let stroke = Stroke::begin_kind(
                            doc,
                            path,
                            cfg,
                            StrokeKind::BackgroundErase(options),
                        )
                        .ok()?;
                        Some(crate::cxxqt_object::document_session::StrokePlan::layer(
                            path, stroke,
                        ))
                    },
                );
                if !begun {
                    if let Some(base) = base {
                        rust.session.doc.set(Some(base));
                    }
                    return false;
                }
                match base {
                    Some(base) => rust.session.live.set_stroke_base(base),
                    None => rust.session.live.clear_stroke_base(),
                }
                true
            }
            "sampled_brush" => {
                let Some(sample) = settings
                    .get_str("preset")
                    .and_then(tool_recording::decode_hex)
                    .and_then(|preset| sampled_tip(&preset))
                else {
                    return false;
                };
                rust.begin_stroke(
                    crate::cxxqt_object::document_session::SessionKind::Paint,
                    label,
                    &cfg,
                    tool_recording::ToolStrokeKind::Paint,
                    Default::default(),
                    |rust| {
                        let doc = rust.session.doc.as_ref()?;
                        let path = rust.layer_target.single()?;
                        if mask_editing(rust)
                            || active_pixel_layer(doc, Some(path)).is_none()
                            || !active_layer_visible(doc, Some(path))
                        {
                            return None;
                        }
                        let mut stroke = Stroke::begin_at(doc, path, cfg).ok()?;
                        stroke.set_sampled_tip(sample);
                        Some(crate::cxxqt_object::document_session::StrokePlan::layer(
                            path, stroke,
                        ))
                    },
                )
            }
            _ => false,
        }
    };
    if !began {
        return false;
    }
    let mut rust = view.as_mut().rust_mut();
    tool_recording::finish_replayed_stroke(&mut rust, label, &step.samples).is_ok()
}

fn pattern_preset_tile(bytes: &[u8]) -> Option<pictura_paint::healing::RgbaImage> {
    use pictura_codec::preset_library::{decode, Format, Kind, Payload};
    let mut set = decode(Kind::Patterns, Format::Native, bytes).ok()?;
    let Some(Payload::Pattern(pattern)) = set.library.entries.pop().map(|row| row.payload) else {
        return None;
    };
    Some(pictura_paint::healing::RgbaImage {
        width: pattern.width as i32,
        height: pattern.height as i32,
        data: pattern.rgba.as_chunks::<4>().0.to_vec(),
    })
}
