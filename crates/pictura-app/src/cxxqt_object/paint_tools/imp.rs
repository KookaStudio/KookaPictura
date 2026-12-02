use super::*;

use super::brush_tip::media_config;

use super::super::helpers::{
    active_layer_visible, active_mask_target, active_pixel_layer, mask_stroke_config,
    paint_mode_from, rgba_from_argb, stroke_selection_clip,
};
use super::super::impl_paint::tool_recording;
use super::super::PictureViewRust;
use crate::cxxqt_object::impl_core::{JobBar, Outcome};
use core::pin::Pin;
use cxx_qt::CxxQtType;
use cxx_qt_lib::{QImage, QString};
use ffi::{PaintDynamics, PaintTip};
use pictura_core::{BitDepth, Channel, ColorMode, Document, PsdRect};
use pictura_paint::art_history::{ArtHistoryOptions, ArtStyle, STYLE_NAMES};
use pictura_paint::bristle::{BristleShape, BristleTip};
use pictura_paint::bucket::{self, BucketSource};
use pictura_paint::dynamics::{
    BlendMode, ColorDynamics, Control, DualBrushDynamics, Dynamics, PoseDynamics, ScatterDynamics,
    ShapeDynamics, TextureDynamics, TransferDynamics,
};
use pictura_paint::eraser::{
    begin_erase, ensure_alpha, magic_erase, BackgroundEraseOptions, EraserMode,
};
use pictura_paint::focus::{Focus, FocusOptions, RetouchMode};
use pictura_paint::mixer::MixerOptions;
use pictura_paint::replace::{Limits, ReplaceMode, Sampling};
use pictura_paint::smudge::SmudgeOptions;
use pictura_paint::spacing::SpacingMode;
use pictura_paint::stamp::{
    layer_surface, sample_scope, surface_from_composite, surface_from_composite_rect,
    CloneSampling, SourceTransform, StampSource,
};
use pictura_paint::texture::{DUAL_MODES, TEXTURE_MODES};
use pictura_paint::tone::{SpongeMode, Tone, ToneOptions, ToneRange};
use pictura_paint::{paint_stroke, Rgba, Stroke, StrokeConfig, StrokeKind, StrokeSample};
use pictura_script::command::CommandParams;

pub(super) fn color_replacement_mode_count() -> i32 {
    ReplaceMode::ALL.len() as i32
}

pub(super) fn color_replacement_mode_name(index: i32) -> QString {
    ReplaceMode::from_i32(index).map_or_else(QString::default, |mode| QString::from(mode.name()))
}

pub(super) fn color_replacement_mode_allowed(index: i32, depth_bits: i32) -> bool {
    ReplaceMode::from_i32(index).is_some_and(|mode| mode.allowed(depth_bits))
}

pub(super) fn color_replacement_available(mode: &QString) -> bool {
    !matches!(
        mode.to_string().as_str(),
        "bitmap" | "indexed" | "multichannel"
    )
}

pub(super) fn begin_mixer_brush(
    view: Pin<&mut PictureView>,
    reservoir: u32,
    sampled_load: &QImage,
    tip: &PaintTip,
    wet: i32,
    load: i32,
    mix: i32,
    flow: i32,
    sample_all: bool,
    opacity: i32,
    mode: &QString,
) -> bool {
    let unit = |v: i32| v.clamp(0, 100) as f32 / 100.0;
    let options = MixerOptions {
        wet: unit(wet),
        load: unit(load),
        mix: unit(mix),
        flow: unit(flow),
    };
    let reservoir_argb = reservoir;
    let reservoir = rgba_from_argb(reservoir_argb);
    let cfg = StrokeConfig {
        opacity: opacity.clamp(0, 100) as u8,
        mode: paint_mode_from(&mode.to_string()),
        ..tip_config(tip)
    };
    let load_image = (sampled_load.width() > 0 && sampled_load.height() > 0).then(|| {
        pictura_paint::healing::RgbaImage {
            width: sampled_load.width(),
            height: sampled_load.height(),
            data: (0..sampled_load.height())
                .flat_map(|y| {
                    (0..sampled_load.width()).map(move |x| {
                        let c = sampled_load.pixel_color(x, y);
                        [
                            c.red() as u8,
                            c.green() as u8,
                            c.blue() as u8,
                            c.alpha() as u8,
                        ]
                    })
                })
                .collect(),
        }
    });
    let extra = CommandParams::new()
        .with("native_tool", "mixer_brush")
        .with("reservoir", reservoir_argb)
        .with("wet", wet)
        .with("load", load)
        .with("mix", mix)
        .with("flow", flow)
        .with("sample_all", sample_all);
    begin_native(view, "Mixer Brush Tool", cfg, extra, |doc, path, view| {
        let mut stroke = Stroke::begin_mixer(doc, path, cfg, options, reservoir, None).ok()?;
        if sample_all && options.wet > 0.0 {
            if super::super::picture::stored_is_current(doc, view) {
                let snapshot = doc.composite.buffer().clone();
                stroke.set_mixer_canvas_source(move |rect| {
                    surface_from_composite_rect(&snapshot, rect)
                });
            } else {
                let snapshot = doc.clone();
                stroke.set_mixer_canvas_source(move |rect| {
                    pictura_paint::stamp::surface_from_composite(
                        &pictura_render::composite_region(&snapshot, rect),
                    )
                });
            }
        }
        if let Some(load) = load_image {
            stroke.set_mixer_sampled_load(load, false);
        }
        Some(stroke)
    })
}

pub(super) fn sample_mixer_load(
    mut view: Pin<&mut PictureView>,
    x: i32,
    y: i32,
    size: i32,
) -> QImage {
    let size = size.clamp(1, 5000);
    view.as_mut().settle_pending_composite();
    let rust = view.rust();
    let Some(doc) = rust.session.doc.as_ref() else {
        return QImage::default();
    };
    let left = x - size / 2;
    let top = y - size / 2;
    let rect = PsdRect {
        left,
        top,
        right: left + size,
        bottom: top + size,
    };
    let pixels = super::super::picture::picture_region(doc, rust, rect);
    super::super::helpers_composite::buffer_to_image(&pixels)
}

pub(super) fn mixer_sampled_load(view: &PictureView) -> QImage {
    let load = view
        .rust()
        .session
        .live
        .stroke()
        .and_then(Stroke::mixer_sampled_load);
    load.map_or_else(QImage::default, |load| {
        let bytes = load.data.into_iter().flatten().collect();
        super::super::helpers_composite::rgba_image(bytes, load.width, load.height)
    })
}

pub(super) fn mixer_reservoir(view: &PictureView) -> u32 {
    view.rust()
        .session
        .live
        .stroke()
        .and_then(Stroke::mixer_reservoir)
        .map_or(0, |c| {
            (c.a as u32) << 24 | (c.r as u32) << 16 | (c.g as u32) << 8 | c.b as u32
        })
}

fn control(index: i32, fade: i32) -> Control {
    Control::from_index(index, fade.clamp(1, 9999) as u16)
}

fn dynamics_of(d: &PaintDynamics) -> Dynamics {
    Dynamics {
        shape: ShapeDynamics {
            enabled: d.shape_enabled,
            size_control: control(d.size_control, d.size_fade),
            min_diameter: d.min_diameter.clamp(0, 100) as u8,
            angle_control: control(d.angle_control, d.angle_fade),
            min_roundness: d.min_roundness.clamp(0, 100) as u8,
            roundness_control: control(d.roundness_control, d.roundness_fade),
            tilt_scale: d.tilt_scale.clamp(0, 100) as u8,
            brush_projection: d.brush_projection,
        },
        scatter: ScatterDynamics {
            enabled: d.scatter_enabled,
            control: control(d.scatter_control, d.scatter_fade),
            both_axes: d.both_axes,
            count_control: control(d.count_control, d.count_fade),
            count_jitter: d.count_jitter.clamp(0, 100) as u8,
        },
        texture: TextureDynamics {
            enabled: d.texture_enabled,
            pattern: d.texture_pattern.clamp(0, u8::MAX as i32) as u8,
            invert: d.texture_invert,
            scale: d.texture_scale.clamp(1, 1000) as u16,
            each_tip: d.texture_each_tip,
            mode: BlendMode::from_index(&TEXTURE_MODES, d.texture_mode),
            depth: d.texture_depth.clamp(0, 100) as u8,
            min_depth: d.texture_min_depth.clamp(0, 100) as u8,
            depth_jitter: d.texture_depth_jitter.clamp(0, 100) as u8,
            depth_control: control(d.texture_depth_control, d.texture_depth_fade),
            brightness: d.texture_brightness.clamp(-150, 150) as i16,
            contrast: d.texture_contrast.clamp(-150, 150) as i16,
        },
        dual: DualBrushDynamics {
            enabled: d.dual_enabled,
            mode: BlendMode::from_index(&DUAL_MODES, d.dual_mode),
            diameter: d.dual_diameter.clamp(1, 5000) as u32,
            hardness: d.dual_hardness.clamp(0, 100) as u8,
            spacing: d.dual_spacing.clamp(1, 1000) as u16,
            scatter: d.dual_scatter.clamp(0, 1000) as u16,
            both_axes: d.dual_both_axes,
            count: d.dual_count.clamp(1, 16) as u8,
            flip: d.dual_flip,
            sampled: super::brush_tip::interned_tip(d.dual_tip),
        },
        color: ColorDynamics {
            enabled: d.color_enabled,
            apply_per_tip: d.apply_per_tip,
            fg_bg_jitter: d.fg_bg_jitter.clamp(0, 100) as u8,
            fg_bg_control: control(d.fg_bg_control, d.fg_bg_fade),
            hue_jitter: d.hue_jitter.clamp(0, 100) as u8,
            saturation_jitter: d.saturation_jitter.clamp(0, 100) as u8,
            brightness_jitter: d.brightness_jitter.clamp(0, 100) as u8,
            purity: d.purity.clamp(-100, 100) as i8,
        },
        transfer: TransferDynamics {
            enabled: d.transfer_enabled,
            opacity_jitter: d.opacity_jitter.clamp(0, 100) as u8,
            opacity_control: control(d.opacity_control, d.opacity_fade),
            flow_jitter: d.flow_jitter.clamp(0, 100) as u8,
            flow_control: control(d.flow_control, d.flow_fade),
        },
        pose: PoseDynamics {
            enabled: d.pose_enabled,
            tilt_x: d.pose_tilt_x.clamp(-90, 90) as i16,
            tilt_y: d.pose_tilt_y.clamp(-90, 90) as i16,
            rotation: d.pose_rotation.rem_euclid(360) as i16,
            pressure: d.pose_pressure.clamp(0, 100) as u8,
            override_tilt_x: d.override_tilt_x,
            override_tilt_y: d.override_tilt_y,
            override_rotation: d.override_rotation,
            override_pressure: d.override_pressure,
        },
    }
}

pub(super) fn tip_config(tip: &PaintTip) -> StrokeConfig {
    StrokeConfig {
        diameter: tip.diameter.max(0) as u32,
        hardness: tip.hardness.clamp(0, 100) as u8,
        roundness: tip.roundness.clamp(0, 100) as u8,
        angle_deg: tip.angle,
        spacing: SpacingMode::Fixed(tip.spacing.clamp(1, 1000) as u16),
        scatter: tip.scatter.clamp(0, 1000) as u16,
        count: tip.count.clamp(1, 16) as u8,
        size_jitter: tip.size_jitter.clamp(0, 100) as u8,
        angle_jitter: tip.angle_jitter.clamp(0, 180) as u16,
        roundness_jitter: tip.roundness_jitter.clamp(0, 100) as u8,
        grain: tip.grain.clamp(0, 100) as u8,
        wet_edges: tip.wet_edges,
        noise: tip.noise,
        smoothing: tip.smoothing,
        dynamics: dynamics_of(&tip.dynamics),
        bristle: tip.bristle_enabled.then(|| BristleTip {
            shape: BristleShape::from_index(tip.bristle_shape),
            bristles: tip.bristle_density.clamp(0, 100) as u8,
            length: tip.bristle_length.clamp(0, 100) as u8,
            thickness: tip.bristle_thickness.clamp(0, 100) as u8,
            stiffness: tip.bristle_stiffness.clamp(0, 100) as u8,
        }),
        ..StrokeConfig::default()
    }
    .sanitized()
}

pub(super) fn paint_dab_pose(
    view: Pin<&mut PictureView>,
    x: f64,
    y: f64,
    pressure: f64,
    tilt_x: f64,
    tilt_y: f64,
    rotation: f64,
    wheel: f64,
) -> bool {
    view.paint_dab_pose(x, y, pressure, tilt_x, tilt_y, rotation, wheel)
}

pub(super) fn begin_brush(
    view: Pin<&mut PictureView>,
    foreground: u32,
    background: u32,
    tip: &PaintTip,
    opacity: i32,
    flow: i32,
    mode: &QString,
    aliased: bool,
    auto_erase: bool,
    pressure_size: bool,
    pressure_opacity: bool,
) -> bool {
    begin_brush_tip(
        view,
        foreground,
        background,
        tip,
        opacity,
        flow,
        mode,
        aliased,
        auto_erase,
        pressure_size,
        pressure_opacity,
        None,
        CommandParams::new(),
    )
}

pub(super) fn begin_sampled_brush(
    view: Pin<&mut PictureView>,
    foreground: u32,
    background: u32,
    tip: &PaintTip,
    opacity: i32,
    flow: i32,
    mode: &QString,
    aliased: bool,
    auto_erase: bool,
    pressure_size: bool,
    pressure_opacity: bool,
    preset: &[u8],
) -> bool {
    let Some(sample) = super::brush_tip::sampled_tip(preset) else {
        return false;
    };
    begin_brush_tip(
        view,
        foreground,
        background,
        tip,
        opacity,
        flow,
        mode,
        aliased,
        auto_erase,
        pressure_size,
        pressure_opacity,
        Some(sample),
        CommandParams::new()
            .with("native_tool", "sampled_brush")
            .with("preset", tool_recording::encode_hex(preset)),
    )
}

fn begin_brush_tip(
    view: Pin<&mut PictureView>,
    foreground: u32,
    background: u32,
    tip: &PaintTip,
    opacity: i32,
    flow: i32,
    mode: &QString,
    aliased: bool,
    auto_erase: bool,
    pressure_size: bool,
    pressure_opacity: bool,
    sampled: Option<pictura_paint::stroke::SampledTip>,
    extra: CommandParams,
) -> bool {
    if view.rust().session.doc.as_ref().is_some_and(|doc| {
        super::super::helpers::effective_document_depth(doc) == pictura_core::BitDepth::ThirtyTwo
            && matches!(mode.to_string().as_str(), "behind" | "clear")
    }) {
        return false;
    }
    let mut cfg = stamp_config(tip, opacity, flow, mode);
    if !aliased && sampled.is_none() {
        cfg.media_tip = media_config(tip);
    }
    cfg.color = rgba_from_argb(foreground);
    cfg.background = rgba_from_argb(background);
    cfg.aliased = aliased;
    cfg.auto_erase = auto_erase;
    cfg.pressure_size = pressure_size;
    cfg.pressure_opacity = pressure_opacity;
    let label = if aliased { "Pencil" } else { "Brush" };
    if view.rust().session.quick_mask.active {
        return view.begin_quick_mask_paint_with_tip(cfg, label, sampled);
    }
    crate::cxxqt_object::helpers::memory_gate::clear();
    let fits = {
        let rust = view.rust();
        let path = rust.layer_target.single().unwrap_or_default();
        rust.session.doc.as_ref().is_none_or(|doc| {
            let gate = crate::cxxqt_object::helpers::memory_gate::brush_bytes(doc, path);
            crate::cxxqt_object::helpers::memory_gate::admit_resident(gate).admitted()
        })
    };
    if !fits {
        return false;
    }
    if let Some(path) = active_mask_target(view.rust()) {
        let mask_cfg = mask_stroke_config(cfg);
        return view.begin_mask_paint_with_tip(&path, mask_cfg, label, sampled);
    }
    begin_kind(
        view,
        label,
        cfg,
        tool_recording::brush_recording_kind(sampled.is_some(), &cfg),
        extra,
        |doc, path, _| {
            let mut stroke = Stroke::begin_at(doc, path, cfg).ok()?;
            if let Some(sampled) = sampled {
                stroke.set_sampled_tip(sampled);
            }
            Some(stroke)
        },
    )
}

pub(super) fn begin_clone_stamp(
    view: Pin<&mut PictureView>,
    tip: &PaintTip,
    opacity: i32,
    flow: i32,
    mode: &QString,
    offset_x: i32,
    offset_y: i32,
    anchor_x: f64,
    anchor_y: f64,
    scale_x: f64,
    scale_y: f64,
    angle: f64,
    sampling: i32,
    ignore_adjustments: bool,
) -> bool {
    let transform = SourceTransform {
        scale_x: scale_x as f32,
        scale_y: scale_y as f32,
        angle_deg: angle as f32,
    };
    // Sampling where it paints would copy each pixel onto itself; a zero scale
    // has no inverse.
    if ((offset_x, offset_y) == (0, 0) && transform.is_identity())
        || transform.scale_x == 0.0
        || transform.scale_y == 0.0
    {
        return false;
    }
    let sampling = CloneSampling::from_i32(sampling).unwrap_or_default();
    let cfg = stamp_config(tip, opacity, flow, mode);
    let extra = CommandParams::new()
        .with("native_tool", "clone_stamp")
        .with("offset_x", offset_x)
        .with("offset_y", offset_y)
        .with("anchor_x", anchor_x)
        .with("anchor_y", anchor_y)
        .with("scale_x", scale_x)
        .with("scale_y", scale_y)
        .with("angle", angle)
        .with("sampling", sampling as i32)
        .with("ignore_adjustments", ignore_adjustments);
    begin_native(view, "Clone Stamp", cfg, extra, |doc, path, _| {
        let image = match sample_scope(doc, path, sampling, ignore_adjustments) {
            Some(scope) => surface_from_composite(&pictura_render::composite_rgba(&scope)),
            None => layer_surface(doc, path)?,
        };
        let anchor = (anchor_x as f32, anchor_y as f32);
        let source = StampSource::transformed(image, (offset_x, offset_y), anchor, transform);
        Stroke::begin_source(doc, path, cfg, source).ok()
    })
}

pub(super) fn paint_hold(view: Pin<&mut PictureView>) -> bool {
    view.paint_hold()
}

pub(super) fn begin_history_brush(
    view: Pin<&mut PictureView>,
    tip: &PaintTip,
    opacity: i32,
    flow: i32,
    mode: &QString,
) -> bool {
    let cfg = stamp_config(tip, opacity, flow, mode);
    let extra = CommandParams::new().with("native_tool", "history_brush");
    begin_native(view, "History Brush", cfg, extra, |doc, path, view| {
        // ponytail: the source layer is matched by panel path (layers carry no
        // stable id), so a reordered stack paints from whatever now sits there.
        let source = StampSource::new(view.session.history.brush_source_surface(path)?, (0, 0));
        Stroke::begin_source(doc, path, cfg, source).ok()
    })
}

pub(super) fn restricted_depth(view: &PictureView, sixteen: bool) -> bool {
    view.rust().session.doc.as_ref().is_some_and(|doc| {
        let depth = super::super::helpers::effective_document_depth(doc);
        depth == pictura_core::BitDepth::ThirtyTwo
            || (sixteen && depth == pictura_core::BitDepth::Sixteen)
    })
}

pub(super) fn begin_art_history_brush(
    view: Pin<&mut PictureView>,
    tip: &PaintTip,
    opacity: i32,
    style: i32,
    area: i32,
    tolerance: i32,
) -> bool {
    if restricted_depth(&view, true) {
        return false;
    }
    let cfg = StrokeConfig {
        opacity: opacity.clamp(0, 100) as u8,
        ..tip_config(tip)
    };
    let seed = view.rust().session.history.index() as u64 ^ 0xA27_4157;
    let extra = CommandParams::new()
        .with("native_tool", "art_history_brush")
        .with("style", style)
        .with("area", area.clamp(0, 500))
        .with("tolerance", tolerance.clamp(0, 100))
        .with("seed", seed);
    begin_native(
        view,
        "Art History Brush",
        cfg,
        extra,
        move |doc, path, view| {
            let options = ArtHistoryOptions {
                style: ArtStyle::from_i32(style).unwrap_or_default(),
                area: area.clamp(0, 500) as u32,
                tolerance: tolerance.clamp(0, 100) as u8,
                // A new seed per history state: strokes differ, a stroke replays.
                seed,
            };
            let source = view.session.history.brush_source_surface(path)?;
            Stroke::begin_art_history(doc, path, cfg, source, options).ok()
        },
    )
}

pub(super) fn art_history_style_count() -> i32 {
    STYLE_NAMES.len() as i32
}

pub(super) fn art_history_style_name(index: i32) -> QString {
    usize::try_from(index)
        .ok()
        .and_then(|i| STYLE_NAMES.get(i))
        .map_or_else(QString::default, |name| QString::from(*name))
}

pub(super) fn begin_eraser(
    view: Pin<&mut PictureView>,
    background: u32,
    tip: &PaintTip,
    mode: i32,
    opacity: i32,
    flow: i32,
    to_history: bool,
    zoom: f64,
) -> bool {
    let cfg = StrokeConfig {
        background: rgba_from_argb(background),
        opacity: opacity.clamp(0, 100) as u8,
        flow: flow.clamp(0, 100) as u8,
        ..tip_config(tip)
    };
    let mode_index = mode;
    let mode = EraserMode::from_i32(mode).unwrap_or_default();
    if view.rust().session.quick_mask.active {
        if to_history {
            return false;
        }
        return view.begin_quick_mask_paint(
            StrokeConfig {
                color: cfg.background,
                aliased: mode == EraserMode::Pencil,
                ..cfg
            },
            "Eraser",
        );
    }
    // Erasing a mask paints the background colour's coverage, as on a
    // Background layer. ponytail: Block mode erases with the brush tip, and
    // Erase To History has no mask source, so it is refused.
    if let Some(path) = active_mask_target(view.rust()) {
        if to_history {
            return false;
        }
        let mask_cfg = StrokeConfig {
            color: cfg.background,
            aliased: mode == EraserMode::Pencil,
            ..cfg
        };
        let mask_cfg = mask_stroke_config(mask_cfg);
        return view.begin_mask_paint(&path, mask_cfg, "Eraser");
    }
    let extra = CommandParams::new()
        .with("native_tool", "eraser")
        .with("background", background)
        .with("mode", mode_index)
        .with("to_history", to_history)
        .with("zoom", zoom);
    begin_native(view, "Eraser", cfg, extra, |doc, path, view| {
        // ponytail: the source layer is matched by panel path, as for the
        // History Brush.
        let history = if to_history {
            Some(StampSource::new(
                view.session.history.brush_source_surface(path)?,
                (0, 0),
            ))
        } else {
            None
        };
        begin_erase(doc, path, cfg, mode, history, zoom).ok()
    })
}

/// The Block eraser's side in document pixels at `zoom`, so the canvas draws
/// the cursor at the size the block erases.
pub(super) fn eraser_block_side_doc_px(zoom: f64) -> u32 {
    pictura_paint::eraser::block_side_doc_px(zoom)
}

pub(super) fn begin_background_eraser(
    mut view: Pin<&mut PictureView>,
    foreground: u32,
    background: u32,
    tip: &PaintTip,
    sampling: i32,
    limits: i32,
    tolerance: i32,
    protect_foreground: bool,
    size_control: i32,
    tolerance_control: i32,
) -> bool {
    if restricted_depth(&view, false) {
        return false;
    }
    let cfg = StrokeConfig {
        color: rgba_from_argb(foreground),
        background: rgba_from_argb(background),
        ..tip_config(tip)
    };
    let options = BackgroundEraseOptions {
        sampling: Sampling::from_i32(sampling).unwrap_or_default(),
        limits: Limits::from_i32(limits).unwrap_or_default(),
        tolerance: (tolerance.clamp(0, 100) as f32 * 2.55).round() as u8,
        protect_foreground,
        size_control: size_control.clamp(0, 2) as u8,
        tolerance_control: tolerance_control.clamp(0, 2) as u8,
    };
    // The stroke paints the live document, so a Background is layered there
    // first; `stroke_base` keeps the original for a cancel or a refusal.
    let layered = {
        let rust = view.rust();
        rust.session
            .doc
            .as_ref()
            .zip(rust.layer_target.single())
            .and_then(|(doc, path)| unlocked_background(doc, path))
    };
    let mut base = None;
    if let Some(layered) = layered {
        let mut rust = view.as_mut().rust_mut();
        base = rust.session.doc.replace(layered);
    }
    let extra = CommandParams::new()
        .with("native_tool", "background_eraser")
        .with("foreground", foreground)
        .with("background", background)
        .with("sampling", sampling)
        .with("limits", limits)
        .with("tolerance", tolerance)
        .with("protect_foreground", protect_foreground)
        .with("size_control", size_control)
        .with("tolerance_control", tolerance_control);
    let begun = begin_native(
        view.as_mut(),
        "Background Eraser",
        cfg,
        extra,
        |doc, path, _| {
            Stroke::begin_kind(doc, path, cfg, StrokeKind::BackgroundErase(options)).ok()
        },
    );
    if !begun {
        let mut rust = view.as_mut().rust_mut();
        if let Some(base) = base {
            rust.session.doc.set(Some(base));
        }
        return false;
    }
    // The stroke is live, so the pre-stroke document belongs to its session: a
    // cancel or a refused commit puts the Background back.
    let mut rust = view.as_mut().rust_mut();
    match base {
        Some(base) => rust.session.live.set_stroke_base(base),
        None => rust.session.live.clear_stroke_base(),
    }
    true
}

pub(super) fn begin_focus(
    view: Pin<&mut PictureView>,
    tip: &PaintTip,
    sharpen: bool,
    strength: i32,
    mode: i32,
    sample_all: bool,
    protect_detail: bool,
) -> bool {
    if restricted_depth(&view, true) {
        return false;
    }
    let options = FocusOptions {
        focus: if sharpen { Focus::Sharpen } else { Focus::Blur },
        strength: strength.clamp(0, 100) as f32 / 100.0,
        mode: RetouchMode::from_i32(mode).unwrap_or_default(),
        protect_detail,
    };
    let cfg = tip_config(tip);
    let label = if sharpen { "Sharpen" } else { "Blur" };
    let extra = pictura_script::command::CommandParams::new()
        .with("native_tool", "focus")
        .with("sharpen", sharpen)
        .with("strength", strength)
        .with("mode", mode)
        .with("sample_all", sample_all)
        .with("protect_detail", protect_detail);
    begin_native(view, label, cfg, extra, |doc, path, view| {
        let sampled = sample_all
            .then(|| sampled_surface(doc, path, view))
            .flatten();
        Stroke::begin_focus(doc, path, cfg, options, sampled).ok()
    })
}

pub(super) fn begin_smudge(
    view: Pin<&mut PictureView>,
    foreground: u32,
    tip: &PaintTip,
    strength: i32,
    mode: i32,
    sample_all: bool,
    finger_painting: bool,
) -> bool {
    if restricted_depth(&view, true) {
        return false;
    }
    let options = SmudgeOptions {
        strength: strength.clamp(0, 100) as f32 / 100.0,
        mode: RetouchMode::from_i32(mode).unwrap_or_default(),
        finger_painting,
    };
    let cfg = StrokeConfig {
        color: rgba_from_argb(foreground),
        ..tip_config(tip)
    };
    let extra = pictura_script::command::CommandParams::new()
        .with("native_tool", "smudge")
        .with("strength", strength)
        .with("mode", mode)
        .with("sample_all", sample_all)
        .with("finger_painting", finger_painting);
    begin_native(view, "Smudge", cfg, extra, |doc, path, view| {
        let sampled = sample_all
            .then(|| sampled_surface(doc, path, view))
            .flatten();
        Stroke::begin_smudge(doc, path, cfg, options, sampled).ok()
    })
}

pub(super) fn begin_tone(
    view: Pin<&mut PictureView>,
    tip: &PaintTip,
    tool: i32,
    amount: i32,
    range: i32,
    protect_tones: bool,
    sponge: i32,
    vibrance: bool,
    airbrush: bool,
) -> bool {
    if restricted_depth(&view, false) {
        return false;
    }
    let (tone, label) = match tool {
        1 => (Tone::Burn, "Burn"),
        2 => (Tone::Sponge, "Sponge"),
        _ => (Tone::Dodge, "Dodge"),
    };
    let options = ToneOptions {
        tone,
        range: ToneRange::from_i32(range).unwrap_or_default(),
        amount: amount.clamp(0, 100) as f32 / 100.0,
        protect_tones,
        sponge: SpongeMode::from_i32(sponge).unwrap_or_default(),
        vibrance,
        airbrush,
        grayscale: false,
    };
    let cfg = tip_config(tip);
    let extra = pictura_script::command::CommandParams::new()
        .with("native_tool", "tone")
        .with("tool", tool)
        .with("amount", amount)
        .with("range", range)
        .with("protect_tones", protect_tones)
        .with("sponge", sponge)
        .with("vibrance", vibrance)
        .with("airbrush", airbrush);
    begin_native(view, label, cfg, extra, |doc, path, _| {
        Stroke::begin_tone(doc, path, cfg, options).ok()
    })
}

/// The document's composite as a layer-local surface: what Sample All Layers
/// reads.
pub(super) fn composite_surface(
    doc: &Document,
    view: &PictureViewRust,
    rect: PsdRect,
) -> pictura_paint::healing::RgbaImage {
    // Only the layer's rectangle of the picture, composited for that region.
    let region = super::super::picture::picture_region(doc, view, rect);
    let local = PsdRect {
        top: 0,
        left: 0,
        bottom: rect.height().max(0),
        right: rect.width().max(0),
    };
    surface_from_composite_rect(&region, local)
}

/// The layer-local Sample All source for `path`; `None` when the layer is
/// missing.
pub(super) fn sampled_surface(
    doc: &Document,
    path: &str,
    view: &PictureViewRust,
) -> Option<pictura_paint::healing::RgbaImage> {
    let rect = pictura_render::resolve_path(doc, path)?.rect;
    Some(composite_surface(doc, view, rect))
}

/// A copy of `doc` with the Background at `path` turned into an ordinary
/// layer with an opaque alpha channel, so it can be erased to transparency;
/// `None` when `path` is not the Background.
pub(super) fn unlocked_background(doc: &Document, path: &str) -> Option<Document> {
    if !pictura_render::resolve_path(doc, path)?.background {
        return None;
    }
    let mut layered = doc.clone();
    pictura_render::layer_from_background(&mut layered, path);
    ensure_alpha(pictura_render::resolve_path_mut(&mut layered, path)?);
    Some(layered)
}

/// The Magic Eraser's engine on `doc`: flood, anti-alias, unlock a Background
/// and erase. `stored` says whether `doc`'s composite is current for a
/// Sample All Layers flood. `None` when nothing changed.
#[allow(clippy::too_many_arguments)]
fn erase_magic(
    doc: &mut Document,
    path: &str,
    x: i32,
    y: i32,
    tolerance: u8,
    antialias: bool,
    contiguous: bool,
    sample_all: bool,
    stored: bool,
    opacity: f32,
    background: Rgba,
) -> Option<PsdRect> {
    let size = (doc.width, doc.height);
    // The wand's flood, over the composite or straight off the layer's
    // planes, as a tiled mask (#1214).
    let flood = if sample_all {
        // The composite a tile at a time, never whole (#1216).
        let fetch = super::super::picture::sample_tiles_from(doc, stored);
        let source = BucketSource::Tiles {
            fetch: &fetch,
            width: doc.width,
            height: doc.height,
        };
        bucket::magic_flood(source, size, (x, y), tolerance, contiguous)
    } else {
        BucketSource::layer(doc, path)
            .and_then(|source| bucket::magic_flood(source, size, (x, y), tolerance, contiguous))
    }?;
    let mask = if antialias {
        let canvas = PsdRect {
            top: 0,
            left: 0,
            bottom: size.1 as i32,
            right: size.0 as i32,
        };
        bucket::antialias(flood, size, canvas, None)
    } else {
        flood
    };
    if pictura_render::resolve_path(doc, path).is_some_and(|layer| layer.background) {
        pictura_render::layer_from_background(doc, path);
        if let Some(layer) = pictura_render::resolve_path_mut(doc, path) {
            ensure_alpha(layer);
        }
    }
    magic_erase(
        doc,
        path,
        &pictura_core::Coverage::for_canvas(&mask, size.0, size.1)?,
        opacity,
        background,
    )
}

pub(super) fn magic_erase_at(
    mut view: Pin<&mut PictureView>,
    x: i32,
    y: i32,
    tolerance: i32,
    antialias: bool,
    contiguous: bool,
    sample_all: bool,
    opacity: i32,
    background: u32,
) -> bool {
    if restricted_depth(&view, false) {
        return false;
    }
    let fade_capture = crate::cxxqt_object::fade::capture(view.rust());
    let (path, stored, job) = {
        let rust = view.rust();
        let (Some(doc), Some(path)) = (rust.session.doc.as_ref(), rust.layer_target.single())
        else {
            return false;
        };
        if rust.session.live.stroke().is_some()
            || crate::cxxqt_object::helpers::mask_editing(rust)
            || x < 0
            || y < 0
            || active_pixel_layer(doc, Some(path)).is_none()
            || !active_layer_visible(doc, Some(path))
            || pictura_render::resolve_path(doc, path).is_none_or(pictura_core::layer_pixel_locked)
        {
            return false;
        }
        let stored = super::super::picture::stored_is_current(doc, rust);
        (path.to_string(), stored, rust.document_job_wanted())
    };
    let tolerance = tolerance.clamp(0, 255) as u8;
    let opacity = opacity.clamp(0, 100) as f32 / 100.0;
    let background = rgba_from_argb(background);
    let after = move |rust: &mut PictureViewRust| {
        if let Some(capture) = fade_capture {
            crate::cxxqt_object::fade::record(rust, capture, "Magic Eraser");
        }
    };
    if job {
        return view.document_op_after(
            "Magic Eraser",
            JobBar::Busy,
            move |doc| {
                Ok(erase_magic(
                    doc, &path, x, y, tolerance, antialias, contiguous, sample_all, stored,
                    opacity, background,
                )
                .map(|rect| Outcome {
                    rect: Some(rect),
                    ..Outcome::default()
                }))
            },
            |rust, outcome| super::fills::fill_edit(rust, outcome.rect),
            after,
        );
    }
    let erased = {
        let rust = view.rust();
        let Some(doc) = rust.session.doc.as_ref() else {
            return false;
        };
        let mut edited = doc.clone();
        let Some(dirty) = erase_magic(
            &mut edited,
            &path,
            x,
            y,
            tolerance,
            antialias,
            contiguous,
            sample_all,
            stored,
            opacity,
            background,
        ) else {
            return false;
        };
        (edited, dirty)
    };
    let (edited, dirty) = erased;
    view.as_mut().edit("Magic Eraser", |rust| {
        rust.session.doc.set(Some(edited));
        super::fills::fill_edit(rust, Some(dirty))
    });
    after(&mut view.as_mut().rust_mut());
    view.as_mut().rust_mut().note_document_op(Some(Outcome {
        rect: Some(dirty),
        ..Outcome::default()
    }));
    true
}

pub(super) fn stamp_config(
    tip: &PaintTip,
    opacity: i32,
    flow: i32,
    mode: &QString,
) -> StrokeConfig {
    StrokeConfig {
        opacity: opacity.clamp(0, 100) as u8,
        flow: flow.clamp(0, 100) as u8,
        mode: paint_mode_from(&mode.to_string()),
        ..tip_config(tip)
    }
}

pub(super) fn brush_tip_preview(tip: &PaintTip, width: i32, height: i32) -> Vec<u8> {
    let (w, h) = (width.clamp(1, 2048), height.clamp(1, 2048));
    let mut cfg = tip_config(tip);
    cfg.media_tip = media_config(tip);
    // One period of a sine across the middle, inset by the tip's radius.
    let inset = (cfg.diameter as f32 / 2.0).min(w as f32 / 4.0);
    let samples: Vec<StrokeSample> = (0..=64)
        .map(|i| {
            let t = i as f32 / 64.0;
            StrokeSample {
                x: inset + t * (w as f32 - 2.0 * inset),
                y: h as f32 / 2.0 - (t * std::f32::consts::TAU).sin() * h as f32 / 5.0,
                pressure: 1.0,
            }
        })
        .collect();
    white_preview(cfg, w, h, &samples)
}

pub(super) fn brush_dab_preview(tip: &PaintTip, edge: i32) -> Vec<u8> {
    let edge = edge.clamp(1, 512);
    let mut cfg = tip_config(tip);
    cfg.media_tip = media_config(tip);
    // The whole cluster (the tip plus its scatter either side) fits the square.
    let span = cfg.diameter as f32 * (1.0 + 2.0 * cfg.scatter as f32 / 100.0);
    let fit = (edge as f32 - 2.0) / span;
    if fit < 1.0 {
        cfg.diameter = ((cfg.diameter as f32 * fit).round() as u32).max(1);
    }
    let centre = StrokeSample {
        x: edge as f32 / 2.0,
        y: edge as f32 / 2.0,
        pressure: 1.0,
    };
    white_preview(cfg, edge, edge, &[centre])
}

/// `samples` painted white with `cfg` on a `w` × `h` transparent layer,
/// packed RGBA8888.
pub(super) fn white_preview(
    cfg: StrokeConfig,
    w: i32,
    h: i32,
    samples: &[StrokeSample],
) -> Vec<u8> {
    let mut doc = Document::new(w as u32, h as u32, ColorMode::Rgb, BitDepth::Eight);
    let n = (w * h) as usize;
    {
        let _ = doc
            .layers
            .push(pictura_codec::layer_from_parts(pictura_core::LayerParts {
                rect: PsdRect {
                    top: 0,
                    left: 0,
                    bottom: h,
                    right: w,
                },
                channels: [0, 1, 2, -1]
                    .map(|id| Channel {
                        id,
                        data: vec![0; n].into(),
                    })
                    .into(),
                ..Default::default()
            }));
    };
    let cfg = StrokeConfig {
        color: Rgba {
            r: 255,
            g: 255,
            b: 255,
            a: 255,
        },
        ..cfg
    };
    paint_stroke(&mut doc, "0", &cfg, samples);
    let plane = |id: i16| {
        doc.layers[0]
            .channels()
            .iter()
            .find(|c| c.id == id)
            .map_or(&[][..], |c| c.data.as_slice())
    };
    let (r, g, b, a) = (plane(0), plane(1), plane(2), plane(-1));
    (0..n).flat_map(|i| [r[i], g[i], b[i], a[i]]).collect()
}

/// Begin a stroke, recording the tool-specific options that replay needs.
pub(super) fn begin_native(
    view: Pin<&mut PictureView>,
    label: &str,
    cfg: StrokeConfig,
    extra: pictura_script::command::CommandParams,
    start: impl FnOnce(&Document, &str, &PictureViewRust) -> Option<Stroke>,
) -> bool {
    begin_kind(
        view,
        label,
        cfg,
        tool_recording::ToolStrokeKind::Native,
        extra,
        start,
    )
}

/// Begin a stroke, tagging the capture with the replay path that can drive it.
pub(super) fn begin_kind(
    mut view: Pin<&mut PictureView>,
    label: &str,
    cfg: StrokeConfig,
    kind: tool_recording::ToolStrokeKind,
    extra: pictura_script::command::CommandParams,
    start: impl FnOnce(&Document, &str, &PictureViewRust) -> Option<Stroke>,
) -> bool {
    view.as_mut().rust_mut().begin_stroke(
        crate::cxxqt_object::document_session::SessionKind::Paint,
        label,
        &cfg,
        kind,
        extra,
        |rust| {
            let doc = rust.session.doc.as_ref()?;
            let path = rust.layer_target.single()?;
            // ponytail: only the Brush, Pencil, and Eraser paint a mask; the
            // other painting tools refuse rather than write the layer's pixels.
            if crate::cxxqt_object::helpers::mask_editing(rust)
                || active_pixel_layer(doc, Some(path)).is_none()
                || !active_layer_visible(doc, Some(path))
            {
                return None;
            }
            // Opened only once the stroke can start, so a refused call never
            // leaves a session for the next tool to report under its title.
            super::super::helpers::paint_timing::start(label);
            let mut stroke = match start(doc, path, rust) {
                Some(stroke) => stroke,
                None => {
                    super::super::helpers::paint_timing::report();
                    return None;
                }
            };
            stroke.set_coverage_clip(stroke_selection_clip(rust));
            Some(crate::cxxqt_object::document_session::StrokePlan::layer(
                path, stroke,
            ))
        },
    )
}

#[cfg(test)]
mod tests {
    use super::composite_surface;

    use crate::cxxqt_object::document_session::DocumentSession;
    use crate::cxxqt_object::picture::composites_so_far;
    use crate::cxxqt_object::state::PictureViewRust;
    use pictura_core::Document;

    #[test]
    fn a_read_only_consumer_composites_nothing() {
        let rgba = [40u8, 80, 120, 255].repeat(16 * 16);
        let doc = Document::from_rgba("0", 16, 16, &rgba);
        let view = PictureViewRust {
            session: DocumentSession::with_document(doc),
            ..Default::default()
        };
        let doc = view.session.doc.as_ref().expect("document");
        let whole = pictura_core::PsdRect {
            top: 0,
            left: 0,
            bottom: 16,
            right: 16,
        };
        // The canvas has presented the document, so its tiles are cached.
        let (_, missing) = view.tile_crop(pictura_render::TileSource::Composite, 0, whole);
        assert!(missing.is_empty());
        let before = composites_so_far();
        let surface = composite_surface(
            doc,
            &view,
            pictura_render::resolve_path(doc, "0")
                .expect("the layer")
                .rect,
        );
        assert_eq!(
            composites_so_far(),
            before,
            "a presented document is served from its tiles"
        );
        assert_eq!((surface.width, surface.height), (16, 16));
        assert_eq!(surface.data[0], [40, 80, 120, 255]);
    }

    #[test]
    fn color_replacement_is_unavailable_for_flat_modes() {
        use cxx_qt_lib::QString;
        for mode in ["bitmap", "indexed", "multichannel"] {
            assert!(
                !super::color_replacement_available(&QString::from(mode)),
                "{mode}"
            );
        }
        for mode in ["rgb", "grayscale", "cmyk", "lab", "duotone"] {
            assert!(
                super::color_replacement_available(&QString::from(mode)),
                "{mode}"
            );
        }
    }
}
