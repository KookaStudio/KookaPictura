//! Wet paint, the engine behind the Mixer Brush (`docs/03-tools/mixer-brush.md`).
//! Two colours meet at every dab: the **reservoir**, the paint the brush is
//! loaded with, and the **pickup**, the colour it finds under the tip.
//!
//! * **Wet** — how wet the canvas is. At 0 the paint sits on top (an ordinary
//!   brush); higher, the canvas colour joins in and is dragged along.
//! * **Load** — how much paint the brush holds. It runs down over the stroke;
//!   an empty dry brush stops, an empty wet brush keeps smearing.
//! * **Mix** — the canvas share of the deposit once the canvas is wet: 0 is
//!   pure reservoir, 100 pure pickup (a smear with no colour of its own).
//! * **Flow** — how fast each dab deposits.
//!
//! Every dab reads what the previous ones left, so like colour replacement
//! this applies per dab straight into the layer. The reservoir outlives the
//! stroke (the brush stays loaded until cleaned or reloaded); the caller
//! carries it.
//!
//! Behavioural parity only: Adobe's mixing and dry-out math is closed; the
//! consumption and pickup rates below are photorust's, and no Photoshop CC
//! reference exists to check them against. Known limits: the load is one flat
//! colour (no sampled variation), the pickup is a tip-weighted mean rather
//! than Adobe's bristle model, and the Wet/Load/Mix/Flow presets carry
//! photorust's values.
//!
//! Ported from photorust's `core/src/mixer.rs`
//! (<https://github.com/perfecto25/photorust>).

use crate::bristle::{BristleDab, BristleTip};
use crate::healing::RgbaImage;
use crate::replace::{dab_bounds, grow};
use crate::spacing::SpacingMode;
use crate::{tip_coverage, Rgba, StrokeConfig};
use pictura_core::PsdRect;

/// Wet, Load, Mix, and Flow, each `0.0..=1.0`.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct MixerOptions {
    pub wet: f32,
    pub load: f32,
    pub mix: f32,
    pub flow: f32,
}

impl Default for MixerOptions {
    /// photorust's "Dry" preset (Wet 0, Load 50, Mix 0, Flow 100); the spec
    /// leaves CS6's defaults open.
    fn default() -> Self {
        MixerOptions {
            wet: 0.0,
            load: 0.5,
            mix: 0.0,
            flow: 1.0,
        }
    }
}

/// Load a fully wet brush spends per dab at 25% spacing.
const DAB_CONSUMPTION: f32 = 0.02;

/// The spacing [`DAB_CONSUMPTION`] is quoted at; paint is spent per distance,
/// not per dab.
const REFERENCE_SPACING: f32 = 0.25;

/// How readily the reservoir takes on the colour it passes over, scaled by Wet
/// and Mix: this is what carries colour along a smear.
const PICKUP_RATE: f32 = 0.5;

// ponytail: carried pigment is bounded to 64 × 64 samples; fine texture is
// reduced so a large wet bristle tip cannot multiply its area by track count.
const MAX_LOAD_EDGE: i32 = 64;

type CanvasRegion = dyn Fn(PsdRect) -> RgbaImage + Send + Sync;

/// One Mixer Brush stroke's state.
pub(crate) struct MixerBrush {
    options: MixerOptions,
    /// The paint on the brush, straight alpha; alpha 0 is a clean brush.
    reservoir: [u8; 4],
    /// What is left of the load, `0.0..=1.0`.
    paint: f32,
    /// A transparency lock: colour may change, coverage may not.
    preserve_alpha: bool,
    /// Sample All Layers: the layer-local composite the pickup reads.
    // ponytail: a snapshot taken at the press, so earlier dabs of the same
    // stroke do not show in the pickup; Sample All Layers off reads them live.
    pub(crate) sampled: Option<RgbaImage>,
    pub(crate) canvas_source: Option<Box<CanvasRegion>>,
    pub(crate) canvas_origin: (i32, i32),
    canvas_cache: Option<(PsdRect, RgbaImage)>,
    /// One paint reservoir per bristle when the tip is a bristle tip.
    bristle_reservoirs: Vec<[u8; 4]>,
    sampled_load: Option<RgbaImage>,
    /// The bristle tip the reservoirs were seeded for.
    bristle_tip: Option<BristleTip>,
    /// Stable seed input for a bristle dab's tracks.
    bristle_dab_index: u64,
}

impl MixerBrush {
    pub(crate) fn new(options: MixerOptions, reservoir: Rgba, preserve_alpha: bool) -> Self {
        MixerBrush {
            options,
            reservoir: [reservoir.r, reservoir.g, reservoir.b, reservoir.a],
            paint: options.load.clamp(0.0, 1.0),
            preserve_alpha,
            sampled: None,
            canvas_source: None,
            canvas_origin: (0, 0),
            canvas_cache: None,
            bristle_reservoirs: Vec::new(),
            sampled_load: None,
            bristle_tip: None,
            bristle_dab_index: 0,
        }
    }

    pub(crate) fn set_sampled_load(&mut self, load: RgbaImage, solid: bool) {
        let Some(mean) = average_under(load.rect(), |_, _| 1.0, |x, y| load.get(x, y)) else {
            return;
        };
        self.reservoir = mean;
        self.sampled_load = if solid {
            None
        } else {
            Some(bounded_load(load))
        };
        self.bristle_reservoirs.clear();
    }

    pub(crate) fn sampled_load(&self) -> Option<RgbaImage> {
        self.sampled_load.clone()
    }

    fn load_at(&self, x: f32, y: f32, diameter: f32) -> [u8; 4] {
        let Some(load) = &self.sampled_load else {
            return self.reservoir;
        };
        let size = diameter.max(1.0);
        let sx = ((x / size + 0.5) * load.width as f32).floor() as i32;
        let sy = ((y / size + 0.5) * load.height as f32).floor() as i32;
        if sx < 0 || sy < 0 || sx >= load.width || sy >= load.height {
            [0, 0, 0, 0]
        } else {
            load.get(sx, sy)
        }
    }

    /// Pad the Sample All Layers snapshot when the layer grows (#1208).
    pub(crate) fn grow(&mut self, new_w: i32, new_h: i32, dx: i32, dy: i32) {
        if let Some(sampled) = self.sampled.as_mut() {
            sampled.grow(new_w, new_h, dx, dy);
        }
    }

    pub(crate) fn reservoir(&self) -> Rgba {
        let [r, g, b, a] = self.reservoir;
        Rgba { r, g, b, a }
    }

    /// Apply one dab centred at layer-local `(cx, cy)`. Returns the layer-local
    /// rectangle changed.
    #[cfg(test)]
    pub(crate) fn dab(
        &mut self,
        img: &mut RgbaImage,
        cfg: &StrokeConfig,
        cx: f32,
        cy: f32,
    ) -> Option<PsdRect> {
        self.dab_tangent(img, cfg, cx, cy, cfg.angle_deg as f32)
    }

    fn pickup(
        &mut self,
        img: &RgbaImage,
        region: PsdRect,
        tip: impl Fn(i32, i32) -> f32,
    ) -> Option<[u8; 4]> {
        let Some(source) = &self.canvas_source else {
            let image = self.sampled.as_ref().unwrap_or(img);
            return average_under(region, tip, |x, y| image.get(x, y));
        };
        let (ox, oy) = self.canvas_origin;
        let needed = PsdRect {
            left: ox + region.left,
            top: oy + region.top,
            right: ox + region.right,
            bottom: oy + region.bottom,
        };
        if !self
            .canvas_cache
            .as_ref()
            .is_some_and(|(cached, _)| cached.union(needed) == *cached)
        {
            // Small padding lets nearby dabs reuse the press-time composite.
            let cached = PsdRect {
                left: needed.left.saturating_sub(32),
                top: needed.top.saturating_sub(32),
                right: needed.right.saturating_add(32),
                bottom: needed.bottom.saturating_add(32),
            };
            self.canvas_cache = Some((cached, source(cached)));
        }
        let (cached, image) = self.canvas_cache.as_ref()?;
        average_under(region, tip, |x, y| {
            image.get(x + ox - cached.left, y + oy - cached.top)
        })
    }

    /// Apply one dab whose stroke direction is `tangent` degrees.
    pub(crate) fn dab_tangent(
        &mut self,
        img: &mut RgbaImage,
        cfg: &StrokeConfig,
        cx: f32,
        cy: f32,
        tangent: f32,
    ) -> Option<PsdRect> {
        match cfg.bristle {
            Some(tip) => self.bristle_dab(img, cfg, cx, cy, tangent, tip),
            None => self.plain_dab(img, cfg, cx, cy),
        }
    }

    fn plain_dab(
        &mut self,
        img: &mut RgbaImage,
        cfg: &StrokeConfig,
        cx: f32,
        cy: f32,
    ) -> Option<PsdRect> {
        let region = dab_bounds(img, cfg, cx, cy)?;
        let wet = self.options.wet.clamp(0.0, 1.0);
        let mix = self.options.mix.clamp(0.0, 1.0);
        let flow = self.options.flow.clamp(0.0, 1.0);
        // A dry brush with nothing on it has nothing to give or smear with.
        if flow <= 0.0 || (wet <= 0.0 && self.paint <= 0.0) {
            return None;
        }
        let tip = |x: i32, y: i32| tip_coverage(cfg, x as f32 + 0.5 - cx, y as f32 + 0.5 - cy);

        // The pickup is the tip-weighted average under the dab, so the tool
        // blends rather than clones.
        let pickup = if wet > 0.0 {
            self.pickup(img, region, tip)
        } else {
            None
        };
        // Dry paints the reservoir as it is; wet paint is thinned with the
        // canvas in the Mix ratio, sliding to pure canvas as the load runs out.
        let canvas_share = if wet <= 0.0 {
            0.0
        } else {
            mix + (1.0 - mix) * (1.0 - self.paint.min(1.0))
        };
        // A wet canvas resists: even at Wet 100 a dab carries only so far,
        // which leaves the streaked, worked look.
        let deposit_alpha = flow * (1.0 - wet * 0.5);

        let mut dirty = None;
        let opacity = cfg.opacity as f32 / 100.0;
        for y in region.top..region.bottom {
            for x in region.left..region.right {
                let reservoir = self.load_at(
                    x as f32 + 0.5 - cx,
                    y as f32 + 0.5 - cy,
                    cfg.diameter as f32,
                );
                let deposit =
                    pickup.map_or(reservoir, |found| lerp(reservoir, found, canvas_share));
                let source = Rgba {
                    r: deposit[0],
                    g: deposit[1],
                    b: deposit[2],
                    a: deposit[3],
                };
                let weight = (tip(x, y) * deposit_alpha * opacity).clamp(0.0, 1.0);
                let existing = img.get(x, y);
                if weight <= 0.0 || (self.preserve_alpha && existing[3] == 0) {
                    continue;
                }
                let roll = if cfg.mode == crate::PaintMode::Dissolve {
                    let hash =
                        (x as u32).wrapping_mul(73_856_093) ^ (y as u32).wrapping_mul(19_349_663);
                    hash as f32 / u32::MAX as f32
                } else {
                    0.0
                };
                let Some((r, g, b, a)) = crate::stroke::blend_pixel(
                    cfg.mode,
                    (existing[0], existing[1], existing[2], existing[3]),
                    &source,
                    weight,
                    roll,
                ) else {
                    continue;
                };
                let mut mixed = [r, g, b, a];
                if self.preserve_alpha {
                    mixed[3] = existing[3];
                }
                if mixed == existing {
                    continue;
                }
                img.set(x, y, mixed);
                dirty = Some(grow(dirty, x, y));
            }
        }

        // A dry brush neither picks up nor runs out: Load has no effect until
        // Wet is above zero.
        if wet > 0.0 {
            if let Some(found) = pickup {
                self.reservoir = lerp(self.reservoir, found, wet * mix * PICKUP_RATE);
                if let Some(load) = &mut self.sampled_load {
                    for pixel in &mut load.data {
                        *pixel = lerp(*pixel, found, wet * mix * PICKUP_RATE);
                    }
                }
            }
            let spacing = match cfg.spacing {
                SpacingMode::Fixed(percent) => percent as f32 / 100.0,
                SpacingMode::VelocityDriven => REFERENCE_SPACING,
            };
            let travel = (spacing.max(0.01) / REFERENCE_SPACING).clamp(0.05, 4.0);
            self.paint = (self.paint - wet * DAB_CONSUMPTION * travel).max(0.0);
        }
        dirty
    }

    fn bristle_dab(
        &mut self,
        img: &mut RgbaImage,
        cfg: &StrokeConfig,
        cx: f32,
        cy: f32,
        tangent: f32,
        tip: BristleTip,
    ) -> Option<PsdRect> {
        let region = dab_bounds(img, cfg, cx, cy)?;
        let wet = self.options.wet.clamp(0.0, 1.0);
        let mix = self.options.mix.clamp(0.0, 1.0);
        let flow = self.options.flow.clamp(0.0, 1.0);
        if flow <= 0.0 || (wet <= 0.0 && self.paint <= 0.0) {
            return None;
        }
        let seed = self.bristle_dab_index.wrapping_mul(0x9E37_79B9_7F4A_7C15)
            ^ (cx.to_bits() as u64).wrapping_mul(0xBF58_476D_1CE4_E5B9)
            ^ (cy.to_bits() as u64);
        self.bristle_dab_index = self.bristle_dab_index.wrapping_add(1);
        let dab = BristleDab::leaned(
            tip,
            cfg.diameter as f32,
            tangent + cfg.angle_deg as f32,
            1.0,
            cfg.bristle_lean,
            seed,
        );
        let count = dab.track_count();
        if wet > 0.0 && self.sampled_load.is_none() {
            let size = cfg.diameter.clamp(1, MAX_LOAD_EDGE as u32) as i32;
            self.sampled_load = Some(RgbaImage {
                width: size,
                height: size,
                data: vec![self.reservoir; (size * size) as usize],
            });
        }
        if self.bristle_tip != Some(tip) || self.bristle_reservoirs.len() != count {
            self.bristle_reservoirs = dab
                .tracks()
                .iter()
                .map(|track| self.load_at(track.root[0], track.root[1], cfg.diameter as f32))
                .collect();
            self.bristle_tip = Some(tip);
        }

        let pickup = self.pickup(img, region, |x, y| {
            dab.coverage(x as f32 + 0.5 - cx, y as f32 + 0.5 - cy)
        });
        let canvas_share = if wet <= 0.0 {
            0.0
        } else {
            mix + (1.0 - mix) * (1.0 - self.paint.min(1.0))
        };
        let deposit_alpha = flow * (1.0 - wet * 0.5);
        let opacity = cfg.opacity as f32 / 100.0;
        let mut dirty = None;
        for y in region.top..region.bottom {
            for x in region.left..region.right {
                let (cover, index) = dab.best_track(x as f32 + 0.5 - cx, y as f32 + 0.5 - cy);
                if cover <= 0.0 {
                    continue;
                }
                let reservoir = self.bristle_reservoirs[index];
                let deposit =
                    pickup.map_or(reservoir, |found| lerp(reservoir, found, canvas_share));
                let source = Rgba {
                    r: deposit[0],
                    g: deposit[1],
                    b: deposit[2],
                    a: deposit[3],
                };
                let weight = (cover * deposit_alpha * opacity).clamp(0.0, 1.0);
                let existing = img.get(x, y);
                if weight <= 0.0 || (self.preserve_alpha && existing[3] == 0) {
                    continue;
                }
                let roll = if cfg.mode == crate::PaintMode::Dissolve {
                    let hash =
                        (x as u32).wrapping_mul(73_856_093) ^ (y as u32).wrapping_mul(19_349_663);
                    hash as f32 / u32::MAX as f32
                } else {
                    0.0
                };
                let Some((r, g, b, a)) = crate::stroke::blend_pixel(
                    cfg.mode,
                    (existing[0], existing[1], existing[2], existing[3]),
                    &source,
                    weight,
                    roll,
                ) else {
                    continue;
                };
                let mut mixed = [r, g, b, a];
                if self.preserve_alpha {
                    mixed[3] = existing[3];
                }
                if mixed == existing {
                    continue;
                }
                img.set(x, y, mixed);
                dirty = Some(grow(dirty, x, y));
            }
        }

        if wet > 0.0 {
            if let Some(found) = pickup {
                for (i, reservoir) in self.bristle_reservoirs.iter_mut().enumerate() {
                    let factor = 0.5
                        + 0.5 * unit_seed(seed ^ (i as u64).wrapping_mul(0x94D0_49BB_1331_11EB));
                    *reservoir = lerp(*reservoir, found, wet * mix * PICKUP_RATE * factor);
                }
                if let Some(load) = &mut self.sampled_load {
                    for y in 0..load.height {
                        for x in 0..load.width {
                            let dx =
                                ((x as f32 + 0.5) / load.width as f32 - 0.5) * cfg.diameter as f32;
                            let dy =
                                ((y as f32 + 0.5) / load.height as f32 - 0.5) * cfg.diameter as f32;
                            let (coverage, index) = dab.best_track(dx, dy);
                            if coverage > 0.0 {
                                load.set(x, y, self.bristle_reservoirs[index]);
                            }
                        }
                    }
                }
            }
            let spacing = match cfg.spacing {
                SpacingMode::Fixed(percent) => percent as f32 / 100.0,
                SpacingMode::VelocityDriven => REFERENCE_SPACING,
            };
            let travel = (spacing.max(0.01) / REFERENCE_SPACING).clamp(0.05, 4.0);
            self.paint = (self.paint - wet * DAB_CONSUMPTION * travel).max(0.0);
        }
        self.reservoir = mean_reservoir(&self.bristle_reservoirs);
        dirty
    }
}

fn bounded_load(load: RgbaImage) -> RgbaImage {
    if load.width <= MAX_LOAD_EDGE && load.height <= MAX_LOAD_EDGE {
        return load;
    }
    let width = load.width.min(MAX_LOAD_EDGE);
    let height = load.height.min(MAX_LOAD_EDGE);
    let mut data = Vec::with_capacity((width * height) as usize);
    for y in 0..height {
        for x in 0..width {
            let rect = PsdRect {
                left: (i64::from(x) * i64::from(load.width) / i64::from(width)) as i32,
                right: (i64::from(x + 1) * i64::from(load.width) / i64::from(width)) as i32,
                top: (i64::from(y) * i64::from(load.height) / i64::from(height)) as i32,
                bottom: (i64::from(y + 1) * i64::from(load.height) / i64::from(height)) as i32,
            };
            data.push(
                average_under(rect, |_, _| 1.0, |x, y| load.get(x, y)).unwrap_or([0, 0, 0, 0]),
            );
        }
    }
    RgbaImage {
        width,
        height,
        data,
    }
}

/// The tip-weighted average colour under a dab, or `None` over nothing but
/// transparency. Averaged premultiplied, so the black behind cleared pixels
/// does not drag the colour down.
fn average_under(
    region: PsdRect,
    tip: impl Fn(i32, i32) -> f32,
    pixel: impl Fn(i32, i32) -> [u8; 4],
) -> Option<[u8; 4]> {
    let (mut sum, mut alpha, mut total) = ([0.0f32; 3], 0.0f32, 0.0f32);
    for y in region.top..region.bottom {
        for x in region.left..region.right {
            let cover = tip(x, y);
            if cover <= 0.0 {
                continue;
            }
            let px = pixel(x, y);
            let a = px[3] as f32 / 255.0;
            for c in 0..3 {
                sum[c] += px[c] as f32 * a * cover;
            }
            alpha += a * cover;
            total += cover;
        }
    }
    if total <= 0.0 || alpha <= 1e-6 {
        return None;
    }
    let to_u8 = |v: f32| v.round().clamp(0.0, 255.0) as u8;
    Some([
        to_u8(sum[0] / alpha),
        to_u8(sum[1] / alpha),
        to_u8(sum[2] / alpha),
        to_u8(alpha / total * 255.0),
    ])
}

fn mean_reservoir(reservoirs: &[[u8; 4]]) -> [u8; 4] {
    if reservoirs.is_empty() {
        return [0, 0, 0, 0];
    }
    std::array::from_fn(|c| {
        (reservoirs.iter().map(|r| r[c] as u32).sum::<u32>() / reservoirs.len() as u32) as u8
    })
}

fn unit_seed(mut x: u64) -> f32 {
    x = x.wrapping_add(0x9E37_79B9_7F4A_7C15);
    x = (x ^ (x >> 30)).wrapping_mul(0xBF58_476D_1CE4_E5B9);
    x = (x ^ (x >> 27)).wrapping_mul(0x94D0_49BB_1331_11EB);
    x ^= x >> 31;
    (x >> 40) as f32 / 16_777_216.0
}

/// Straight-alpha interpolation from `from` toward `to`.
fn lerp(from: [u8; 4], to: [u8; 4], t: f32) -> [u8; 4] {
    let t = t.clamp(0.0, 1.0);
    std::array::from_fn(|c| {
        (from[c] as f32 + (to[c] as f32 - from[c] as f32) * t)
            .round()
            .clamp(0.0, 255.0) as u8
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    const WHITE: [u8; 4] = [255, 255, 255, 255];

    fn image(w: i32, h: i32, f: impl Fn(i32, i32) -> [u8; 4]) -> RgbaImage {
        RgbaImage {
            width: w,
            height: h,
            data: (0..h)
                .flat_map(|y| (0..w).map(move |x| (x, y)))
                .map(|(x, y)| f(x, y))
                .collect(),
        }
    }

    fn brush() -> StrokeConfig {
        StrokeConfig {
            diameter: 10,
            ..StrokeConfig::default()
        }
    }

    fn opts(wet: f32, load: f32, mix: f32) -> MixerOptions {
        MixerOptions {
            wet,
            load,
            mix,
            flow: 1.0,
        }
    }

    fn rgba([r, g, b, a]: [u8; 4]) -> Rgba {
        Rgba { r, g, b, a }
    }

    fn drag(img: &mut RgbaImage, m: &mut MixerBrush, xs: std::ops::Range<i32>) {
        for x in xs {
            m.dab(img, &brush(), x as f32, 16.0);
        }
    }

    #[test]
    fn a_dry_brush_paints_its_own_paint() {
        let mut img = image(32, 32, |_, _| WHITE);
        let red = [220, 20, 20, 255];
        let mut m = MixerBrush::new(opts(0.0, 1.0, 0.0), rgba(red), false);
        assert!(m.dab(&mut img, &brush(), 16.0, 16.0).is_some());
        assert_eq!(img.get(16, 16), red);
    }

    #[test]
    fn a_full_mix_smears_without_adding_colour() {
        let mut img = image(32, 32, |_, _| WHITE);
        let mut m = MixerBrush::new(opts(1.0, 1.0, 1.0), rgba([220, 20, 20, 255]), false);
        drag(&mut img, &mut m, 8..16);
        assert_eq!(img.get(12, 16), WHITE, "the load leaked into a pure smear");
    }

    #[test]
    fn a_wet_brush_drags_colour_along_the_stroke() {
        let mut img = image(
            64,
            32,
            |x, _| if x < 20 { [20, 20, 220, 255] } else { WHITE },
        );
        let mut m = MixerBrush::new(opts(0.8, 1.0, 1.0), rgba(WHITE), false);
        drag(&mut img, &mut m, 10..40);
        let past = img.get(28, 16);
        assert!(
            past[2] > past[0] + 10,
            "no blue carried past the edge: {past:?}"
        );
        assert!(past[0] > 40, "the smear stayed pure blue: {past:?}");
    }

    #[test]
    fn an_empty_wet_brush_keeps_smearing_an_empty_dry_one_stops() {
        let mut img = image(64, 32, |x, _| if x < 20 { [0, 0, 0, 255] } else { WHITE });
        let mut wet = MixerBrush::new(opts(1.0, 0.02, 0.5), rgba(WHITE), false);
        drag(&mut img, &mut wet, 10..40);
        assert!(img.get(26, 16)[0] < 250, "the wet brush stopped once empty");

        let mut img = image(32, 32, |_, _| WHITE);
        let mut dry = MixerBrush::new(opts(0.0, 0.0, 0.0), rgba([0, 0, 0, 255]), false);
        assert_eq!(dry.dab(&mut img, &brush(), 16.0, 16.0), None);
        assert_eq!(img.get(16, 16), WHITE);
    }

    #[test]
    fn transparency_does_not_darken_the_pickup_and_a_lock_keeps_alpha() {
        let clear = [0, 0, 0, 0];
        let mut img = image(
            32,
            32,
            |_, y| if y < 16 { [240, 200, 40, 255] } else { clear },
        );
        let mut m = MixerBrush::new(opts(1.0, 1.0, 1.0), rgba(clear), true);
        m.dab(&mut img, &brush(), 16.0, 15.0);
        let px = img.get(16, 12);
        assert!(
            px[0] > 150 && px[1] > 120,
            "the empty half greyed the pickup: {px:?}"
        );
        assert_eq!(
            img.get(16, 18),
            clear,
            "a locked transparent pixel was painted"
        );
    }

    #[test]
    fn the_reservoir_takes_on_what_a_wet_brush_crosses() {
        let mut img = image(64, 32, |_, _| [20, 200, 20, 255]);
        let mut m = MixerBrush::new(opts(1.0, 1.0, 1.0), rgba([200, 20, 20, 255]), false);
        drag(&mut img, &mut m, 10..20);
        let carried = m.reservoir();
        assert!(
            carried.g > carried.r,
            "the reservoir kept its own paint: {carried:?}"
        );
    }

    #[test]
    fn sample_all_layers_picks_up_from_the_composite() {
        let mut img = image(32, 32, |_, _| WHITE);
        let blue = [20, 20, 220, 255];
        let mut m = MixerBrush::new(opts(1.0, 1.0, 1.0), rgba(WHITE), false);
        m.sampled = Some(image(32, 32, |_, _| blue));
        m.dab(&mut img, &brush(), 16.0, 16.0);
        let px = img.get(16, 16);
        assert!(
            px[2] > px[0] + 10,
            "the composite was not picked up: {px:?}"
        );
        assert!(m.reservoir().b > m.reservoir().r, "{:?}", m.reservoir());

        let mut img = image(32, 32, |_, _| WHITE);
        let mut m = MixerBrush::new(opts(1.0, 1.0, 1.0), rgba(WHITE), false);
        m.dab(&mut img, &brush(), 16.0, 16.0);
        assert_eq!(img.get(16, 16), WHITE, "the layer alone stays a pure smear");
    }

    #[test]
    fn preset_strokes_hold_their_documented_ordering() {
        let band = |x: i32, _| if x < 20 { [20, 20, 220, 255] } else { WHITE };
        let drag_red = |wet: f32, load: f32, mix: f32| {
            let mut img = image(64, 32, band);
            let mut m = MixerBrush::new(opts(wet, load, mix), rgba([220, 20, 20, 255]), false);
            drag(&mut img, &mut m, 10..40);
            img.get(30, 16)
        };
        let dry = drag_red(0.0, 0.5, 0.0);
        let moist = drag_red(0.5, 0.5, 0.6);
        let wet = drag_red(1.0, 1.0, 1.0);
        assert_eq!(dry, [220, 20, 20, 255], "Dry lays the reservoir down");
        assert!(moist[2] > dry[2], "Moist picks up no canvas: {moist:?}");
        assert!(
            wet[2] as u32 + 2 >= wet[0] as u32,
            "Very Wet kept the brush's red: {wet:?}"
        );
    }

    fn bristle_cfg() -> StrokeConfig {
        StrokeConfig {
            diameter: 40,
            spacing: SpacingMode::Fixed(25),
            bristle: Some(crate::bristle::BristleTip {
                shape: crate::bristle::BristleShape::Round,
                bristles: 35,
                length: 60,
                thickness: 30,
                stiffness: 50,
            }),
            ..StrokeConfig::default()
        }
    }

    #[test]
    fn wet_bristle_stroke_varies_across_the_tip() {
        let band = |x: i32, _| if x < 32 { [20, 20, 220, 255] } else { WHITE };
        let mut img = image(64, 32, band);
        let mut m = MixerBrush::new(opts(1.0, 1.0, 1.0), rgba([220, 20, 20, 255]), false);
        for x in 10..50 {
            m.dab(&mut img, &bristle_cfg(), x as f32, 16.0);
        }
        let mut colors = std::collections::HashSet::new();
        for y in 0..32 {
            let px = img.get(40, y);
            if px != [20, 20, 220, 255] && px != WHITE {
                colors.insert(px);
            }
        }
        assert!(
            colors.len() > 1,
            "the wet bristle tip deposited one colour: {colors:?}"
        );
    }

    #[test]
    fn dry_bristle_stroke_stays_crisp() {
        let band = |x: i32, _| if x < 32 { [20, 20, 220, 255] } else { WHITE };
        let mut img = image(64, 32, band);
        let mut m = MixerBrush::new(opts(0.0, 1.0, 0.0), rgba([220, 20, 20, 255]), false);
        for x in 10..50 {
            m.dab(&mut img, &bristle_cfg(), x as f32, 16.0);
        }
        for y in 0..32 {
            let px = img.get(40, y);
            if px != [20, 20, 220, 255] && px != WHITE {
                assert!(
                    px[0] > px[2],
                    "a dry bristle dragged canvas blue into the deposit: {px:?}"
                );
            }
        }
    }

    #[test]
    fn sampled_solid_load() {
        let load = image(10, 10, |x, _| {
            if x < 5 {
                [255, 0, 0, 255]
            } else {
                [0, 0, 255, 255]
            }
        });
        let mut m = MixerBrush::new(opts(0.0, 1.0, 0.0), rgba(WHITE), false);
        m.set_sampled_load(load, true);
        let mut img = image(32, 32, |_, _| WHITE);
        m.dab(&mut img, &brush(), 16.0, 16.0);
        assert_eq!(img.get(14, 16), img.get(18, 16));
        assert_ne!(img.get(14, 16), WHITE);
    }

    #[test]
    fn sampled_varying_load() {
        let load = image(10, 10, |x, _| {
            if x < 5 {
                [255, 0, 0, 255]
            } else {
                [0, 0, 255, 255]
            }
        });
        let mut m = MixerBrush::new(opts(0.0, 1.0, 0.0), rgba(WHITE), false);
        m.set_sampled_load(load, false);
        let mut img = image(32, 32, |_, _| WHITE);
        m.dab(&mut img, &brush(), 16.0, 16.0);
        assert_ne!(img.get(14, 16), img.get(18, 16));
    }

    #[test]
    fn bristle_sampled_load() {
        let load = image(40, 40, |_, y| {
            if y < 20 {
                [255, 0, 0, 255]
            } else {
                [0, 0, 255, 255]
            }
        });
        let mut m = MixerBrush::new(opts(0.0, 1.0, 0.0), rgba(WHITE), false);
        m.set_sampled_load(load.clone(), false);
        let mut first = image(64, 64, |_, _| WHITE);
        m.dab(&mut first, &bristle_cfg(), 32.0, 32.0);
        let mut next = MixerBrush::new(opts(0.0, 1.0, 0.0), m.reservoir(), false);
        next.set_sampled_load(m.sampled_load().expect("varying load carried"), false);
        let mut second = image(64, 64, |_, _| WHITE);
        next.dab(&mut second, &bristle_cfg(), 32.0, 32.0);
        for (name, img) in [("first", &first), ("second", &second)] {
            assert!(
                img.data.iter().any(|px| px[0] > px[2]),
                "missing red in {name} stroke"
            );
            assert!(
                img.data.iter().any(|px| px[2] > px[0]),
                "missing blue in {name} stroke"
            );
        }
        let mut solid = MixerBrush::new(opts(0.0, 1.0, 0.0), rgba(WHITE), false);
        solid.set_sampled_load(load, true);
        solid.dab(&mut image(48, 48, |_, _| WHITE), &bristle_cfg(), 24.0, 24.0);
        assert!(!solid.bristle_reservoirs.is_empty());
        assert!(solid
            .bristle_reservoirs
            .iter()
            .all(|r| *r == solid.bristle_reservoirs[0]));
    }

    #[test]
    fn wet_uniform_bristle_load_carries_variation() {
        let mut m = MixerBrush::new(opts(1.0, 1.0, 1.0), rgba([220, 20, 20, 255]), false);
        let mut canvas = image(48, 48, |_, _| [20, 20, 220, 255]);
        m.dab(&mut canvas, &bristle_cfg(), 24.0, 24.0);
        let load = m.sampled_load().expect("wet bristle pigment must carry");
        assert!(load.data.iter().any(|pixel| *pixel != load.data[0]));
        let mut next = MixerBrush::new(opts(0.0, 1.0, 0.0), m.reservoir(), false);
        next.set_sampled_load(load, false);
        next.dab(&mut image(48, 48, |_, _| WHITE), &bristle_cfg(), 24.0, 24.0);
        assert!(next
            .bristle_reservoirs
            .iter()
            .any(|r| *r != next.bristle_reservoirs[0]));
    }

    #[test]
    fn sampled_load_work_is_bounded() {
        let load = image(400, 400, |x, _| {
            if x < 200 {
                [255, 0, 0, 255]
            } else {
                [0, 0, 255, 255]
            }
        });
        let mut mixer = MixerBrush::new(opts(1.0, 1.0, 1.0), rgba(WHITE), false);
        mixer.set_sampled_load(load, false);
        let carried = mixer.sampled_load().expect("sampled load");
        assert_eq!(
            (carried.width, carried.height),
            (MAX_LOAD_EDGE, MAX_LOAD_EDGE)
        );
        assert_ne!(carried.get(0, 0), carried.get(MAX_LOAD_EDGE - 1, 0));
        let stripes = image(128, 128, |x, _| {
            if x % 2 == 0 {
                [240, 20, 10, 255]
            } else {
                [0, 0, 0, 0]
            }
        });
        mixer.set_sampled_load(stripes, false);
        let reduced = mixer.sampled_load().expect("reduced stripes");
        assert_eq!(reduced.get(0, 0), [240, 20, 10, 128]);
        let mut uniform = MixerBrush::new(opts(1.0, 1.0, 1.0), rgba(WHITE), false);
        let mut cfg = bristle_cfg();
        cfg.diameter = 5000;
        uniform.dab(&mut image(8, 8, |_, _| [20, 20, 220, 255]), &cfg, 4.0, 4.0);
        let carried = uniform.sampled_load().expect("wet bristle load");
        assert_eq!(
            (carried.width, carried.height),
            (MAX_LOAD_EDGE, MAX_LOAD_EDGE)
        );
    }

    #[test]
    fn mixer_applies_mode_opacity() {
        let base = [200, 100, 50, 255];
        let deposit = [100, 200, 250, 255];
        let product = |s: u8, d: u8| ((s as u32 * d as u32) / 255) as u8;

        let mut img = image(32, 32, |_, _| base);
        let mut m = MixerBrush::new(opts(0.0, 1.0, 0.0), rgba(deposit), false);
        let mut cfg = brush();
        cfg.mode = crate::PaintMode::Multiply;
        cfg.opacity = 100;
        m.dab(&mut img, &cfg, 16.0, 16.0);
        let full = img.get(16, 16);
        for c in 0..3 {
            let expected = product(deposit[c], base[c]);
            assert!(
                (full[c] as i32 - expected as i32).abs() <= 1,
                "Multiply channel {c}: {full:?} vs {expected}"
            );
        }
        assert_eq!(full[3], 255);

        let mut img = image(32, 32, |_, _| base);
        let mut m = MixerBrush::new(opts(0.0, 1.0, 0.0), rgba(deposit), false);
        cfg.opacity = 50;
        m.dab(&mut img, &cfg, 16.0, 16.0);
        let half = img.get(16, 16);
        for c in 0..3 {
            let expected = ((full[c] as u32 + base[c] as u32) / 2) as u8;
            assert!(
                (half[c] as i32 - expected as i32).abs() <= 1,
                "Opacity 50 channel {c}: {half:?} vs {expected}"
            );
        }
    }
}
