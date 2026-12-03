//! CPU approximations of erodible and airbrush tip footprints.

use crate::tip::TipParams;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum ErodibleShape {
    Point,
    Flat,
    Round,
}

#[derive(Clone, Copy, Debug)]
pub struct ErodibleTip {
    pub shape: ErodibleShape,
    pub softness: u8,
    pub wear: f32,
}

#[derive(Clone, Copy, Debug)]
pub struct AirbrushTip {
    pub distortion: u8,
    pub granularity: u8,
    pub spatter_size: u8,
    pub spatter_amount: u8,
}

#[derive(Clone, Copy, Debug)]
pub enum MediaTip {
    Erodible(ErodibleTip),
    Airbrush(AirbrushTip),
}

impl MediaTip {
    pub(crate) fn sanitized(self) -> Self {
        match self {
            Self::Erodible(tip) => Self::Erodible(ErodibleTip {
                softness: tip.softness.min(100),
                wear: if tip.wear.is_finite() {
                    tip.wear.clamp(0.0, 1.0)
                } else {
                    0.0
                },
                ..tip
            }),
            Self::Airbrush(tip) => Self::Airbrush(AirbrushTip {
                distortion: tip.distortion.min(100),
                granularity: tip.granularity.min(100),
                spatter_size: tip.spatter_size.min(100),
                spatter_amount: tip.spatter_amount.min(100),
            }),
        }
    }

    pub(crate) fn initial_wear(self) -> f32 {
        match self {
            Self::Erodible(tip) => tip.wear,
            Self::Airbrush(_) => 0.0,
        }
    }

    pub(crate) fn contact(self, wear: f32, pressure: f32) -> f32 {
        match self {
            Self::Erodible(tip) => {
                (wear + pressure.clamp(0.0, 1.0) * f32::from(tip.softness) / 4000.0).min(1.0)
            }
            Self::Airbrush(_) => wear,
        }
    }
}

const SPRAY_EDGE: usize = 48;

pub(crate) enum MediaDab {
    Erodible { shape: ErodibleShape, wear: f32 },
    Airbrush(Box<[u8; SPRAY_EDGE * SPRAY_EDGE]>),
}

impl MediaDab {
    pub(crate) fn new(tip: MediaTip, wear: f32, pressure: f32, hardness: u8, seed: u64) -> Self {
        match tip {
            MediaTip::Erodible(tip) => Self::Erodible {
                shape: tip.shape,
                wear,
            },
            MediaTip::Airbrush(tip) => Self::Airbrush(spray(tip, pressure, hardness, seed)),
        }
    }

    pub(crate) fn coverage(&self, tip: &TipParams, dx: f32, dy: f32) -> f32 {
        let x = dx * tip.cos - dy * tip.sin;
        let y = dx * tip.sin + dy * tip.cos;
        let x = if tip.flip_x { -x } else { x } / tip.radius;
        let y = if tip.flip_y { -y } else { y } / tip.round_radius;
        if x * x + y * y >= 1.0 {
            return 0.0;
        }
        match self {
            Self::Erodible { shape, wear } => {
                let (sx, sy) = match shape {
                    ErodibleShape::Point => (0.25, 0.25),
                    ErodibleShape::Flat => (0.78, 0.19),
                    ErodibleShape::Round => (0.48, 0.48),
                };
                let nx = x / (sx + (0.95 - sx) * wear);
                let ny = y / (sy + (0.95 - sy) * wear);
                let r = if *shape == ErodibleShape::Flat {
                    (nx.powi(4) + ny.powi(4)).sqrt().sqrt()
                } else {
                    nx.hypot(ny)
                };
                ((1.0 - r) / (0.14 + 0.30 * wear)).clamp(0.0, 1.0)
            }
            Self::Airbrush(mask) => {
                let sample = |v: f32| ((v * 0.5 + 0.5) * SPRAY_EDGE as f32) as usize;
                f32::from(
                    mask[sample(y).min(SPRAY_EDGE - 1) * SPRAY_EDGE
                        + sample(x).min(SPRAY_EDGE - 1)],
                ) / 255.0
            }
        }
    }
}

fn next(seed: &mut u64) -> f32 {
    *seed = seed.wrapping_mul(6364136223846793005).wrapping_add(1);
    (*seed >> 40) as f32 / (1 << 24) as f32
}

fn spray(
    tip: AirbrushTip,
    pressure: f32,
    hardness: u8,
    mut seed: u64,
) -> Box<[u8; SPRAY_EDGE * SPRAY_EDGE]> {
    let unit = |v| f32::from(v) / 100.0;
    let spread = 0.32 + 0.60 * pressure.clamp(0.0, 1.0);
    let distortion = unit(tip.distortion);
    let granularity = unit(tip.granularity);
    let hard = unit(hardness) * 0.78;
    let centre = SPRAY_EDGE as f32 / 2.0;
    let mut mask = Box::new([0; SPRAY_EDGE * SPRAY_EDGE]);
    for (i, cell) in mask.iter_mut().enumerate() {
        let x = ((i % SPRAY_EDGE) as f32 + 0.5) / centre - 1.0;
        let y = ((i / SPRAY_EDGE) as f32 + 0.5) / centre - 1.0;
        let distance = (x - y * distortion * 0.28).hypot(y * (1.0 + distortion * 0.3));
        if distance >= spread {
            continue;
        }
        let radial = ((1.0 - distance / spread) / (1.0 - hard)).clamp(0.0, 1.0);
        let grain = 1.0 - granularity + granularity * next(&mut seed);
        *cell = (255.0 * (0.55 * radial * grain).clamp(0.0, 1.0)).round() as u8;
    }
    let amount = usize::from(tip.spatter_amount);
    let size = 0.9 + 3.7 * unit(tip.spatter_size);
    for _ in 0..amount {
        let angle = next(&mut seed) * std::f32::consts::TAU;
        let radial = next(&mut seed).sqrt() * spread * 0.88;
        let (sin, cos) = angle.sin_cos();
        let yy = sin * radial / (1.0 + distortion * 0.3);
        let xx = cos * radial + yy * distortion * 0.28;
        let x = centre * (1.0 + xx);
        let y = centre * (1.0 + yy);
        let radius = size * (0.5 + 0.5 * next(&mut seed));
        let min = |v: f32| (v - radius).floor().max(0.0) as usize;
        let max = |v: f32| ((v + radius).ceil() as usize).min(SPRAY_EDGE);
        for row in min(y)..max(y) {
            for col in min(x)..max(x) {
                let d = (col as f32 + 0.5 - x).hypot(row as f32 + 0.5 - y);
                let alpha = (255.0 * (1.0 - d / radius).clamp(0.0, 1.0)).round() as u8;
                let cell = &mut mask[row * SPRAY_EDGE + col];
                *cell = (*cell).max(alpha);
            }
        }
    }
    mask
}

#[cfg(test)]
mod tests;
