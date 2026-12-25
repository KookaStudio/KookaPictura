//! Rec.601 luma on encoded samples. No transfer curve or range conversion.

mod byte;
pub use byte::{luma, rec601_luma, LUMA};

/// Single-precision counterpart of [`luma`], including the intermediate products.
pub fn luma_f32(r: f32, g: f32, b: f32) -> f32 {
    LUMA[0] as f32 * r + LUMA[1] as f32 * g + LUMA[2] as f32 * b
}

/// Floating luma on the original byte scale for interleaved filter samples.
pub fn luma_rgb8(r: u8, g: u8, b: u8) -> f32 {
    luma_f32(f32::from(r), f32::from(g), f32::from(b))
}

/// Exact byte luma in thousandths for ranking, accumulating or truncating.
pub fn luma_milli(r: u8, g: u8, b: u8) -> u32 {
    let [wr, wg, wb] = byte::WEIGHTS;
    wr * u32::from(r) + wg * u32::from(g) + wb * u32::from(b)
}
