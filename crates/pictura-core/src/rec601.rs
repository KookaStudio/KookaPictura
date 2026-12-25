//! Rec.601 arithmetic shared with the color crate without depending on its ICC library.

const WEIGHTS: [u32; 3] = [299, 587, 114];
/// Encoded RGB weights in channel order.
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

/// Exact byte luma in thousandths for ranking, accumulating or truncating.
pub fn luma_milli(r: u8, g: u8, b: u8) -> u32 {
    let [wr, wg, wb] = WEIGHTS;
    wr * u32::from(r) + wg * u32::from(g) + wb * u32::from(b)
}
