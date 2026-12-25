//! Shared with pictura-core, which needs byte luma without the ICC library.

pub(super) const WEIGHTS: [u32; 3] = [299, 587, 114];
pub const LUMA: [f64; 3] = [
    WEIGHTS[0] as f64 / 1000.0,
    WEIGHTS[1] as f64 / 1000.0,
    WEIGHTS[2] as f64 / 1000.0,
];

/// Rec.601 luma of encoded RGB, preserving the input scale without rounding.
pub fn luma(r: f64, g: f64, b: f64) -> f64 {
    LUMA[0] * r + LUMA[1] * g + LUMA[2] * b
}

/// Rec.601 luma of encoded RGB bytes, rounded to nearest (ties up).
pub fn rec601_luma(r: u8, g: u8, b: u8) -> u8 {
    luma(f64::from(r), f64::from(g), f64::from(b))
        .round()
        .clamp(0.0, 255.0) as u8
}
