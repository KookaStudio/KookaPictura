//! Rec.601 luma on encoded samples. No transfer curve or range conversion.

pub use pictura_core::rec601::{luma, luma_milli, rec601_luma, LUMA};

/// Rec.601 coefficients for operations that process one channel at a time.
pub const LUMA_F32: [f32; 3] = [LUMA[0] as f32, LUMA[1] as f32, LUMA[2] as f32];

/// Single-precision counterpart of [`luma`], including the intermediate products.
pub fn luma_f32(r: f32, g: f32, b: f32) -> f32 {
    LUMA_F32[0] * r + LUMA_F32[1] * g + LUMA_F32[2] * b
}

/// Floating luma on the original byte scale for interleaved filter samples.
pub fn luma_rgb8(r: u8, g: u8, b: u8) -> f32 {
    luma_f32(f32::from(r), f32::from(g), f32::from(b))
}
