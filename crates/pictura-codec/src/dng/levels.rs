//! Linearization and black/white normalization of the decoded sensor plane,
//! cropped to the active area.

use rayon::prelude::*;

use super::RawPlane;

pub(super) struct Levels {
    pub linearization: Option<Vec<u16>>,
    /// `BlackLevel`, `rows × cols`, row-major.
    pub black: Vec<f64>,
    pub black_rows: usize,
    pub black_cols: usize,
    /// Per active-area row and column; empty when absent.
    pub delta_v: Vec<f64>,
    pub delta_h: Vec<f64>,
    pub white: f64,
}

/// Active-area rectangle in raw-image coordinates.
#[derive(Clone, Copy)]
pub(super) struct Area {
    pub top: usize,
    pub left: usize,
    pub width: usize,
    pub height: usize,
}

/// `round((v − black) · 65535 / (white − black))` clamped to 0–65535; a
/// zero range is a step at white. NaN reads 0 (a saturating cast).
pub(super) fn level(v: f64, black: f64, white: f64) -> u16 {
    let range = white - black;
    let n = if range > 0.0 {
        ((v - black) * 65535.0 / range).round()
    } else if v >= white {
        65535.0
    } else {
        0.0
    };
    n.clamp(0.0, 65535.0) as u16
}

/// Normalizes `raw` (`raw_width` wide) into a new active-area plane. The
/// `LinearizationTable` applies to integer samples only; float values above
/// white clip. `ponytail:` no above-white (HDR) range is kept.
pub(super) fn normalize_plane(
    raw: &RawPlane,
    raw_width: usize,
    area: Area,
    levels: &Levels,
) -> Vec<u16> {
    match raw {
        RawPlane::Int(plane) => normalize(plane, raw_width, area, levels),
        RawPlane::Float(plane) => normalize_with(plane, raw_width, area, levels, |v: f32| v as f64),
    }
}

/// `normalize_plane` for an integer plane, as the vendor readers decode it.
pub(super) fn normalize(raw: &[u16], raw_width: usize, area: Area, levels: &Levels) -> Vec<u16> {
    normalize_with(raw, raw_width, area, levels, |v: u16| {
        let v = match &levels.linearization {
            Some(table) => table[(v as usize).min(table.len() - 1)],
            None => v,
        };
        v as f64
    })
}

fn normalize_with<T: Copy + Sync>(
    raw: &[T],
    raw_width: usize,
    area: Area,
    levels: &Levels,
    value: impl Fn(T) -> f64 + Sync,
) -> Vec<u16> {
    let mut out = vec![0u16; area.width * area.height];
    if area.width == 0 {
        return out;
    }
    out.par_chunks_mut(area.width)
        .enumerate()
        .for_each(|(y, dst)| {
            let src = &raw[(area.top + y) * raw_width + area.left..][..area.width];
            let row_black =
                &levels.black[(y % levels.black_rows) * levels.black_cols..][..levels.black_cols];
            let delta_v = levels.delta_v.get(y).copied().unwrap_or(0.0);
            for (x, (d, &v)) in dst.iter_mut().zip(src).enumerate() {
                let black = row_black[x % levels.black_cols]
                    + delta_v
                    + levels.delta_h.get(x).copied().unwrap_or(0.0);
                *d = level(value(v), black, levels.white);
            }
        });
    out
}
