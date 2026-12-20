//! The opcodes that change each sample's value in place: `MapTable`,
//! `MapPolynomial`, `DeltaPerRow/Column`, `ScalePerRow/Column` and
//! `GainMap`.

use super::{AreaSpec, Image, Reader, Rect, Sample};
use crate::dng::invalid;
use crate::error::PsdError;

/// The specification's ceiling on a polynomial's degree.
const MAX_DEGREE: u32 = 8;
/// Gain map points (rows × columns × planes) one opcode may hold.
const MAX_GAIN_POINTS: usize = 1_000_000;

/// A map opcode's 65536-entry lookup, after its area.
pub(super) fn read_map(p: &mut Reader, table: bool) -> Result<Vec<u16>, PsdError> {
    if table {
        let size = p.usize()?;
        if size == 0 {
            return Err(invalid("empty MapTable"));
        }
        let table: Vec<u16> = p
            .take(size.checked_mul(2).ok_or(PsdError::Truncated)?)?
            .as_chunks::<2>()
            .0
            .iter()
            .map(|&b| u16::from_be_bytes(b))
            .collect();
        return Ok(table_lut(&table));
    }
    let degree = p.u32()?;
    if degree > MAX_DEGREE {
        return Err(invalid("MapPolynomial degree"));
    }
    let coefficients: Vec<f64> = (0..=degree).map(|_| p.f64()).collect::<Result<_, _>>()?;
    Ok(polynomial_lut(&coefficients))
}

/// The 65536-entry lookup of `Σ cᵢ xⁱ` over `x = v / 65535`, clipped to 0–1.
fn polynomial_lut(coefficients: &[f64]) -> Vec<u16> {
    (0..=65535u32)
        .map(|v| {
            let x = v as f64 / 65535.0;
            let y = coefficients.iter().rev().fold(0.0, |acc, &c| acc * x + c);
            (y.clamp(0.0, 1.0) * 65535.0).round() as u16
        })
        .collect()
}

/// A table's lookup: values past its end take its last entry.
fn table_lut(table: &[u16]) -> Vec<u16> {
    (0..=65535usize)
        .map(|v| table[v.min(table.len() - 1)])
        .collect()
}

/// `DeltaPerRow/Column` (added) or `ScalePerRow/Column` (multiplied): one
/// value per reached row or column.
pub(super) struct Line {
    area: AreaSpec,
    per_row: bool,
    scale: bool,
    values: Vec<f32>,
}

impl Line {
    pub(super) fn read(p: &mut Reader, per_row: bool, scale: bool) -> Result<Line, PsdError> {
        let area = AreaSpec::read(p)?;
        let count = p.usize()?;
        let r = area.rect;
        let expected = if per_row {
            r.bottom.saturating_sub(r.top).div_ceil(area.row_pitch)
        } else {
            r.right.saturating_sub(r.left).div_ceil(area.col_pitch)
        };
        if count != expected {
            return Err(invalid("per-row or per-column count"));
        }
        let values = (0..p.count(count, 4)?)
            .map(|_| p.f32())
            .collect::<Result<_, _>>()?;
        Ok(Line {
            area,
            per_row,
            scale,
            values,
        })
    }

    pub(super) fn apply<T: Sample>(&self, samples: &mut [T], image: Image, bounds: Rect) {
        let a = &self.area;
        self.area.for_each(samples, image, bounds, |x, y, _, s| {
            let i = if self.per_row {
                (y - a.rect.top) / a.row_pitch
            } else {
                (x - a.rect.left) / a.col_pitch
            };
            let v = self.values[i] as f64;
            let u = s.unit();
            *s = T::from_unit(if self.scale { u * v } else { u + v });
        });
    }
}

/// `GainMap`: a grid of gains over the bounds, mixed bilinearly.
pub(super) struct GainMap {
    area: AreaSpec,
    points_v: usize,
    points_h: usize,
    spacing_v: f64,
    spacing_h: f64,
    origin_v: f64,
    origin_h: f64,
    map_planes: usize,
    /// `[v][h][plane]`.
    gains: Vec<f32>,
}

impl GainMap {
    pub(super) fn read(p: &mut Reader) -> Result<GainMap, PsdError> {
        let area = AreaSpec::read(p)?;
        let (points_v, points_h) = (p.usize()?, p.usize()?);
        let (spacing_v, spacing_h) = (p.f64()?, p.f64()?);
        let (origin_v, origin_h) = (p.f64()?, p.f64()?);
        let map_planes = p.usize()?;
        let total = points_v
            .checked_mul(points_h)
            .and_then(|n| n.checked_mul(map_planes))
            .filter(|&n| n <= MAX_GAIN_POINTS)
            .ok_or_else(|| invalid("too many gain map points"))?;
        let spacing_ok = |points: usize, spacing: f64| points == 1 || spacing > 0.0;
        if total == 0
            || !spacing_ok(points_v, spacing_v)
            || !spacing_ok(points_h, spacing_h)
            || ![origin_v, origin_h, spacing_v, spacing_h]
                .iter()
                .all(|v| v.is_finite())
        {
            return Err(invalid("gain map grid"));
        }
        let gains = (0..p.count(total, 4)?)
            .map(|_| p.f32())
            .collect::<Result<_, _>>()?;
        Ok(GainMap {
            area,
            points_v,
            points_h,
            spacing_v,
            spacing_h,
            origin_v,
            origin_h,
            map_planes,
            gains,
        })
    }

    /// The map position along one axis: `(rel − origin) / spacing`, clamped
    /// to the map, as the lower index and the weight of the next.
    fn index(rel: f64, origin: f64, spacing: f64, points: usize) -> (usize, usize, f64) {
        if points == 1 {
            return (0, 0, 0.0);
        }
        let f = ((rel - origin) / spacing).clamp(0.0, (points - 1) as f64);
        let i = (f.floor() as usize).min(points - 1);
        (i, (i + 1).min(points - 1), f - i as f64)
    }

    fn gain(&self, rel_v: f64, rel_h: f64, plane: usize) -> f64 {
        let (v0, v1, tv) = Self::index(rel_v, self.origin_v, self.spacing_v, self.points_v);
        let (h0, h1, th) = Self::index(rel_h, self.origin_h, self.spacing_h, self.points_h);
        let mp = plane.min(self.map_planes - 1);
        let g =
            |v: usize, h: usize| self.gains[(v * self.points_h + h) * self.map_planes + mp] as f64;
        let top = g(v0, h0) * (1.0 - th) + g(v0, h1) * th;
        let bottom = g(v1, h0) * (1.0 - th) + g(v1, h1) * th;
        top * (1.0 - tv) + bottom * tv
    }

    pub(super) fn apply<T: Sample>(&self, samples: &mut [T], image: Image, bounds: Rect) {
        let (bw, bh) = (bounds.width() as f64, bounds.height() as f64);
        self.area
            .for_each(samples, image, bounds, |x, y, plane, s| {
                let rel_v = (y as f64 + 0.5 - bounds.top as f64) / bh;
                let rel_h = (x as f64 + 0.5 - bounds.left as f64) / bw;
                let g = self.gain(rel_v, rel_h, plane - self.area.plane);
                *s = T::from_unit(s.unit() * g);
            });
    }
}
