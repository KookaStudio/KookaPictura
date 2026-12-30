//! Native-depth adjustments.
//!
//! [`apply_native`] applies the covered adjustment set to a [`Samples`] store
//! (`u8`/`u16`/`f32`) through the shared color and tonal kernels. Any
//! adjustment outside the covered set is refused with [`AdjustError::Unsupported`]
//! and the store is left unchanged.

mod curves;

pub(crate) use self::curves::{curve_lut, curve_map};

use crate::types::levels_map;
use pictura_core::{PixelBuffer, Sample, Samples};

use crate::color;
use crate::common::luma;
use crate::pixels::Pixels;
use crate::tonal;
use crate::types::{AdjustError, Adjustment, AutoKind, ColorBalanceMode, LevelsChannel};

type Rgb = [f64; 3];

/// Apply `adjustment` in place to a native-depth sample store whose color planes
/// are `channels` wide (3 or 4; alpha untouched). `width * height * channels`
/// samples must fit the store.
pub fn apply_native(
    adjustment: &Adjustment,
    samples: &mut Samples,
    width: usize,
    height: usize,
    channels: u8,
) -> Result<(), AdjustError> {
    apply_native_in_mode(
        adjustment,
        samples,
        width,
        height,
        channels,
        ColorBalanceMode::Rgb,
    )
}

/// As [`apply_native`], with the document's visible colour mode for Color
/// Balance.
pub fn apply_native_in_mode(
    adjustment: &Adjustment,
    samples: &mut Samples,
    width: usize,
    height: usize,
    channels: u8,
    mode: ColorBalanceMode,
) -> Result<(), AdjustError> {
    validate(samples, width, height, channels)?;
    let pixels = Pixels::Native(samples, width, height, channels);
    match adjustment {
        Adjustment::Invert => {
            tonal::invert(pixels);
            Ok(())
        }
        Adjustment::Desaturate => {
            tonal::desaturate(pixels);
            Ok(())
        }
        Adjustment::Levels(p) => {
            let f = levels_map(p.composite())?;
            let identity = LevelsChannel {
                input_black: 0,
                input_white: 255,
                gamma: 1.0,
                output_black: 0,
                output_white: 255,
            };
            let r = levels_map(p.red.unwrap_or(identity))?;
            let g = levels_map(p.green.unwrap_or(identity))?;
            let b = levels_map(p.blue.unwrap_or(identity))?;
            map(samples, width, height, channels, |p| {
                [f(r(p[0])), f(g(p[1])), f(b(p[2]))]
            });
            Ok(())
        }
        Adjustment::Curves(p) if mode == ColorBalanceMode::Rgb => {
            curves::curves_native_rgb(p, samples, width, height, channels)
        }
        Adjustment::Curves(p) => {
            let map_curve = curve_map(p, mode)?;
            if let Some(map_curve) = map_curve {
                map(samples, width, height, channels, map_curve);
            }
            Ok(())
        }
        Adjustment::BrightnessContrast(p) => tonal::brightness_contrast(p, pixels),
        Adjustment::Exposure(p) => tonal::exposure(p, pixels),
        Adjustment::Posterize(levels) => tonal::posterize(*levels, pixels),
        Adjustment::Threshold(level) => tonal::threshold(*level, pixels),
        Adjustment::GradientMap(p) => tonal::gradient_map(p, pixels),
        Adjustment::HueSaturation(p) => color::hue_saturation(p, pixels),
        Adjustment::Vibrance(p) => color::vibrance(p, pixels),
        Adjustment::ShadowsHighlights(p) => {
            if p.local.is_none() {
                return tonal::shadows_highlights(p, pixels);
            }
            match samples {
                Samples::U8(data) => {
                    crate::shadow_highlight::apply(p, data.as_mut_slice(), width, height, mode, 256)
                }
                Samples::U16(data) => crate::shadow_highlight::apply(
                    p,
                    data.as_mut_slice(),
                    width,
                    height,
                    mode,
                    65536,
                ),
                Samples::F32(_) => Err(AdjustError::Unsupported(
                    "expanded Shadows/Highlights supports 8 and 16 bits per channel".into(),
                )),
            }
        }
        Adjustment::ColorBalance(p) => color::color_balance(p, pixels, mode),
        Adjustment::BlackWhite(p) => color::black_white(p, pixels),
        Adjustment::PhotoFilter(p) => color::photo_filter(p, pixels),
        Adjustment::ChannelMixer(p) => color::channel_mixer(p, pixels),
        Adjustment::SelectiveColor(p) => color::selective_color(p, pixels),
        Adjustment::Auto(kind) => auto_native(*kind, samples, width, height, channels),
        Adjustment::ConfiguredAuto(options) => {
            let n = width * height;
            use crate::auto_fit::apply_configured;
            match samples {
                Samples::U8(data) => {
                    apply_configured(options, data.as_mut_slice(), n, 255, |_| true)
                }
                Samples::U16(data) => {
                    apply_configured(options, data.as_mut_slice(), n, u16::MAX, |_| true)
                }
                Samples::F32(data) => {
                    let extended: Vec<_> = data
                        .iter()
                        .enumerate()
                        .filter(|(_, value)| !value.is_finite() || !(0.0..=1.0).contains(*value))
                        .map(|(index, &value)| (index, value))
                        .collect();
                    apply_configured(options, data.as_mut_slice(), n, u16::MAX, |_| true);
                    for (index, value) in extended {
                        data[index] = value;
                    }
                }
            }
            Ok(())
        }
        Adjustment::ColorLookup(p) => crate::lut::color_lookup(p, pixels),
        Adjustment::ClarityDehaze(p) => tonal::clarity_dehaze(p, pixels),
        Adjustment::Light(p) => crate::light::light_native(p, samples, width, height, channels),
        other => Err(AdjustError::Unsupported(format!(
            "native-depth apply does not support {other:?}"
        ))),
    }
}

fn validate(
    samples: &Samples,
    width: usize,
    height: usize,
    channels: u8,
) -> Result<(), AdjustError> {
    if channels != 3 && channels != 4 {
        return Err(AdjustError::Unsupported(format!(
            "channel count {channels} is not supported (expected 3 or 4)"
        )));
    }
    let n = width
        .checked_mul(height)
        .ok_or_else(|| AdjustError::InvalidParams("buffer size overflow".into()))?;
    if n == 0 {
        return Err(AdjustError::InvalidParams("empty buffer".into()));
    }
    let needed = n
        .checked_mul(channels as usize)
        .ok_or_else(|| AdjustError::InvalidParams("buffer size overflow".into()))?;
    if samples.len() < needed {
        return Err(AdjustError::InvalidParams(
            "buffer length does not match width*height*channels".into(),
        ));
    }
    Ok(())
}

fn map(
    samples: &mut Samples,
    width: usize,
    height: usize,
    channels: u8,
    f: impl FnMut(Rgb) -> Rgb,
) {
    samples.map_color_planes(width, height, channels, f);
}

// ---------------------------------------------------------------------------
// Auto at native depth
// ---------------------------------------------------------------------------

/// Number of `f32` histogram bins over the unit interval: the 16-bit level count,
/// so the `u16` and `f32` stretches agree on the percentile resolution.
const F32_BINS: usize = 65536;

fn auto_native(
    kind: AutoKind,
    samples: &mut Samples,
    width: usize,
    height: usize,
    channels: u8,
) -> Result<(), AdjustError> {
    let n = width * height;
    match samples {
        // An 8-bit store already is the histogram kernel's own resolution, so the
        // 8-bit implementation is the exact native one.
        Samples::U8(data) => {
            let mut buf = PixelBuffer {
                width: width as u32,
                height: height as u32,
                channels,
                data: std::mem::take(data),
            };
            let result = crate::auto::auto(kind, &mut buf, n, None);
            *data = buf.data;
            result
        }
        Samples::U16(data) => {
            auto_u16(kind, data, n);
            Ok(())
        }
        Samples::F32(data) => {
            auto_f32(kind, data, n);
            Ok(())
        }
    }
}

fn auto_u16(kind: AutoKind, data: &mut [u16], n: usize) {
    match kind {
        AutoKind::Tone => auto_per_channel_u16(data, n, 0.001),
        AutoKind::Contrast => auto_joint_u16(data, n, 0.005),
        AutoKind::BrightnessContrast => crate::auto_fit::apply_configured(
            &pictura_core::AutoOptions {
                algorithm: kind,
                ..Default::default()
            },
            data,
            n,
            u16::MAX,
            |_| true,
        ),
        AutoKind::Color => {
            auto_per_channel_u16(data, n, 0.005);
            snap_neutral_native(data, n);
        }
    }
}

fn auto_f32(kind: AutoKind, data: &mut [f32], n: usize) {
    match kind {
        AutoKind::Tone => auto_per_channel_f32(data, n, 0.001),
        AutoKind::Contrast => auto_joint_f32(data, n, 0.005),
        AutoKind::BrightnessContrast => crate::auto_fit::apply_configured(
            &pictura_core::AutoOptions {
                algorithm: kind,
                ..Default::default()
            },
            data,
            n,
            u16::MAX,
            |_| true,
        ),
        AutoKind::Color => {
            auto_per_channel_f32(data, n, 0.005);
            snap_neutral_native(data, n);
        }
    }
}

/// First/last histogram bin that keeps `clip` of the population out; the same
/// walk as [`crate::auto::percentile_bounds`] generalized from 256 bins.
fn percentile_bounds_at(hist: &[u64], total: u64, clip: f64) -> Option<(usize, usize)> {
    if total == 0 {
        return None;
    }
    let cut = (total as f64 * clip).floor() as u64;
    let last = hist.len() - 1;
    let mut lo = 0usize;
    let mut acc = 0u64;
    while lo < last {
        if acc + hist[lo] > cut {
            break;
        }
        acc += hist[lo];
        lo += 1;
    }
    let mut hi = last;
    let mut acc = 0u64;
    while hi > 0 {
        if acc + hist[hi] > cut {
            break;
        }
        acc += hist[hi];
        hi -= 1;
    }
    Some((lo, hi))
}

fn stretch_u16(plane: &mut [u16], lo: usize, hi: usize) {
    let scale = 65535.0 / (hi as f64 - lo as f64);
    for v in plane.iter_mut() {
        *v = ((*v as f64 - lo as f64) * scale)
            .round()
            .clamp(0.0, 65535.0) as u16;
    }
}

fn auto_per_channel_u16(data: &mut [u16], n: usize, clip: f64) {
    let (r, rest) = data.split_at_mut(n);
    let (g, rest) = rest.split_at_mut(n);
    let (b, _) = rest.split_at_mut(n);
    for plane in [r, g, b] {
        let mut hist = vec![0u64; 65536];
        for &v in plane.iter() {
            hist[v as usize] += 1;
        }
        if let Some((lo, hi)) = percentile_bounds_at(&hist, n as u64, clip) {
            if lo < hi {
                stretch_u16(plane, lo, hi);
            }
        }
    }
}

fn auto_joint_u16(data: &mut [u16], n: usize, clip: f64) {
    let (r, rest) = data.split_at_mut(n);
    let (g, rest) = rest.split_at_mut(n);
    let (b, _) = rest.split_at_mut(n);
    let mut hist = vec![0u64; 65536];
    for plane in [&*r, &*g, &*b] {
        for &v in plane.iter() {
            hist[v as usize] += 1;
        }
    }
    if let Some((lo, hi)) = percentile_bounds_at(&hist, (n * 3) as u64, clip) {
        if lo < hi {
            for plane in [r, g, b] {
                stretch_u16(plane, lo, hi);
            }
        }
    }
}

fn f32_bin(u: f64) -> usize {
    ((u * F32_BINS as f64) as usize).min(F32_BINS - 1)
}

fn stretch_f32(plane: &mut [f32], lo: usize, hi: usize) {
    // Bin centers keep the f32 stretch continuous inside a bin while the
    // percentile extremes land on 0 and 1.
    let center_lo = (lo as f64 + 0.5) / F32_BINS as f64;
    let denom = (hi - lo) as f64 / F32_BINS as f64;
    for x in plane.iter_mut() {
        *x = ((x.to_unit() - center_lo) / denom).clamp(0.0, 1.0) as f32;
    }
}

fn auto_per_channel_f32(data: &mut [f32], n: usize, clip: f64) {
    let (r, rest) = data.split_at_mut(n);
    let (g, rest) = rest.split_at_mut(n);
    let (b, _) = rest.split_at_mut(n);
    for plane in [r, g, b] {
        let mut hist = vec![0u64; F32_BINS];
        for &x in plane.iter() {
            hist[f32_bin(x.to_unit())] += 1;
        }
        if let Some((lo, hi)) = percentile_bounds_at(&hist, n as u64, clip) {
            if lo < hi {
                stretch_f32(plane, lo, hi);
            }
        }
    }
}

fn auto_joint_f32(data: &mut [f32], n: usize, clip: f64) {
    let (r, rest) = data.split_at_mut(n);
    let (g, rest) = rest.split_at_mut(n);
    let (b, _) = rest.split_at_mut(n);
    let mut hist = vec![0u64; F32_BINS];
    for plane in [&*r, &*g, &*b] {
        for &x in plane.iter() {
            hist[f32_bin(x.to_unit())] += 1;
        }
    }
    if let Some((lo, hi)) = percentile_bounds_at(&hist, (n * 3) as u64, clip) {
        if lo < hi {
            for plane in [r, g, b] {
                stretch_f32(plane, lo, hi);
            }
        }
    }
}

/// "Snap neutral midtones" in the unit domain: the same `64/255..=192/255` luma
/// window and `0.1..=9.99` gamma clamp as the 8-bit kernel.
fn snap_neutral_native<T: Sample>(data: &mut [T], n: usize) {
    let (r, rest) = data.split_at_mut(n);
    let (g, rest) = rest.split_at_mut(n);
    let (b, _) = rest.split_at_mut(n);
    let mut sums = [0.0f64; 3];
    let mut count = 0u64;
    for i in 0..n {
        let (ru, gu, bu) = (r[i].to_unit(), g[i].to_unit(), b[i].to_unit());
        let y = luma(ru * 255.0, gu * 255.0, bu * 255.0);
        if (64.0..=192.0).contains(&y) {
            sums[0] += ru;
            sums[1] += gu;
            sums[2] += bu;
            count += 1;
        }
    }
    if count == 0 {
        return;
    }
    let means = [
        sums[0] / count as f64,
        sums[1] / count as f64,
        sums[2] / count as f64,
    ];
    let target = (means[0] + means[1] + means[2]) / 3.0;
    if target <= 0.0 || target >= 1.0 {
        return;
    }
    for (c, plane) in [r, g, b].into_iter().enumerate() {
        let m = means[c];
        if m <= 0.0 || m.ln() == 0.0 {
            continue;
        }
        let gamma = (m.ln() / target.ln()).clamp(0.1, 9.99);
        for x in plane.iter_mut() {
            *x = T::from_unit(x.to_unit().powf(1.0 / gamma));
        }
    }
}
