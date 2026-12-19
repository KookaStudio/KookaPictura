//! Binning for the Histogram panel (#515): per-channel counts from 8-bit,
//! 16-bit, and 32-bit sources, plus the document's extra channels.

use pictura_codec::hdr_preview::PreviewOptions;
use pictura_core::{rec601_luma, PixelBuffer};

/// Red, green, blue, and luminosity come first in an RGB result.
pub(in crate::cxxqt_object) const COLOR_PLANES: usize = 4;

/// Counts per channel. `levels` is 256, or 65,536 for a native 16-bit read.
#[derive(Debug, Clone, PartialEq)]
pub(in crate::cxxqt_object) struct Bins {
    pub(in crate::cxxqt_object) levels: usize,
    pub(in crate::cxxqt_object) planes: Vec<Vec<u64>>,
    pub(in crate::cxxqt_object) pixels: u64,
    pub(in crate::cxxqt_object) cache_level: u8,
    color_planes: usize,
}

impl Bins {
    pub(in crate::cxxqt_object) fn new(levels: usize, extras: usize, cache_level: u8) -> Self {
        Self::with_color_planes(levels, COLOR_PLANES, extras, cache_level)
    }

    pub(in crate::cxxqt_object) fn with_color_planes(
        levels: usize,
        color_planes: usize,
        extras: usize,
        cache_level: u8,
    ) -> Self {
        Self {
            levels,
            planes: vec![vec![0; levels]; color_planes + extras],
            pixels: 0,
            cache_level,
            color_planes,
        }
    }

    /// The level an 8-bit value lands at: 1, or 257 so 255 reaches 65,535.
    pub(in crate::cxxqt_object) fn unit(&self) -> usize {
        (self.levels - 1) / 255
    }

    fn add(&mut self, rgbl: [usize; 4]) {
        self.add_levels(&rgbl);
    }

    /// Count one pixel at `levels` for each color plane, in plane order.
    pub(in crate::cxxqt_object) fn add_levels(&mut self, levels: &[usize]) {
        for (plane, &level) in self.planes.iter_mut().zip(levels) {
            plane[level] += 1;
        }
        self.pixels += 1;
    }

    /// `[levels, extras, pixels, cache_level, has_original]` and then each
    /// plane's counts.
    #[cfg(test)]
    pub(in crate::cxxqt_object) fn encode(&self) -> Vec<u64> {
        self.encode_with(None)
    }

    fn encode_with(&self, original: Option<&Bins>) -> Vec<u64> {
        let original_planes = original.map_or(0, |bins| bins.planes.len());
        let mut out = Vec::with_capacity(5 + (self.planes.len() + original_planes) * self.levels);
        out.extend([
            self.levels as u64,
            (self.planes.len() - self.color_planes) as u64,
            self.pixels,
            u64::from(self.cache_level),
            u64::from(original.is_some()),
        ]);
        for plane in &self.planes {
            out.extend_from_slice(plane);
        }
        if let Some(original) = original {
            for plane in &original.planes {
                out.extend_from_slice(plane);
            }
        }
        out
    }

    /// Premultiplied interleaved RGBA (a view-pyramid level). Transparent
    /// pixels are skipped; partial alpha is unpremultiplied first.
    pub(in crate::cxxqt_object) fn add_premultiplied(&mut self, rgba: &[u8]) {
        for px in rgba.as_chunks::<4>().0 {
            let a = u32::from(px[3]);
            if a == 0 {
                continue;
            }
            let straight = |c: u8| ((u32::from(c) * 255 + a / 2) / a).min(255) as u8;
            self.add_u8(straight(px[0]), straight(px[1]), straight(px[2]));
        }
    }

    /// Straight-alpha planar RGBA, as a composite chunk is.
    pub(in crate::cxxqt_object) fn add_planar(&mut self, buffer: &PixelBuffer) {
        let n = buffer.width as usize * buffer.height as usize;
        let data = buffer.data.as_slice();
        if buffer.channels < 4 || data.len() < 4 * n {
            return;
        }
        for i in 0..n {
            if data[3 * n + i] != 0 {
                self.add_u8(data[i], data[n + i], data[2 * n + i]);
            }
        }
    }

    fn add_u8(&mut self, r: u8, g: u8, b: u8) {
        let level = |v: u8| usize::from(v) * self.unit();
        self.add([level(r), level(g), level(b), level(rec601_luma(r, g, b))]);
    }

    /// Straight-alpha planar 16-bit RGBA into 65,536 levels.
    pub(in crate::cxxqt_object) fn add_planar_u16(&mut self, samples: &[u16]) {
        let n = samples.len() / 4;
        for i in 0..n {
            if samples[3 * n + i] == 0 {
                continue;
            }
            let (r, g, b) = (samples[i], samples[n + i], samples[2 * n + i]);
            self.add([
                usize::from(r),
                usize::from(g),
                usize::from(b),
                usize::from(luma16(r, g, b)),
            ]);
        }
    }

    /// Scene-referred RGBA through the 32-bit preview mapping into 256 levels.
    /// NaN counts as 0 and positive infinity as the top level.
    pub(in crate::cxxqt_object) fn add_scene(
        &mut self,
        samples: &[[f32; 4]],
        options: PreviewOptions,
    ) {
        let finite = |v: f32| match v {
            v if v.is_nan() => 0.0,
            v if v == f32::INFINITY => f32::MAX,
            v if v.is_finite() => v,
            _ => 0.0,
        };
        for &[r, g, b, a] in samples {
            if a.is_nan() || a <= 0.0 {
                continue;
            }
            let [r, g, b] = options.map([finite(r), finite(g), finite(b)], 0.0);
            let level = |v: f32| (v.clamp(0.0, 1.0) * 255.0).round() as usize;
            let luma = 0.299 * r + 0.587 * g + 0.114 * b;
            self.add([level(r), level(g), level(b), level(luma)]);
        }
    }

    /// Extra channel `index` (0-based after the color planes).
    pub(in crate::cxxqt_object) fn add_extra(&mut self, index: usize, plane: &[u8]) {
        let unit = self.unit();
        if let Some(counts) = self.planes.get_mut(self.color_planes + index) {
            for &v in plane {
                counts[usize::from(v) * unit] += 1;
            }
        }
    }
}

/// The adjusted bins and, while a preview is active, the original bins.
#[derive(Debug, Clone, PartialEq)]
pub(in crate::cxxqt_object) struct Read {
    pub(in crate::cxxqt_object) adjusted: Bins,
    pub(in crate::cxxqt_object) original: Option<Bins>,
}

impl Read {
    pub(in crate::cxxqt_object) fn encode(&self) -> Vec<u64> {
        self.adjusted.encode_with(self.original.as_ref())
    }
}

/// Rec. 601 luma on 16-bit samples, the 8-bit rule's weights.
pub(in crate::cxxqt_object) fn luma16(r: u16, g: u16, b: u16) -> u16 {
    (0.299 * f64::from(r) + 0.587 * f64::from(g) + 0.114 * f64::from(b))
        .round()
        .clamp(0.0, 65535.0) as u16
}

/// Average 2×2 blocks `steps` times, keeping only the pixels inside the plane:
/// the reduced-level rule the view pyramid follows, so an extra channel at
/// cache level k counts the same pixels as the composite does.
pub(in crate::cxxqt_object) fn reduce_plane(
    plane: &[u8],
    width: usize,
    height: usize,
    steps: usize,
) -> Vec<u8> {
    let (mut data, mut w, mut h) = (plane.to_vec(), width, height);
    for _ in 0..steps {
        let (nw, nh) = (w.div_ceil(2), h.div_ceil(2));
        let mut next = vec![0u8; nw * nh];
        for y in 0..nh {
            for x in 0..nw {
                let (mut sum, mut count) = (0u32, 0u32);
                for (dx, dy) in [(0, 0), (1, 0), (0, 1), (1, 1)] {
                    let (sx, sy) = (2 * x + dx, 2 * y + dy);
                    if sx < w && sy < h {
                        sum += u32::from(data[sy * w + sx]);
                        count += 1;
                    }
                }
                next[y * nw + x] = ((sum + count / 2) / count) as u8;
            }
        }
        (data, w, h) = (next, nw, nh);
    }
    data
}
