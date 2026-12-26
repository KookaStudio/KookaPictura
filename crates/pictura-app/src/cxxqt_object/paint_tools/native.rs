use super::super::layer_codec::rgba_from_argb;
use super::ffi::PaintTip;
use super::imp::{begin_native, color_replacement_available, tip_config};
use super::PictureView;
use core::pin::Pin;
use cxx_qt_lib::QString;
use pictura_paint::replace::{Limits, ReplaceMode, ReplaceOptions, Sampling};
use pictura_paint::{Stroke, StrokeConfig, StrokeKind};
use pictura_script::command::CommandParams;

pub(super) fn begin_color_replacement(
    view: Pin<&mut PictureView>,
    foreground: u32,
    background: u32,
    tip: &PaintTip,
    mode: i32,
    sampling: i32,
    limits: i32,
    tolerance: i32,
    antialias: bool,
) -> bool {
    let cfg = StrokeConfig {
        color: rgba_from_argb(foreground),
        background: rgba_from_argb(background),
        ..tip_config(tip)
    };
    let options = ReplaceOptions {
        mode: ReplaceMode::from_i32(mode).unwrap_or_default(),
        sampling: Sampling::from_i32(sampling).unwrap_or_default(),
        limits: Limits::from_i32(limits).unwrap_or_default(),
        // The bar shows a percentage; the match is per channel in 0–255.
        tolerance: (tolerance.clamp(0, 100) as f32 * 2.55).round() as u8,
        antialias,
    };
    let extra = CommandParams::new()
        .with("native_tool", "color_replacement")
        .with("foreground", foreground)
        .with("background", background)
        .with("mode", mode)
        .with("sampling", sampling)
        .with("limits", limits)
        .with("tolerance", tolerance)
        .with("antialias", antialias);
    begin_native(
        view,
        "Color Replacement Tool",
        cfg,
        extra,
        |doc, path, _| {
            let mode = crate::cxxqt_object::channels::mode_name(doc.document_color_mode());
            if !color_replacement_available(&QString::from(mode)) {
                return None;
            }
            Stroke::begin_kind(doc, path, cfg, StrokeKind::Replace(options)).ok()
        },
    )
}
