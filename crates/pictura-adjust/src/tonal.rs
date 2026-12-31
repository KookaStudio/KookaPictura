use crate::native::curve_lut;
use crate::pixels::Pixels;
use crate::types::levels_lut;
use pictura_core::{BitDepth, PixelBuffer, Samples};

use crate::common::{linear_to_srgb, luma, map_lut, map_lut_plane, planes_mut, srgb_to_linear};
use crate::types::{
    AdjustError, BrightnessContrastParams, CurvesParams, ExposureParams, GradientMapParams,
    GradientStop, LevelsChannel, LevelsParams, OpacityStop, ShadowsHighlightsParams,
};

// ---------------------------------------------------------------------------
// Tonal adjustments
// ---------------------------------------------------------------------------

pub(crate) fn levels(p: &LevelsParams, buf: &mut PixelBuffer, n: usize) -> Result<(), AdjustError> {
    let composite = levels_lut(&p.composite())?;
    let channel = |c: &Option<LevelsChannel>| c.as_ref().map(levels_lut).transpose();
    let (red, green, blue) = (channel(&p.red)?, channel(&p.green)?, channel(&p.blue)?);
    {
        let (r, g, b) = planes_mut(buf, n);
        for (plane, lut) in [(r, red), (g, green), (b, blue)] {
            if let Some(lut) = lut {
                map_lut_plane(plane, &lut);
            }
        }
    }
    // ponytail: channel records before the composite mirrors Curves; the
    // reference order is unpublished (no CS6 baseline carries both).
    map_lut(buf, n, &composite);
    Ok(())
}

pub(crate) fn curves(p: &CurvesParams, buf: &mut PixelBuffer, n: usize) -> Result<(), AdjustError> {
    let composite = curve_lut(&p.points)?;
    let red = p.red.as_deref().map(curve_lut).transpose()?;
    let green = p.green.as_deref().map(curve_lut).transpose()?;
    let blue = p.blue.as_deref().map(curve_lut).transpose()?;
    {
        let (r, g, b) = planes_mut(buf, n);
        for (plane, lut) in [(r, red), (g, green), (b, blue)] {
            if let Some(lut) = lut {
                map_lut_plane(plane, &lut);
            }
        }
    }
    // ponytail: per-channel curves then the composite curve is an assumption;
    // The reference's composition order is unpublished. Revisit with a CS6/CC
    // Curves baseline carrying both a composite and a per-channel curve.
    map_lut(buf, n, &composite);
    Ok(())
}

pub(crate) fn brightness_contrast(
    p: &BrightnessContrastParams,
    pixels: Pixels<'_>,
) -> Result<(), AdjustError> {
    let Some(curve) = crate::bc_curve::BcCurve::new(p)? else {
        return Ok(());
    };
    match pixels {
        Pixels::Bytes(buf, n) => map_lut(buf, n, &curve.lut8()),
        Pixels::Native(Samples::U8(data), w, h, _) => {
            let lut = curve.lut8();
            for plane in data.as_mut_slice().chunks_mut(w * h).take(3) {
                map_lut_plane(plane, &lut);
            }
        }
        Pixels::Native(..) => {
            let table = curve.table(4096);
            pixels.map_channel(|u| crate::bc_curve::sample_table(&table, u));
        }
    }
    Ok(())
}

pub(crate) fn exposure(p: &ExposureParams, pixels: Pixels<'_>) -> Result<(), AdjustError> {
    if !p.exposure.is_finite() || !p.offset.is_finite() {
        return Err(AdjustError::InvalidParams(
            "exposure/offset must be finite".into(),
        ));
    }
    if !p.gamma.is_finite() || p.gamma <= 0.0 {
        return Err(AdjustError::InvalidParams(
            "exposure gamma must be > 0".into(),
        ));
    }
    if p.exposure == 0.0 && p.offset == 0.0 && p.gamma == 1.0 {
        return Ok(());
    }
    let gain = 2f64.powf(p.exposure);
    let linear = pixels.depth() == BitDepth::ThirtyTwo;
    pixels.map_channel(|u| {
        let input = if linear { u } else { srgb_to_linear(u) };
        let output = (input * gain + p.offset).max(0.0).powf(p.gamma);
        if linear {
            output
        } else {
            linear_to_srgb(output)
        }
    });
    Ok(())
}

/// Shadows/Highlights: a pointwise approximation of CS6's local operator.
///
/// ponytail: no surround blur, tonal width, or advanced options — each pixel is
/// lifted/darkened from its own luma. The 0.35/0.30 gains stand in for Adobe's
/// closed amount→gain mapping. Upgrade with a CS6 grey-ramp baseline.
pub(crate) fn shadows_highlights(
    p: &ShadowsHighlightsParams,
    pixels: Pixels<'_>,
) -> Result<(), AdjustError> {
    let sa = p.shadows_amount;
    let ha = p.highlights_amount;
    if !sa.is_finite()
        || !ha.is_finite()
        || !(0.0..=100.0).contains(&sa)
        || !(0.0..=100.0).contains(&ha)
    {
        return Err(AdjustError::InvalidParams(
            "shadows/highlights amounts must be within 0..=100".into(),
        ));
    }
    if sa == 0.0 && ha == 0.0 {
        return Ok(());
    }
    let scale = pixels.scale();
    let mut lut = [0.0f64; 256];
    for (i, slot) in lut.iter_mut().enumerate() {
        let l = i as f64 / 255.0;
        let st = (1.0 - 2.0 * l).clamp(0.0, 1.0);
        let sw = st * st * (3.0 - 2.0 * st);
        let shadow_delta = sw * (sa / 100.0) * 0.35 * scale;
        let ht = ((l - 0.5) * 2.0).clamp(0.0, 1.0);
        let hw = ht * ht * (3.0 - 2.0 * ht);
        let highlight_delta = hw * (ha / 100.0) * 0.30 * scale;
        *slot = shadow_delta - highlight_delta;
    }
    pixels.map_scaled(|rgb| {
        let [r, g, b] = rgb.map(|v| v * (255.0 / scale));
        let delta = lut[luma(r, g, b).round().clamp(0.0, 255.0) as usize];
        rgb.map(|v| (v + delta).clamp(0.0, scale))
    });
    Ok(())
}

pub(crate) fn invert(pixels: Pixels<'_>) {
    pixels.map_channel(|v| 1.0 - v);
}

pub(crate) fn desaturate(pixels: Pixels<'_>) {
    pixels.map_255(|[r, g, b]| {
        let v = (r.min(g).min(b) + r.max(g).max(b)) / 2.0;
        [v; 3]
    });
}

/// One lookup from the cumulative histogram of every colour sample, applied to
/// each channel, so neutral greys stay neutral and the darkest and lightest
/// levels present map to 0 and 255. A flat image is left alone.
pub(crate) fn equalize(buf: &mut PixelBuffer, n: usize) {
    let mut histogram = [0u64; 256];
    for &v in &buf.data[..3 * n] {
        histogram[v as usize] += 1;
    }
    let total: u64 = histogram.iter().sum();
    let first = histogram.iter().copied().find(|&h| h > 0).unwrap_or(0);
    if total == 0 || first == total {
        return;
    }
    let mut lut = [0u8; 256];
    let mut running = 0u64;
    for (slot, &count) in lut.iter_mut().zip(&histogram) {
        running += count;
        let spread = running.saturating_sub(first) as f64 / (total - first) as f64;
        *slot = (spread * 255.0).round() as u8;
    }
    map_lut(buf, n, &lut);
}

pub(crate) fn posterize(levels: u8, pixels: Pixels<'_>) -> Result<(), AdjustError> {
    if levels < 2 {
        return Err(AdjustError::InvalidParams(
            "posterize levels must be 2..=255".into(),
        ));
    }
    if levels == 255 {
        // 255 target levels coincide with every 8-bit code (spec: "turns it off").
        return Ok(());
    }
    let denom = (levels - 1) as f64;
    let quantize = |v: f64, scale: f64| (v * denom / scale).round() * scale / denom;
    match pixels {
        Pixels::Bytes(buf, n) => {
            let lut = std::array::from_fn(|i| quantize(i as f64, 255.0).round() as u8);
            map_lut(buf, n, &lut);
        }
        Pixels::Native(..) => pixels.map_channel(|u| quantize(u, 1.0)),
    }
    Ok(())
}

pub(crate) fn threshold(level: u8, pixels: Pixels<'_>) -> Result<(), AdjustError> {
    if level == 0 {
        return Err(AdjustError::InvalidParams(
            "threshold level must be 1..=255".into(),
        ));
    }
    let t = level as f64;
    pixels.map_255(|[r, g, b]| {
        let v = if luma(r, g, b) > t { 255.0 } else { 0.0 };
        [v; 3]
    });
    Ok(())
}

/// The gradient map's 256-entry LUT over luma: the mapped colour and its
/// opacity (`0.0..=1.0`). Refuses fewer than two colour stops, a location past
/// 4096, colour stops out of order, or an opacity past 100%.
/// ponytail: plain linear interpolation between adjacent stops; the reference's
/// midpoint bias, dither, and interpolation modes are not modelled
/// (gradient-map.md marks them closed/inferred).
pub(crate) fn gradient_lut(p: &GradientMapParams) -> Result<[([u8; 3], f64); 256], AdjustError> {
    if p.stops.len() < 2 {
        return Err(AdjustError::InvalidParams(
            "gradient map needs at least 2 stops".into(),
        ));
    }
    if p.stops.iter().any(|s| s.location > 4096) || p.transparency.iter().any(|s| s.location > 4096)
    {
        return Err(AdjustError::InvalidParams(
            "gradient stop location must be <= 4096".into(),
        ));
    }
    if p.stops.windows(2).any(|w| w[0].location >= w[1].location)
        || p.transparency
            .windows(2)
            .any(|w| w[0].location > w[1].location)
    {
        return Err(AdjustError::InvalidParams(
            "gradient stop locations must be increasing".into(),
        ));
    }
    if p.transparency.iter().any(|s| s.opacity > 100) {
        return Err(AdjustError::InvalidParams(
            "gradient opacity must be <= 100".into(),
        ));
    }
    let mut lut = [([0u8; 3], 1.0); 256];
    for (i, slot) in lut.iter_mut().enumerate() {
        let l = i as f64 / 255.0;
        let pos = (if p.reverse { 1.0 - l } else { l } * 4096.0).round();
        *slot = (
            sample_gradient(&p.stops, pos),
            sample_opacity(&p.transparency, pos),
        );
    }
    Ok(lut)
}

/// The opacity (`0.0..=1.0`) at `pos`, lerped between the bracketing stops;
/// opaque with no stops.
fn sample_opacity(stops: &[OpacityStop], pos: f64) -> f64 {
    let (Some(first), Some(last)) = (stops.first(), stops.last()) else {
        return 1.0;
    };
    let value = if pos <= first.location as f64 {
        first.opacity as f64
    } else if pos >= last.location as f64 {
        last.opacity as f64
    } else {
        let i = stops
            .windows(2)
            .position(|w| pos <= w[1].location as f64)
            .unwrap_or(0);
        let (a, b) = (stops[i], stops[i + 1]);
        let span = (b.location - a.location).max(1) as f64;
        let t = ((pos - a.location as f64) / span).clamp(0.0, 1.0);
        a.opacity as f64 + (b.opacity as f64 - a.opacity as f64) * t
    };
    value / 100.0
}

pub(crate) fn gradient_map(p: &GradientMapParams, pixels: Pixels<'_>) -> Result<(), AdjustError> {
    let lut = gradient_lut(p)?;
    // ponytail: even at 16/32 bits, the 256-entry LUT quantizes luma and
    // mapped colors to bytes. Only the opacity blend retains native precision.
    // Blending in unit space can move byte ties below the midpoint.
    let eight_bit = pixels.depth() == BitDepth::Eight;
    let scale = if eight_bit { 255.0 } else { 1.0 };
    let divisor = 255.0 / scale;
    pixels.map(|rgb| {
        let [r, g, b] = rgb.map(|v| v * 255.0);
        let (c, a) = lut[luma(r, g, b).round().clamp(0.0, 255.0) as usize];
        [0, 1, 2].map(|i| {
            let orig = rgb[i] * scale;
            let blended = orig + (c[i] as f64 / divisor - orig) * a;
            if eight_bit {
                blended.round() / scale
            } else {
                blended
            }
        })
    });
    Ok(())
}

/// Sample the gradient at integer position `pos` (`0..=4096`), clamping outside
/// the stop range and lerping between the bracketing stops.
pub(crate) fn sample_gradient(stops: &[GradientStop], pos: f64) -> [u8; 3] {
    let first = stops[0];
    let last = stops[stops.len() - 1];
    if pos <= first.location as f64 {
        return first.color;
    }
    if pos >= last.location as f64 {
        return last.color;
    }
    let mut i = 0;
    while i + 1 < stops.len() && (stops[i + 1].location as f64) < pos {
        i += 1;
    }
    let a = stops[i];
    let b = stops[i + 1];
    let span = (b.location - a.location) as f64;
    let t = ((pos - a.location as f64) / span).clamp(0.0, 1.0);
    let mix = |x: u8, y: u8| (x as f64 + (y as f64 - x as f64) * t).round() as u8;
    [
        mix(a.color[0], b.color[0]),
        mix(a.color[1], b.color[1]),
        mix(a.color[2], b.color[2]),
    ]
}

pub(crate) fn clarity_dehaze(
    p: &pictura_core::ClarityDehazeParams,
    pixels: Pixels<'_>,
) -> Result<(), AdjustError> {
    if !p.is_valid() {
        return Err(AdjustError::InvalidParams(
            "clarity and dehaze must each be within -100..=100".into(),
        ));
    }
    if p.clarity == 0 && p.dehaze == 0 {
        return Ok(());
    }

    // ponytail: region composites lack neighboring pixels. A luma S-curve
    // approximates midtone definition without introducing seams. Its slope
    // stays nonnegative even at full strength. Dehaze approximates a veil
    // with a black-point shift and contrast stretch, as in Pictura Raw.
    let clarity = f64::from(p.clarity) / 100.0;
    let haze = f64::from(p.dehaze) / 100.0;
    let gain = 1.0 + haze * 0.4;
    pixels.map(|rgb| {
        let y = luma(rgb[0], rgb[1], rgb[2]).clamp(0.0, 1.0);
        let shift = clarity * y * (1.0 - y) * (2.0 * y - 1.0);
        rgb.map(|v| ((v + shift - haze * 0.05) * gain).clamp(0.0, 1.0))
    });
    Ok(())
}
