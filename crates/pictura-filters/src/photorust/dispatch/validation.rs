use std::ops::RangeInclusive;

use crate::{Filter, FilterError, TextureOptions};

fn bad(what: &str) -> FilterError {
    FilterError::InvalidParams(format!("{what} is out of range"))
}

fn check<T: PartialOrd + Copy>(
    what: &str,
    v: T,
    range: RangeInclusive<T>,
) -> Result<(), FilterError> {
    if range.contains(&v) {
        Ok(())
    } else {
        Err(bad(what))
    }
}

pub(super) fn check_f(what: &str, v: f64, range: RangeInclusive<f64>) -> Result<(), FilterError> {
    if v.is_finite() && range.contains(&v) {
        Ok(())
    } else {
        Err(bad(what))
    }
}

pub(super) fn check_slot(filter: &Filter, slot: &str, value: f64) -> Result<(), FilterError> {
    let range = filter
        .kind()
        .spec()
        .range_for_key(slot)
        .ok_or_else(|| bad("parameter slot"))?;
    if value.is_finite() && range.contains(&value) {
        Ok(())
    } else {
        Err(bad("filter parameter"))
    }
}

/// Texture options: `scaling 50..=200`, `relief 0..=50`, light `0..=7`.
pub(super) fn check_texture(t: &TextureOptions) -> Result<(), FilterError> {
    check("texture scaling", t.scaling, 50..=200)?;
    check("texture relief", t.relief, 0..=50)?;
    check("texture light direction", t.light_direction, 0..=7)
}

pub(super) fn check_wave(
    generators: u32,
    wavelength: (f64, f64),
    amplitude: (f64, f64),
    scale: (f64, f64),
) -> Result<(), FilterError> {
    check("wave generators", generators, 1..=999)?;
    check_f("wave wavelength", wavelength.0, 1.0..=998.0)?;
    check_f("wave amplitude", amplitude.0, 1.0..=998.0)?;
    check_f(
        "wave wavelength max",
        wavelength.1,
        wavelength.0 + 1.0..=999.0,
    )?;
    check_f("wave amplitude max", amplitude.1, amplitude.0 + 1.0..=999.0)?;
    check_f("wave scale", scale.0, 1.0..=100.0)?;
    check_f("wave scale", scale.1, 1.0..=100.0)
}

/// Shear's control-point curve: at least two finite `(position, offset)`
/// points, both in `-1..=1`, with `position` strictly increasing top to
/// bottom.
pub(super) fn check_shear_curve(curve: &[(f64, f64)]) -> Result<(), FilterError> {
    if curve.len() < 2 {
        return Err(FilterError::InvalidParams(format!(
            "shear curve needs at least two points, got {}",
            curve.len()
        )));
    }
    for (i, &(position, offset)) in curve.iter().enumerate() {
        if !position.is_finite() || !offset.is_finite() {
            return Err(FilterError::InvalidParams(format!(
                "shear curve point {i} must be finite"
            )));
        }
        if !(-1.0..=1.0).contains(&position) || !(-1.0..=1.0).contains(&offset) {
            return Err(FilterError::InvalidParams(format!(
                "shear curve point {i} must have position and offset within -1.0..=1.0"
            )));
        }
        if i > 0 && position <= curve[i - 1].0 {
            return Err(FilterError::InvalidParams(format!(
                "shear curve position must strictly increase at point {i}"
            )));
        }
    }
    Ok(())
}

pub(super) fn check_brush(size: u8, detail: u8, texture: u8) -> Result<(), FilterError> {
    check("brush size", size, 0..=10)?;
    check("brush detail", detail, 0..=10)?;
    check("brush texture", texture, 1..=3)
}
