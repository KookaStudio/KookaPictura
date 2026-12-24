//! Properties adapts the codec schema to the application preset catalogue.

use crate::color_lookup_presets::COLOR_LOOKUP_PRESETS;
use crate::decode_adjustment;
use pictura_adjust::Adjustment;
use pictura_codec::adjustment_params::{self, AdjustmentEdit};
pub use pictura_codec::adjustment_params::{
    curve_points, set_curve_points, AdjustmentEditor, AdjustmentParam, ParamKind,
};
pub use pictura_codec::{hue_saturation_band, set_hue_saturation_band};
use pictura_core::AdjustmentData;

/// The Properties page for an adjustment or fill layer's block; `None` when
/// the block does not decode.
pub fn adjustment_editor(data: &AdjustmentData) -> Option<AdjustmentEditor> {
    adjustment_editor_in_mode(data, false)
}

/// As [`adjustment_editor`], reading the block as a CMYK document when `cmyk`.
pub fn adjustment_editor_in_mode(data: &AdjustmentData, cmyk: bool) -> Option<AdjustmentEditor> {
    adjustment_params::describe(data, cmyk, &COLOR_LOOKUP_PRESETS)
}

/// `data` with parameter `key` set to `value` (clamped to its range), or
/// `None` for an unknown key or a result that would not decode (Levels'
/// input black past its white).
pub fn set_adjustment_param(
    data: &AdjustmentData,
    key: &str,
    value: f64,
) -> Option<AdjustmentData> {
    set_adjustment_param_in_mode(data, key, value, false)
}

/// As [`set_adjustment_param`], reading the block as a CMYK document when
/// `cmyk`. Toggling `monochrome` rebuilds the RGB form instead of patching a
/// field, because the block cannot carry the hidden per-output rows.
pub fn set_adjustment_param_in_mode(
    data: &AdjustmentData,
    key: &str,
    value: f64,
    cmyk: bool,
) -> Option<AdjustmentData> {
    match adjustment_params::edit(data, key, value, cmyk, &COLOR_LOOKUP_PRESETS)? {
        AdjustmentEdit::Block(block) => Some(block),
        AdjustmentEdit::Preset(index) => crate::set_color_lookup_preset(data, index),
    }
}

/// Every parameter back to its default, and a Curves layer back to the
/// identity line.
pub fn reset_adjustment(data: &AdjustmentData) -> Option<AdjustmentData> {
    reset_adjustment_in_mode(data, false)
}

/// As [`reset_adjustment`], reading the block as a CMYK document when `cmyk`.
pub fn reset_adjustment_in_mode(data: &AdjustmentData, cmyk: bool) -> Option<AdjustmentData> {
    let editor = adjustment_editor_in_mode(data, cmyk)?;
    if matches!(decode_adjustment(data)?, Adjustment::HueSaturation(_)) {
        return Some(crate::encode_hue_saturation(0, 0, 0));
    }
    let mut out = data.clone();
    if editor.curves {
        out = crate::encode_curves(&[(0, 0), (255, 255)], None, None, None);
    }
    for param in &editor.params {
        out = set_adjustment_param_in_mode(&out, &param.key, param.default, cmyk).unwrap_or(out);
    }
    Some(out)
}

#[cfg(test)]
#[path = "adjustment_params_tests.rs"]
mod tests;
