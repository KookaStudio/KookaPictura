//! SVG gradients as gradient fills.
//!
//! A gradient fill has no endpoints: it is centred on the layer rectangle (the
//! canvas, for a shape layer) with an angle and a scale. See
//! `fill::gradient_rgba` for the geometry inverted here.

use pictura_adjust::{GradientFillParams, GradientKind, GradientStop};
use resvg::usvg::{self, SpreadMethod, Transform};

use super::geometry::uniform_scale;
use crate::ShapeFill;

const LAST: f64 = 4096.0;
/// The scales, in percent, a refitted gradient may use.
const SCALES: std::ops::RangeInclusive<f64> = 1.0..=1000.0;

/// `(offset, colour)` stops, or `None` when the fill model cannot hold them.
fn stops(gradient: &usvg::BaseGradient) -> Option<Vec<(f64, [u8; 3])>> {
    let plain = gradient.spread_method() == SpreadMethod::Pad
        && gradient.color_interpolation() == usvg::ColorInterpolation::SRGB
        && gradient.stops().iter().all(|s| s.opacity().to_u8() == 255);
    plain.then(|| {
        gradient
            .stops()
            .iter()
            .map(|s| {
                let c = s.color();
                (f64::from(s.offset().get()), [c.red, c.green, c.blue])
            })
            .collect()
    })
}

fn colour_at(stops: &[(f64, [u8; 3])], t: f64) -> [u8; 3] {
    let after = stops.partition_point(|&(offset, _)| offset <= t);
    match (after.checked_sub(1).map(|i| stops[i]), stops.get(after)) {
        (Some((a, from)), Some(&(b, to))) => {
            let k = (t - a) / (b - a);
            std::array::from_fn(|i| {
                (f64::from(from[i]) + (f64::from(to[i]) - f64::from(from[i])) * k).round() as u8
            })
        }
        (Some((_, colour)), None) | (None, Some(&(_, colour))) => colour,
        (None, None) => [0; 3],
    }
}

/// Stops at strictly increasing PSD locations; a hard edge takes two
/// neighbouring ones.
fn quantized(stops: &[(f64, [u8; 3])]) -> Vec<GradientStop> {
    let mut out: Vec<GradientStop> = Vec::with_capacity(stops.len());
    for &(at, color) in stops {
        let mut location = (at * LAST).round().clamp(0.0, LAST) as u16;
        if let Some(last) = out.last_mut() {
            if location <= last.location {
                location = last.location + 1;
            }
            if f64::from(location) > LAST {
                last.location -= 1;
                location = LAST as u16;
            }
        }
        out.push(GradientStop { location, color });
    }
    out.dedup_by(|b, a| b.location <= a.location);
    out
}

fn fill(
    kind: GradientKind,
    stops: &[(f64, [u8; 3])],
    angle_deg: f64,
    scale: f64,
) -> Option<ShapeFill> {
    if stops.iter().all(|s| s.1 == stops[0].1) {
        return Some(ShapeFill::Solid(stops[0].1));
    }
    SCALES.contains(&scale).then(|| {
        ShapeFill::Gradient(GradientFillParams {
            stops: quantized(stops),
            reverse: false,
            kind,
            angle_deg: angle_deg as f32,
            scale: scale as f32,
        })
    })
}

/// `g` as a fill of a `width` x `height` canvas; `transform` maps the
/// gradient's own coordinates to the document's.
pub(super) fn linear(
    g: &usvg::LinearGradient,
    transform: Transform,
    width: u32,
    height: u32,
) -> Option<ShapeFill> {
    let stops = stops(g)?;
    stops.first()?;
    if width < 2 || height < 2 {
        return None;
    }
    let (w, h) = (f64::from(width), f64::from(height));
    // The gradient position at document point p is `gx * p.x + gy * p.y + c`.
    let [sx, ky, kx, sy, tx, ty] = inverse(transform)?;
    let (x1, y1) = (f64::from(g.x1()), f64::from(g.y1()));
    let (dx, dy) = (f64::from(g.x2()) - x1, f64::from(g.y2()) - y1);
    let length = dx * dx + dy * dy;
    let gx = (sx * dx + ky * dy) / length;
    let gy = (kx * dx + sy * dy) / length;
    let c = ((tx - x1) * dx + (ty - y1) * dy) / length;

    // The renderer stretches pixel origins over the whole rectangle.
    let (px, py) = (gx * (w - 1.0) / w, gy * (h - 1.0) / h);
    let slope = px.hypot(py);
    if !slope.is_finite() || slope <= 0.0 {
        return None;
    }
    let angle = (-py).atan2(px).to_degrees().rem_euclid(360.0);
    let ratio = angle.rem_euclid(90.0) / 90.0;
    let reference = (1.0 - ratio) * w + ratio * h;
    let centre = gx * w / 2.0 + gy * h / 2.0 + c;

    if (centre - 0.5).abs() < 2e-3 {
        let scale = 100.0 / (slope * reference);
        if SCALES.contains(&scale) {
            return fill(GradientKind::Linear, &stops, angle, scale);
        }
    }
    // Refit the ramp to run from one corner of the canvas to the other.
    let span = (px.abs() * w + py.abs() * h) / slope;
    let rate = 1.0 / (slope * span);
    let position = |t: f64| 0.5 + rate * (t - centre);
    let offset = |z: f64| centre + (z - 0.5) / rate;
    let mut moved = vec![(0.0, colour_at(&stops, offset(0.0)))];
    moved.extend(
        stops
            .iter()
            .map(|&(t, colour)| (position(t), colour))
            .filter(|&(z, _)| z > 0.0 && z < 1.0),
    );
    moved.push((1.0, colour_at(&stops, offset(1.0))));
    fill(
        GradientKind::Linear,
        &moved,
        angle,
        100.0 * span / reference,
    )
}

/// As [`linear`], for a circle centred on the canvas.
pub(super) fn radial(
    g: &usvg::RadialGradient,
    t: Transform,
    width: u32,
    height: u32,
) -> Option<ShapeFill> {
    let stops = stops(g)?;
    stops.first()?;
    let concentric = g.fx() == g.cx() && g.fy() == g.cy() && g.fr().get() == 0.0;
    if !concentric || width < 2 || height < 2 {
        return None;
    }
    let (w, h) = (f64::from(width), f64::from(height));
    let (cx, cy) = (f64::from(g.cx()), f64::from(g.cy()));
    let x = f64::from(t.sx) * cx + f64::from(t.kx) * cy + f64::from(t.tx);
    let y = f64::from(t.ky) * cx + f64::from(t.sy) * cy + f64::from(t.ty);
    if (x - w / 2.0).abs() > 0.25 || (y - h / 2.0).abs() > 0.25 {
        return None;
    }
    let radius = f64::from(g.r().get()) * uniform_scale(t)?;
    fill(
        GradientKind::Radial,
        &stops,
        0.0,
        200.0 * radius / (w - 1.0),
    )
}

/// The inverse of `t` as `[sx, ky, kx, sy, tx, ty]`, in `f64`.
fn inverse(t: Transform) -> Option<[f64; 6]> {
    let [sx, ky, kx, sy, tx, ty] = [t.sx, t.ky, t.kx, t.sy, t.tx, t.ty].map(f64::from);
    let det = sx * sy - kx * ky;
    if !det.is_finite() || det == 0.0 {
        return None;
    }
    Some([
        sy / det,
        -ky / det,
        -kx / det,
        sx / det,
        (kx * ty - sy * tx) / det,
        (ky * tx - sx * ty) / det,
    ])
}
