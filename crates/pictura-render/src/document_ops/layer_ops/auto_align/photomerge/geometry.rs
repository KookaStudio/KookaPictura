use pictura_core::PsdRect;

use super::super::projection::{self, Kind};
use super::{apply_h, invert_h, Error, Matrix};

pub(super) const IDENTITY: Matrix = [1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0];

#[derive(Clone, Copy)]
pub(super) struct Curved {
    pub kind: Kind,
    pub focal: f64,
    pub centre: (f64, f64),
}

pub(super) fn project(curved: Option<Curved>, x: f64, y: f64) -> Option<(f64, f64)> {
    match curved {
        None => Some((x, y)),
        Some(c) => projection::project(c.kind, x, y, c.focal, c.centre),
    }
}

pub(super) fn unproject(curved: Option<Curved>, x: f64, y: f64) -> Option<(f64, f64)> {
    let Some(c) = curved else {
        return Some((x, y));
    };
    let limit = c.focal * std::f64::consts::FRAC_PI_2;
    if x.abs() >= limit || (c.kind == Kind::Spherical && y.abs() >= limit) {
        return None;
    }
    projection::unproject(c.kind, x, y, c.focal, c.centre)
}

pub(super) struct Map {
    pub h: Matrix,
    pub inv: Matrix,
    pub curved: Option<Curved>,
}

impl Map {
    pub fn new(h: Matrix, curved: Option<Curved>) -> Option<Self> {
        if h.iter().any(|v| !v.is_finite()) {
            return None;
        }
        let inv = invert_h(&h)?;
        inv.iter()
            .all(|v| v.is_finite())
            .then_some(Self { h, inv, curved })
    }

    pub fn forward(&self, x: f64, y: f64) -> Option<(f64, f64)> {
        let (x, y) = project(self.curved, x, y)?;
        apply_h(&self.h, x, y)
    }

    pub fn inverse(&self, x: f64, y: f64) -> Option<(f64, f64)> {
        let (x, y) = apply_h(&self.inv, x, y)?;
        unproject(self.curved, x, y)
    }

    pub fn bounds(&self, width: i32, height: i32) -> Result<[f64; 4], Error> {
        let (w, h) = (f64::from(width), f64::from(height));
        let axis = self.curved.map_or(0.0, |c| c.centre.0.clamp(0.0, w));
        let mut source = Extent::empty();
        for x in [0.0, w, axis] {
            for y in [0.0, h] {
                let (u, v) = project(self.curved, x, y).ok_or(Error::Projection)?;
                source.include(u, v);
            }
        }
        let mut output = Extent::empty();
        let mut sign = None;
        let det = determinant(&self.h);
        if !det.is_finite() {
            return Err(Error::Projection);
        }
        for (x, y) in source.corners() {
            let den = self.h[6] * x + self.h[7] * y + self.h[8];
            if !den.is_finite()
                || den.abs() < 1e-8
                || sign.is_some_and(|previous| previous != den.is_sign_positive())
                || det.is_sign_positive() != den.is_sign_positive()
            {
                return Err(Error::Projection);
            }
            sign = Some(den.is_sign_positive());
            let (u, v) = apply_h(&self.h, x, y).ok_or(Error::Projection)?;
            if !u.is_finite() || !v.is_finite() {
                return Err(Error::Projection);
            }
            output.include(u, v);
        }
        // Verify a forward evaluation independently of the projected enclosure.
        self.forward(w * 0.5, h * 0.5).ok_or(Error::Projection)?;
        Ok(output.0)
    }
}

fn determinant(h: &Matrix) -> f64 {
    h[0] * (h[4] * h[8] - h[5] * h[7]) - h[1] * (h[3] * h[8] - h[5] * h[6])
        + h[2] * (h[3] * h[7] - h[4] * h[6])
}

pub(super) fn multiply(left: &Matrix, right: &Matrix) -> Matrix {
    std::array::from_fn(|i| {
        let (row, col) = (i / 3, i % 3);
        (0..3).map(|k| left[3 * row + k] * right[3 * k + col]).sum()
    })
}

pub(super) struct Extent([f64; 4]);

impl Extent {
    pub fn empty() -> Self {
        Self([
            f64::INFINITY,
            f64::INFINITY,
            f64::NEG_INFINITY,
            f64::NEG_INFINITY,
        ])
    }

    pub fn include(&mut self, x: f64, y: f64) {
        self.0[0] = self.0[0].min(x);
        self.0[1] = self.0[1].min(y);
        self.0[2] = self.0[2].max(x);
        self.0[3] = self.0[3].max(y);
    }

    pub fn spans(&self, size: f64) -> bool {
        self.0[2] - self.0[0] >= size && self.0[3] - self.0[1] >= size
    }

    fn corners(&self) -> [(f64, f64); 4] {
        let [l, t, r, b] = self.0;
        [(l, t), (r, t), (r, b), (l, b)]
    }
}

pub(super) fn check_field(bounds: &[[f64; 4]], kind: Kind, focal: f64) -> Result<(), Error> {
    let mut full = Extent::empty();
    for &[l, t, r, b] in bounds {
        full.include(l, t);
        full.include(r, b);
    }
    let [l, t, r, b] = full.0;
    let limit = std::f64::consts::PI * focal;
    if r - l >= limit || (kind == Kind::Spherical && b - t >= limit) {
        return Err(Error::Projection);
    }
    Ok(())
}

pub(super) struct OutputBounds {
    pub union: PsdRect,
    pub layers: Vec<PsdRect>,
    pub width: u32,
    pub height: u32,
    pub layer_pixels: u64,
}

pub(super) fn checked_bounds(raw: &[[f64; 4]]) -> Result<OutputBounds, Error> {
    fn integer(coord: f64) -> Result<i32, Error> {
        if coord.is_finite() && coord >= f64::from(i32::MIN) && coord <= f64::from(i32::MAX) {
            Ok(coord as i32)
        } else {
            Err(Error::OutputLimit)
        }
    }
    fn size(bounds: PsdRect) -> Result<(u32, u32), Error> {
        let w = i64::from(bounds.right) - i64::from(bounds.left);
        let h = i64::from(bounds.bottom) - i64::from(bounds.top);
        if !(1..=16_384).contains(&w) || !(1..=16_384).contains(&h) {
            return Err(Error::OutputLimit);
        }
        Ok((w as u32, h as u32))
    }
    let mut union: Option<PsdRect> = None;
    let mut layers = Vec::with_capacity(raw.len());
    let mut pixels = 0u64;
    for &[l, t, r, b] in raw {
        let layer = PsdRect {
            left: integer(l.floor())?,
            top: integer(t.floor())?,
            right: integer(r.ceil())?,
            bottom: integer(b.ceil())?,
        };
        let (w, h) = size(layer)?;
        pixels = pixels
            .checked_add(u64::from(w) * u64::from(h))
            .ok_or(Error::OutputLimit)?;
        union = Some(match union {
            None => layer,
            Some(u) => PsdRect {
                left: u.left.min(layer.left),
                top: u.top.min(layer.top),
                right: u.right.max(layer.right),
                bottom: u.bottom.max(layer.bottom),
            },
        });
        layers.push(layer);
    }
    let union = union.ok_or(Error::OutputLimit)?;
    let (width, height) = size(union)?;
    if pixels > 32_000_000 || u64::from(width) * u64::from(height) > 24_000_000 {
        return Err(Error::OutputLimit);
    }
    Ok(OutputBounds {
        union,
        layers,
        width,
        height,
        layer_pixels: pixels,
    })
}
