//! Gradient Map (`grdm`) decode and encode.
//!
//! Kept out of `composite.rs` so the compositor stays within its file-size
//! budget, as `color_balance.rs` is. The layout is psd-tools' `GradientMap`
//! struct.

use crate::budget::DecodeBudget;
use crate::layer_content_budget::{self, ContentError::Malformed, ContentResult};
use pictura_core::AdjustmentData;
use pictura_core::{Adjustment, GradientMapParams, GradientStop, OpacityStop};

use super::basic::{be_u16, be_u32};

/// `grdm`: the legacy Gradient Map struct (psd-tools `GradientMap`). Layout:
/// `u16` version (1 or 3), `u8` reverse, `u8` dither, a `4`-byte method when
/// version 3, a unicode name (`u32` UTF-16 char count + data), a `u16` colour
/// stop count, then each stop: `u32` location, `u32` midpoint, `u16` mode, four
/// `u16` colour components, `2` pad bytes; then a `u16` transparency stop count
/// and each: `u32` location, `u32` midpoint, `u16` opacity. The trailing
/// gradient fields are ignored, as are truncated or unordered transparency
/// stops (the map is then opaque).
///
/// ponytail: the first three components are the only colour read, reduced with
/// `>> 8` so `65535` maps to `255`; opacity is read as a percent and clamped,
/// an inferred scale (fully opaque reads alike as 100 or 255); midpoint bias,
/// dither, and non-RGB colour models are not modelled.
pub fn decode_gradient_map(d: &[u8]) -> Option<Adjustment> {
    decode_gradient_map_using(d, &mut DecodeBudget::unlimited()).ok()
}

pub(crate) fn decode_gradient_map_using(
    d: &[u8],
    budget: &mut DecodeBudget,
) -> ContentResult<Adjustment> {
    let version = be_u16(d, 0).ok_or(Malformed)?;
    if version != 1 && version != 3 {
        return Err(Malformed);
    }
    let reverse = *d.get(2).ok_or(Malformed)? != 0;
    let _dither = *d.get(3).ok_or(Malformed)?;
    let mut at = if version == 3 { 8 } else { 4 };
    let name_chars = be_u32(d, at).ok_or(Malformed)? as usize;
    at += 4 + name_chars * 2;
    let count = be_u16(d, at).ok_or(Malformed)?;
    at += 2;
    if count < 2 {
        return Err(Malformed);
    }
    let mut stops = layer_content_budget::vec_with_capacity(
        count as usize,
        budget,
        "gradient map color stops",
    )?;
    let mut previous: Option<u16> = None;
    for _ in 0..count {
        let location = be_u32(d, at).ok_or(Malformed)?;
        if location > 4096 {
            return Err(Malformed);
        }
        let location = location as u16;
        if previous.is_some_and(|p| location <= p) {
            return Err(Malformed);
        }
        previous = Some(location);
        let color = [
            (be_u16(d, at + 10).ok_or(Malformed)? >> 8) as u8,
            (be_u16(d, at + 12).ok_or(Malformed)? >> 8) as u8,
            (be_u16(d, at + 14).ok_or(Malformed)? >> 8) as u8,
        ];
        stops.push(GradientStop { location, color });
        at += 20;
    }
    let transparency =
        layer_content_budget::optional(decode_opacity_stops(d, at, budget))?.unwrap_or_default();
    Ok(Adjustment::GradientMap(GradientMapParams {
        stops,
        reverse,
        transparency,
    }))
}

/// The Dither flag of `grdm` data, or `None` when it is too short. Kept apart
/// from [`decode_gradient_map`] because the adjustment model does not carry it.
pub fn gradient_map_dither(d: &[u8]) -> Option<bool> {
    d.get(3).map(|flag| *flag != 0)
}

fn decode_opacity_stops(
    d: &[u8],
    at: usize,
    budget: &mut DecodeBudget,
) -> ContentResult<Vec<OpacityStop>> {
    let count = be_u16(d, at).ok_or(Malformed)? as usize;
    let mut stops =
        layer_content_budget::vec_with_capacity(count, budget, "gradient map opacity stops")?;
    for i in 0..count {
        let item = at + 2 + i * 10;
        let location = u16::try_from(be_u32(d, item).ok_or(Malformed)?)
            .ok()
            .filter(|l| *l <= 4096)
            .ok_or(Malformed)?;
        let opacity = be_u16(d, item + 8).ok_or(Malformed)?.min(100) as u8;
        if stops
            .last()
            .is_some_and(|s: &OpacityStop| location < s.location)
        {
            return Err(Malformed);
        }
        stops.push(OpacityStop { location, opacity });
    }
    if stops.iter().all(|s| s.opacity == 100) {
        stops.clear();
    }
    Ok(stops)
}

/// `grdm`: the version-1 Gradient Map block. Writes the reverse and dither
/// flags, an empty unicode name, the colour stops (8-bit colours scaled to the
/// 16-bit storage scale), the transparency stops (opacity in percent), and
/// psd-tools' trailing defaults, padded to a 4-byte boundary.
pub fn encode_gradient_map(p: &GradientMapParams, dither: bool) -> AdjustmentData {
    let stops = &p.stops;
    let mut data = Vec::new();
    data.extend_from_slice(&1u16.to_be_bytes());
    data.push(u8::from(p.reverse));
    data.push(u8::from(dither));
    data.extend_from_slice(&0u32.to_be_bytes()); // empty unicode name
    data.extend_from_slice(&(stops.len() as u16).to_be_bytes());
    for stop in stops {
        data.extend_from_slice(&(stop.location as u32).to_be_bytes());
        data.extend_from_slice(&50u32.to_be_bytes()); // midpoint
        data.extend_from_slice(&0u16.to_be_bytes()); // mode
        for c in stop.color {
            let v = (c as u16) * 257; // inverse of the decoder's `>> 8`
            data.extend_from_slice(&v.to_be_bytes());
        }
        data.extend_from_slice(&0u16.to_be_bytes()); // alpha
        data.extend_from_slice(&[0, 0]); // stop pad
    }
    data.extend_from_slice(&(p.transparency.len() as u16).to_be_bytes());
    for stop in &p.transparency {
        data.extend_from_slice(&(stop.location as u32).to_be_bytes());
        data.extend_from_slice(&50u32.to_be_bytes()); // midpoint
        data.extend_from_slice(&(stop.opacity as u16).to_be_bytes());
    }
    data.extend_from_slice(&2u16.to_be_bytes()); // expansion
    data.extend_from_slice(&0u16.to_be_bytes()); // interpolation
    data.extend_from_slice(&32u16.to_be_bytes()); // length
    data.extend_from_slice(&0u16.to_be_bytes()); // mode
    data.extend_from_slice(&0u32.to_be_bytes()); // random seed
    data.extend_from_slice(&0u16.to_be_bytes()); // show transparency
    data.extend_from_slice(&0u16.to_be_bytes()); // use vector color
    data.extend_from_slice(&0u32.to_be_bytes()); // roughness
    data.extend_from_slice(&0u16.to_be_bytes()); // color model
    data.extend_from_slice(&[0u8; 16]); // min/max colour (4H each)
    data.extend_from_slice(&[0, 0]); // dummy
    while data.len() % 4 != 0 {
        data.push(0);
    }
    AdjustmentData {
        key: *b"grdm",
        data: data.into(),
    }
}
