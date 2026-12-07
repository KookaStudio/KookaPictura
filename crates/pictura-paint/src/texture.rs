//! The Texture and Dual Brush option sets: a second signal that modulates
//! each dab's coverage. Texture reads a pattern keyed to the document;
//! Dual Brush reads a second tip stamped along the same path.
//!
//! Approximated: CS6 names the blend modes but its per-mode math, the
//! Brightness/Contrast transfer, and the dual intersection are closed. The
//! modes here are the standard separable blend formulas on coverage, and the
//! Depth mixes the blended coverage over the plain one. No parity is claimed.

use crate::dynamics::{next_f32, Control, DynamicsInput};
use crate::spacing::{DabPlacer, SpacingMode};
use crate::stroke::SampledTip;
use crate::tip::TipParams;
use crate::StrokeConfig;
use std::collections::HashMap;
use std::sync::{Mutex, OnceLock};

/// How a texture or secondary-tip value `t` combines with the dab's
/// coverage `a`, both in `0..=1`.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum BlendMode {
    #[default]
    Multiply,
    Subtract,
    Darken,
    Overlay,
    ColorDodge,
    ColorBurn,
    LinearBurn,
    HardMix,
    LinearHeight,
    Height,
}

/// The Texture set's modes, in CS6 menu order.
pub const TEXTURE_MODES: [BlendMode; 10] = [
    BlendMode::Multiply,
    BlendMode::Subtract,
    BlendMode::Darken,
    BlendMode::Overlay,
    BlendMode::ColorDodge,
    BlendMode::ColorBurn,
    BlendMode::LinearBurn,
    BlendMode::HardMix,
    BlendMode::LinearHeight,
    BlendMode::Height,
];

/// The Dual Brush set's modes, in CS6 menu order.
pub const DUAL_MODES: [BlendMode; 8] = [
    BlendMode::Multiply,
    BlendMode::Darken,
    BlendMode::Overlay,
    BlendMode::ColorDodge,
    BlendMode::ColorBurn,
    BlendMode::LinearBurn,
    BlendMode::HardMix,
    BlendMode::LinearHeight,
];

impl BlendMode {
    /// The mode at `index` of `modes`, Multiply past the end.
    pub fn from_index(modes: &[BlendMode], index: i32) -> BlendMode {
        usize::try_from(index)
            .ok()
            .and_then(|i| modes.get(i).copied())
            .unwrap_or_default()
    }

    pub fn apply(self, a: f32, t: f32) -> f32 {
        let out = match self {
            BlendMode::Multiply => a * t,
            BlendMode::Subtract => a - (1.0 - t),
            BlendMode::Darken => a.min(t),
            BlendMode::Overlay => {
                if a < 0.5 {
                    2.0 * a * t
                } else {
                    1.0 - 2.0 * (1.0 - a) * (1.0 - t)
                }
            }
            BlendMode::ColorDodge => {
                if a <= 0.0 {
                    0.0
                } else if t >= 1.0 {
                    1.0
                } else {
                    a / (1.0 - t)
                }
            }
            BlendMode::ColorBurn => {
                if a >= 1.0 {
                    1.0
                } else if t <= 0.0 {
                    0.0
                } else {
                    1.0 - (1.0 - a) / t
                }
            }
            BlendMode::LinearBurn => a + t - 1.0,
            BlendMode::HardMix => {
                if a + t >= 1.0 {
                    1.0
                } else {
                    0.0
                }
            }
            // Paint reaches a texture point when the coverage outweighs the
            // point's depth below the peak: a soft ramp for Linear Height, a
            // step for Height.
            BlendMode::LinearHeight => a * ((t + a - 1.0) * 4.0).clamp(0.0, 1.0),
            BlendMode::Height => {
                if t + a >= 1.0 {
                    a
                } else {
                    0.0
                }
            }
        };
        out.clamp(0.0, 1.0)
    }
}

/// The Texture set. `pattern` indexes [`crate::pattern::PATTERN_NAMES`];
/// `scale` is 1–1000 %; `depth`, `min_depth`, `depth_jitter` are 0–100 %;
/// `brightness` and `contrast` are −150…150. Texture Each Tip applies the
/// pattern to every dab at its own depth; off, it applies once to the
/// stroke's accumulated coverage at `depth`.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct TextureDynamics {
    pub enabled: bool,
    pub pattern: u8,
    pub invert: bool,
    pub scale: u16,
    pub each_tip: bool,
    pub mode: BlendMode,
    pub depth: u8,
    pub min_depth: u8,
    pub depth_jitter: u8,
    pub depth_control: Control,
    pub brightness: i16,
    pub contrast: i16,
}

impl Default for TextureDynamics {
    fn default() -> Self {
        Self {
            enabled: false,
            pattern: 0,
            invert: false,
            scale: 100,
            each_tip: false,
            mode: BlendMode::Multiply,
            depth: 100,
            min_depth: 0,
            depth_jitter: 0,
            depth_control: Control::Off,
            brightness: 0,
            contrast: 0,
        }
    }
}

impl TextureDynamics {
    pub fn sanitized(mut self) -> Self {
        let last = crate::pattern::PATTERN_NAMES.len() as u8 - 1;
        self.pattern = self.pattern.min(last);
        self.scale = self.scale.clamp(1, 1000);
        self.depth = self.depth.min(100);
        self.min_depth = self.min_depth.min(100);
        self.depth_jitter = self.depth_jitter.min(100);
        self.brightness = self.brightness.clamp(-150, 150);
        self.contrast = self.contrast.clamp(-150, 150);
        self
    }

    /// The pattern's heights after Invert, Brightness, and Contrast, or
    /// `None` when the set is off (a missing pattern is a no-op too).
    pub fn tile(&self) -> Option<TextureTile> {
        if !self.enabled {
            return None;
        }
        let image = crate::pattern::tile(self.pattern as usize)?;
        let gain = (1.0 + self.contrast as f32 / 100.0).max(0.0);
        let lift = self.brightness as f32 / 150.0;
        let heights = image
            .data
            .iter()
            .map(|&[r, g, b, a]| {
                let luma = (0.299 * r as f32 + 0.587 * g as f32 + 0.114 * b as f32) / 255.0;
                let alpha = a as f32 / 255.0;
                // A transparent pattern pixel is a peak: it lets paint through.
                let h = luma * alpha + (1.0 - alpha);
                let h = if self.invert { 1.0 - h } else { h };
                ((h - 0.5) * gain + 0.5 + lift).clamp(0.0, 1.0)
            })
            .collect();
        Some(TextureTile {
            width: image.width.max(1) as usize,
            height: image.height.max(1) as usize,
            heights,
            scale: self.scale.max(1) as f32 / 100.0,
            mode: self.mode,
        })
    }

    /// One dab's depth in `0..=1`. Each Tip varies it between Minimum Depth
    /// and Depth by the Control and the jitter; otherwise it is fixed.
    pub fn dab_depth(&self, input: DynamicsInput, dab: u32, rng: &mut u64) -> f32 {
        let depth = self.depth as f32 / 100.0;
        if !self.each_tip {
            return depth;
        }
        let min = (self.min_depth as f32 / 100.0).min(depth);
        let mut value = depth;
        if self.depth_control != Control::Off {
            value = min + (depth - min) * input.signal(self.depth_control, dab, 0.0, 0.0);
        }
        if self.depth_jitter > 0 {
            value -= (value - min) * self.depth_jitter as f32 / 100.0 * next_f32(rng);
        }
        value.clamp(min, depth)
    }
}

/// A Texture pattern ready to sample: heights in `0..=1`, keyed to document
/// pixels at the set's scale.
pub struct TextureTile {
    width: usize,
    height: usize,
    heights: Vec<f32>,
    scale: f32,
    mode: BlendMode,
}

impl TextureTile {
    /// The height under document pixel `(x, y)`, the tile repeating.
    pub fn height_at(&self, x: i32, y: i32) -> f32 {
        let tx = ((x as f32 + 0.5) / self.scale).floor() as i64;
        let ty = ((y as f32 + 0.5) / self.scale).floor() as i64;
        let tx = tx.rem_euclid(self.width as i64) as usize;
        let ty = ty.rem_euclid(self.height as i64) as usize;
        self.heights[ty * self.width + tx]
    }

    /// `coverage` (0..=1) textured at document pixel `(x, y)`: the blended
    /// value mixed over the plain one by `depth`, so 0 % leaves it alone and
    /// 100 % Multiply leaves the pattern's low points unpainted.
    pub fn apply(&self, coverage: f32, x: i32, y: i32, depth: f32) -> f32 {
        if depth <= 0.0 {
            return coverage;
        }
        let blended = self.mode.apply(coverage, self.height_at(x, y));
        coverage + (blended - coverage) * depth.min(1.0)
    }
}

/// The Dual Brush set: a second tip `diameter` px wide, stamped along the
/// stroke every `spacing` % of its diameter, `count` times per placement,
/// each scattered up to `scatter` % of its diameter (across the path only
/// unless `both_axes`). Paint lands only where both tips cover, combined by
/// `mode`. The tip is round at `hardness` %, or `sampled` with its longer
/// side spanning the diameter; `flip` mirrors it left to right.
/// ponytail: CS6 does not document Dual Brush Flip; mirroring left to right
/// is the owner's reading, not a measured behaviour.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct DualBrushDynamics {
    pub enabled: bool,
    pub mode: BlendMode,
    pub diameter: u32,
    pub hardness: u8,
    pub spacing: u16,
    pub scatter: u16,
    pub both_axes: bool,
    pub count: u8,
    pub flip: bool,
    pub sampled: Option<&'static SampledTip>,
}

impl Default for DualBrushDynamics {
    fn default() -> Self {
        Self {
            enabled: false,
            mode: BlendMode::Multiply,
            diameter: 25,
            hardness: 100,
            spacing: 25,
            scatter: 0,
            both_axes: false,
            count: 1,
            flip: false,
            sampled: None,
        }
    }
}

impl DualBrushDynamics {
    pub fn sanitized(mut self) -> Self {
        self.diameter = self.diameter.clamp(1, 5000);
        self.hardness = self.hardness.min(100);
        self.spacing = self.spacing.clamp(1, 1000);
        self.scatter = self.scatter.min(1000);
        self.count = self.count.clamp(1, 16);
        self
    }

    fn params(&self) -> TipParams {
        TipParams::new(&StrokeConfig {
            diameter: self.diameter,
            hardness: self.hardness,
            flip_x: self.flip,
            ..StrokeConfig::default()
        })
    }
}

impl SampledTip {
    /// The process-wide copy of the tip under `key`, decoding it with
    /// `decode` only the first time the key is seen; `None` when that decode
    /// fails. The copy lives for the process, so a `Copy` stroke config can
    /// hold it as the Dual Brush's secondary tip.
    /// ponytail: interned tips are never freed; the ceiling is the distinct
    /// sampled tips chosen as a secondary tip in one session.
    pub fn intern(
        key: u64,
        decode: impl FnOnce() -> Option<SampledTip>,
    ) -> Option<&'static SampledTip> {
        static TIPS: OnceLock<Mutex<HashMap<u64, &'static SampledTip>>> = OnceLock::new();
        let mut tips = TIPS
            .get_or_init(Default::default)
            .lock()
            .unwrap_or_else(|poisoned| poisoned.into_inner());
        if let Some(&tip) = tips.get(&key) {
            return Some(tip);
        }
        let tip: &'static SampledTip = Box::leak(Box::new(decode()?));
        tips.insert(key, tip);
        Some(tip)
    }
}

/// The secondary tip's stamps for one stroke. A primary dab reads the stamps
/// of the current and the previous sample, the only ones that can reach it.
pub(crate) struct DualTrail {
    placer: DabPlacer,
    params: TipParams,
    sampled: Option<&'static SampledTip>,
    /// How far a stamp's support reaches from its centre.
    reach: f32,
    mode: BlendMode,
    scatter: f32,
    both_axes: bool,
    count: u8,
    rng: u64,
    prev: Vec<(f32, f32)>,
    cur: Vec<(f32, f32)>,
}

/// The secondary tip's own seed, so turning Dual Brush on leaves the primary
/// dabs' jitter where it was.
const DUAL_SEED: u64 = 0xD1B5_4A32_D192_ED03;

impl DualTrail {
    pub(crate) fn new(dual: &DualBrushDynamics) -> Option<Self> {
        if !dual.enabled {
            return None;
        }
        Some(Self {
            placer: DabPlacer::new(SpacingMode::Fixed(dual.spacing), dual.diameter as f32),
            params: dual.params(),
            sampled: dual.sampled,
            // A sampled tip's corners reach past its radius, as for the primary.
            reach: dual.diameter as f32
                * 0.5
                * if dual.sampled.is_some() {
                    std::f32::consts::SQRT_2
                } else {
                    1.0
                },
            mode: dual.mode,
            scatter: dual.diameter as f32 * dual.scatter as f32 / 100.0,
            both_axes: dual.both_axes,
            count: dual.count.max(1),
            rng: DUAL_SEED,
            prev: Vec::new(),
            cur: Vec::new(),
        })
    }

    /// Start a new sample: this sample's stamps follow the last one's.
    pub(crate) fn begin_step(&mut self) {
        self.prev = std::mem::take(&mut self.cur);
    }

    /// Stamp the secondary tip along the path to `(x, y)`, heading `tangent`°.
    pub(crate) fn feed(&mut self, x: f32, y: f32, tangent: f32) {
        let mut at = Vec::new();
        self.placer.feed(x, y, &mut at);
        let normal = (tangent + 90.0).to_radians();
        for (px, py) in at {
            for _ in 0..self.count {
                let (ox, oy) = if self.scatter <= 0.0 {
                    (0.0, 0.0)
                } else if self.both_axes {
                    (
                        (next_f32(&mut self.rng) * 2.0 - 1.0) * self.scatter,
                        (next_f32(&mut self.rng) * 2.0 - 1.0) * self.scatter,
                    )
                } else {
                    let reach = (next_f32(&mut self.rng) * 2.0 - 1.0) * self.scatter;
                    (normal.cos() * reach, normal.sin() * reach)
                };
                self.cur.push((px + ox, py + oy));
            }
        }
    }

    /// The stamps whose support meets the box `x0..=x1 × y0..=y1`.
    pub(crate) fn near(&self, x0: f32, y0: f32, x1: f32, y1: f32) -> DualMask<'_> {
        let r = self.reach;
        let stamps = self
            .prev
            .iter()
            .chain(&self.cur)
            .copied()
            .filter(|&(x, y)| x + r >= x0 && x - r <= x1 && y + r >= y0 && y - r <= y1)
            .collect();
        DualMask {
            params: &self.params,
            sampled: self.sampled,
            mode: self.mode,
            stamps,
        }
    }
}

/// The secondary stamps under one primary dab.
pub(crate) struct DualMask<'a> {
    params: &'a TipParams,
    sampled: Option<&'static SampledTip>,
    mode: BlendMode,
    stamps: Vec<(f32, f32)>,
}

impl DualMask<'_> {
    /// The primary `coverage` at layer-local pixel centre `(px, py)` after
    /// the secondary tip: zero wherever no secondary stamp covers, so paint
    /// stays inside the intersection whatever the mode.
    pub(crate) fn apply(&self, coverage: f32, px: f32, py: f32) -> f32 {
        let second = self
            .stamps
            .iter()
            .map(|&(x, y)| match self.sampled {
                Some(tip) => tip.coverage(self.params, px - x, py - y),
                None => self.params.coverage(px - x, py - y),
            })
            .fold(0.0f32, f32::max);
        if second <= 0.0 {
            return 0.0;
        }
        self.mode.apply(coverage, second)
    }
}

#[cfg(test)]
mod tests;
