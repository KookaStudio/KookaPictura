//! Adjustment operations for Kooka Pictura.
//!
//! M4 scope: the destructive `Image > Adjustments` math as pure functions over a
//! planar 8-bit [`PixelBuffer`] (channels 3 or 4; alpha is never modified).
//! Specs live in `docs/04-image-ops/adjustments/`. Adjustment *layers* (model,
//! PSD serialization, compositor integration) are a later task.
//!
//! The closed kernels are approximated where the specs say so; each
//! approximation is marked inline. Everything is deterministic and returns
//! [`AdjustError`] instead of panicking on bad input.

mod apply;
mod auto;
mod auto_fit;
mod bc_curve;
pub use auto_fit::{AutoHistogram, AutoTransfer};
mod color;
mod common;
mod hdr_toning;
mod light;
mod lut;
mod match_color;
mod native;
mod pictura_raw;
mod pixels;
mod replace_color;
mod shadow_highlight;
mod tonal;
mod types;
mod variations;

#[cfg(test)]
mod tests;

pub use apply::{
    adjustment_lut, apply, apply_in_mode, apply_with_coverage, apply_with_coverage_in_mode,
    gradient_luma_index, AdjustmentLut,
};
pub use bc_curve::{
    apply_brightness_contrast_with_pivot, brightness_contrast_pivot, luma_sum, pivot_from_luma_sum,
};
pub use color::{apply_channel_mixer_ink, hue_range_weight};
pub use hdr_toning::{exposure_gamma, tone_map, ExposureGamma, HdrToneMap, LocalAdaptationParams};
pub use lut::parse_cube;
pub use match_color::{
    match_color_stats, MatchColorAccumulator, MatchColorParams, MatchColorStats,
};
pub use native::{apply_native, apply_native_in_mode};
pub use pictura_raw::{
    raw_geometry_size, raw_tile_halo, render_pictura_raw, render_pictura_raw_rgb16,
    render_pictura_raw_rgb16_sized, render_pictura_raw_rgb16_with_depth, with_raw_tile,
};
pub use replace_color::{
    replace_color_mask, replace_color_result, replace_color_shift_for, ReplaceColorParams,
    ReplaceColorSample,
};
pub use types::{
    AdjustError, Adjustment, AutoKind, BlackWhiteParams, BrightnessContrastParams,
    ChannelMixerParams, ClarityDehazeParams, ColorBalanceMode, ColorBalanceParams, ColorLookupKind,
    ColorLookupParams, CurvesParams, ExposureParams, GradientFillParams, GradientKind,
    GradientMapParams, GradientStop, HueRange, HueSaturationParams, LevelsChannel, LevelsParams,
    LightParams, Lut3d, OpacityStop, PatternFillParams, PhotoFilterParams, SelectiveColorMethod,
    SelectiveColorParams, SelectiveRange, ShadowsHighlightsOptions, ShadowsHighlightsParams,
    VariationsBand, VariationsParams, VibranceParams,
};
