//! Stroke engine: dab coverage accumulation and per-pixel compositing.

use crate::art_history::{layer_local, ArtHistoryBrush, ArtHistoryOptions};
use crate::bristle::BristleDab;
use crate::eraser::{BackgroundEraseOptions, BackgroundEraser};
use crate::focus::{FocusBrush, FocusOptions};
use crate::healing::RgbaImage;
use crate::media_tip::{MediaDab, MediaTip};
use crate::mixer::{MixerBrush, MixerOptions};
use crate::replace::{dab_bounds, ColorReplacer, ReplaceOptions};
use crate::smudge::{SmudgeBrush, SmudgeOptions};
use crate::spacing::DabPlacer;
use crate::stamp::StampSource;
use crate::texture::{DualTrail, TextureTile};
use crate::tip::TipParams;
use crate::tone::{ToneBrush, ToneOptions};
use crate::tone_native::NativeToneBrush;
use crate::{PaintMode, Rgba, StrokeConfig, StrokeSample};
use pictura_core::{
    layer_pixel_locked, layer_transparency_locked, BitDepth, ColorMode, Document, Layer, Plane,
    PsdRect,
};
use raster::{cells, write_back, write_pixel, CellPlanes, DabRaster};
use std::sync::Arc;
use surface::LazyPixels;

/// Deterministic stroke seed; Dissolve randomness must not vary between runs.
const STROKE_SEED: u64 = 0x9E37_79B9_7F4A_7C15;

#[derive(Debug)]
pub enum PaintError {
    EmptyDocument,
    NoRasterLayer,
    /// The target layer's pixel or transparency lock refuses the stroke.
    Locked,
    /// The tool works on 8-bit documents only.
    UnsupportedDepth,
}

/// What a stroke's dabs do. `Paint` accumulates coverage and composites the
/// paint colour (Brush, Pencil); the others read the layer at every dab and
/// write into it directly.
#[derive(Clone, Copy, Debug, PartialEq)]
pub enum StrokeKind {
    Paint,
    /// Color Replacement: `cfg.color` replaces what matches the sample;
    /// `cfg.background` is the Background Swatch reference.
    Replace(ReplaceOptions),
    /// Mixer Brush, starting with `reservoir` on the brush.
    Mixer {
        options: MixerOptions,
        reservoir: Rgba,
    },
    /// Background Eraser: erases what matches the sample to transparency,
    /// sparing `cfg.color` when protected; `cfg.background` is the Background
    /// Swatch reference. Overrides Lock Transparency.
    BackgroundErase(BackgroundEraseOptions),
}

enum DabEngine {
    Replace(ColorReplacer),
    Mixer(MixerBrush),
    ArtHistory(ArtHistoryBrush),
    BackgroundErase(BackgroundEraser),
    Focus(FocusBrush),
    Smudge(SmudgeBrush),
    Tone(ToneBrush),
    /// A 16-bpc tone stroke over the layer's retained native planes.
    ToneNative(NativeToneBrush),
}

/// A per-dab engine and the layer pixels it edits in place.
struct PerDab {
    engine: DabEngine,
    pixels: RgbaImage,
    /// Set when `pixels` fills on demand instead of starting as the whole layer.
    lazy: Option<LazyPixels>,
}

pub struct StrokeOutcome {
    pub document: Document,
    pub dirty: PsdRect,
}

#[derive(Debug, PartialEq)]
pub struct SampledTip {
    width: usize,
    height: usize,
    coverage: Vec<u8>,
}

impl SampledTip {
    pub fn new(width: u32, height: u32, coverage: Vec<u8>) -> Option<Self> {
        let width = width as usize;
        let height = height as usize;
        if width == 0 || height == 0 || width.checked_mul(height)? != coverage.len() {
            return None;
        }
        Some(Self {
            width,
            height,
            coverage,
        })
    }

    /// The sample's longer side in pixels: the size CS6's Use Sample Size sets.
    pub fn size(&self) -> u32 {
        self.width.max(self.height) as u32
    }

    pub(crate) fn coverage(&self, tip: &TipParams, dx: f32, dy: f32) -> f32 {
        let x = dx * tip.cos - dy * tip.sin;
        let y = dx * tip.sin + dy * tip.cos;
        let x = if tip.flip_x { -x } else { x };
        let y = if tip.flip_y { -y } else { y };
        let side = self.width.max(self.height) as f32;
        let px = x * side / (2.0 * tip.radius) + self.width as f32 / 2.0;
        let py = y * side / (2.0 * tip.round_radius) + self.height as f32 / 2.0;
        if px < 0.0 || py < 0.0 || px >= self.width as f32 || py >= self.height as f32 {
            return 0.0;
        }
        f32::from(self.coverage[py as usize * self.width + px as usize]) / 255.0
    }
}

/// A live stroke. It paints the document handed to each call in place; the
/// pixels it is about to change are kept in `saved`, which every dab blends
/// against so the stroke's result does not depend on its own earlier dabs.
pub struct Stroke {
    saved: Saved,
    /// The target's rect when the stroke began, so a cancelled stroke can
    /// shrink a layer that grew back to it (#1208).
    original_rect: PsdRect,
    /// The target layer's transparency lock, read once at the start.
    locked: bool,
    cfg: StrokeConfig,
    tip: TipParams,
    sampled_tip: Option<SampledTip>,
    tip_wear: f32,
    placer: DabPlacer,
    /// The stroke's accumulated and applied coverage, tiled like the layer
    /// and empty until a dab reaches a tile, so their memory follows the
    /// tiles the stroke covers (#1213).
    scratch: Plane<u8>,
    applied: Plane<u8>,
    dirty: Option<PsdRect>,
    dab_dirty: Option<PsdRect>,
    layer_path: Vec<usize>,
    rect: PsdRect,
    /// Positions of the R, G, B and alpha planes in the layer's channel list.
    /// Fixed for the life of the stroke: re-scanning that list per changed
    /// pixel is the bulk of a large dab's raster cost.
    ch: PlaneIndex,
    paint: Rgba,
    rng: u64,
    started: bool,
    painted: bool,
    /// The last sample's pressure, so a held dab keeps the pressure it was
    /// pressed with when the pressure overrides are on.
    last_pressure: f32,
    /// The last sample's full device input and the path tangents, so a held
    /// dab repeats the pose it was pressed with and Direction has a tangent.
    last_input: crate::dynamics::DynamicsInput,
    last_tangent: f32,
    initial_tangent: f32,
    last_sample: Option<(f32, f32)>,
    /// The sample before `last_sample`, for Smoothing's curve.
    prev_sample: Option<(f32, f32)>,
    /// Texture's pattern, resolved once at the start.
    texture: Option<TextureTile>,
    /// Dual Brush's secondary stamps.
    dual: Option<DualTrail>,
    /// The dab index and the color chosen once for a per-stroke Color
    /// Dynamics setting.
    dab_index: u32,
    stroke_color: Option<Rgba>,
    per_dab: Option<PerDab>,
    source: Option<StampSource>,
    /// Raster every dab on one thread: the reference the banded raster is
    /// held to.
    serial: bool,
    inverse_grayscale: bool,
    coverage_clip: Option<Coverage>,
}

impl Stroke {
    pub fn shared_source_image(&self) -> Option<Arc<RgbaImage>> {
        self.source.as_ref().and_then(StampSource::shared_image)
    }

    pub fn begin_at(doc: &Document, path: &str, cfg: StrokeConfig) -> Result<Stroke, PaintError> {
        Stroke::begin_kind(doc, path, cfg, StrokeKind::Paint)
    }

    /// Start a stroke whose dabs behave as `kind`.
    pub fn begin_kind(
        doc: &Document,
        path: &str,
        cfg: StrokeConfig,
        kind: StrokeKind,
    ) -> Result<Stroke, PaintError> {
        if doc.layers.is_empty() {
            return Err(PaintError::EmptyDocument);
        }
        let indices = parse_layer_path(path).ok_or(PaintError::NoRasterLayer)?;
        let cfg = cfg.sanitized();
        let target = layer_at(doc, &indices).ok_or(PaintError::NoRasterLayer)?;
        if target.is_group() || target.has_adjustment_content() {
            return Err(PaintError::NoRasterLayer);
        }
        if layer_pixel_locked(target) {
            return Err(PaintError::Locked);
        }
        if layer_transparency_locked(target) && (cfg.mode == PaintMode::Clear || cfg.auto_erase) {
            return Err(PaintError::Locked);
        }
        let rect = target.rect;
        let w = rect.width().max(0) as usize;
        let h = rect.height().max(0) as usize;
        let scratch = Plane::filled(w, h, 1, 0u8);
        let applied = Plane::filled(w, h, 1, 0u8);
        let per_dab =
            match kind {
                StrokeKind::Paint => None,
                StrokeKind::Replace(options) => Some(DabEngine::Replace(ColorReplacer::new(
                    w * h,
                    options,
                    cfg.background,
                ))),
                StrokeKind::Mixer { options, reservoir } => Some(DabEngine::Mixer(
                    MixerBrush::new(options, reservoir, layer_transparency_locked(target)),
                )),
                StrokeKind::BackgroundErase(options) => Some(DabEngine::BackgroundErase(
                    BackgroundEraser::new(options, cfg.background),
                )),
            }
            .map(|engine| PerDab {
                engine,
                pixels: layer_rgba(target),
                lazy: None,
            });
        let ch = plane_index(target);
        Ok(Stroke {
            saved: Saved::new(target, ch),
            original_rect: rect,
            locked: layer_transparency_locked(target),
            cfg,
            tip: TipParams::new(&cfg),
            sampled_tip: None,
            tip_wear: cfg.media_tip.map_or(0.0, MediaTip::initial_wear),
            placer: DabPlacer::new(cfg.spacing, cfg.diameter as f32),
            scratch,
            applied,
            dirty: None,
            dab_dirty: None,
            layer_path: indices,
            rect,
            ch,
            paint: cfg.color,
            rng: STROKE_SEED,
            started: false,
            painted: false,
            last_pressure: 1.0,
            last_input: crate::dynamics::DynamicsInput::default(),
            last_tangent: 0.0,
            initial_tangent: 0.0,
            last_sample: None,
            prev_sample: None,
            texture: cfg.dynamics.texture.tile(),
            dual: DualTrail::new(&cfg.dynamics.dual),
            dab_index: 0,
            stroke_color: None,
            per_dab,
            source: None,
            serial: false,
            inverse_grayscale: false,
            coverage_clip: None,
        })
    }

    /// Start a Paint stroke whose colour at each pixel comes from `source`
    /// (Clone Stamp, Pattern Stamp, History Brush) instead of `cfg.color`.
    pub fn begin_source(
        doc: &Document,
        path: &str,
        cfg: StrokeConfig,
        source: StampSource,
    ) -> Result<Stroke, PaintError> {
        let mut stroke = Stroke::begin_kind(doc, path, cfg, StrokeKind::Paint)?;
        stroke.source = Some(source);
        Ok(stroke)
    }

    /// Start an Art History Brush stroke painting stylized strokes coloured
    /// from `source`, a document-space image of the source state's layer.
    /// 8-bit documents only.
    pub fn begin_art_history(
        doc: &Document,
        path: &str,
        cfg: StrokeConfig,
        source: Arc<RgbaImage>,
        options: ArtHistoryOptions,
    ) -> Result<Stroke, PaintError> {
        if doc.depth != BitDepth::Eight {
            return Err(PaintError::UnsupportedDepth);
        }
        let mut stroke = Stroke::begin_kind(doc, path, cfg, StrokeKind::Paint)?;
        let target = layer_at(doc, &stroke.layer_path).ok_or(PaintError::NoRasterLayer)?;
        let brush = ArtHistoryBrush::new(
            options,
            layer_local(&source, stroke.rect),
            layer_transparency_locked(target),
        );
        stroke.per_dab = Some(PerDab {
            engine: DabEngine::ArtHistory(brush),
            pixels: layer_rgba(target),
            lazy: None,
        });
        Ok(stroke)
    }

    /// Start a Blur or Sharpen stroke. `sampled` is the layer-local composite
    /// Sample All Layers reads; `None` reads the layer. 8-bit documents only.
    pub fn begin_focus(
        doc: &Document,
        path: &str,
        cfg: StrokeConfig,
        options: FocusOptions,
        sampled: Option<RgbaImage>,
    ) -> Result<Stroke, PaintError> {
        Stroke::begin_retouch(doc, path, cfg, |_, target| {
            DabEngine::Focus(FocusBrush::new(
                options,
                sampled,
                layer_transparency_locked(target),
            ))
        })
    }

    /// Start a Mixer Brush stroke. `sampled` as for [`Stroke::begin_focus`].
    pub fn begin_mixer(
        doc: &Document,
        path: &str,
        cfg: StrokeConfig,
        options: MixerOptions,
        reservoir: Rgba,
        sampled: Option<RgbaImage>,
    ) -> Result<Stroke, PaintError> {
        let mut stroke =
            Stroke::begin_kind(doc, path, cfg, StrokeKind::Mixer { options, reservoir })?;
        if let Some(PerDab {
            engine: DabEngine::Mixer(mixer),
            ..
        }) = stroke.per_dab.as_mut()
        {
            mixer.sampled = sampled;
        }
        Ok(stroke)
    }

    /// Start a Smudge stroke; `cfg.color` is the Finger Painting colour.
    /// `sampled` as for [`Stroke::begin_focus`]. 8-bit documents only.
    pub fn begin_smudge(
        doc: &Document,
        path: &str,
        cfg: StrokeConfig,
        options: SmudgeOptions,
        sampled: Option<RgbaImage>,
    ) -> Result<Stroke, PaintError> {
        Stroke::begin_retouch(doc, path, cfg, |_, target| {
            let paint = [cfg.color.r, cfg.color.g, cfg.color.b, cfg.color.a];
            let locked = layer_transparency_locked(target);
            DabEngine::Smudge(SmudgeBrush::new(options, sampled, locked, paint))
        })
    }

    /// Start a Dodge, Burn, or Sponge stroke. 8-bit and 16-bpc documents; a
    /// 16-bpc layer with an authoritative native store is toned at 16 bits.
    pub fn begin_tone(
        doc: &Document,
        path: &str,
        cfg: StrokeConfig,
        options: ToneOptions,
    ) -> Result<Stroke, PaintError> {
        if !matches!(doc.depth, BitDepth::Eight | BitDepth::Sixteen) {
            return Err(PaintError::UnsupportedDepth);
        }
        if !matches!(
            doc.source.depth(),
            None | Some(BitDepth::Eight | BitDepth::Sixteen)
        ) {
            return Err(PaintError::UnsupportedDepth);
        }
        let options = ToneOptions {
            grayscale: doc.mode == ColorMode::Grayscale,
            ..options
        };
        let gray = options.grayscale;
        let native = match crate::fill_native::native_plan(doc, path, gray) {
            crate::fill_native::NativePlan::Store(BitDepth::Sixteen) => true,
            crate::fill_native::NativePlan::Store(_) => {
                return Err(PaintError::UnsupportedDepth);
            }
            crate::fill_native::NativePlan::Refused => {
                return Err(PaintError::UnsupportedDepth);
            }
            crate::fill_native::NativePlan::Copy => false,
        };
        let mut stroke = Stroke::begin_kind(doc, path, cfg, StrokeKind::Paint)?;
        let target = layer_at(doc, &stroke.layer_path).ok_or(PaintError::NoRasterLayer)?;
        let (lazy, pixels) = LazyPixels::new(target);
        if native {
            let ids: &[i16] = if gray { &[0] } else { &[0, 1, 2] };
            if !stroke.saved.enable_native(target, ids) {
                return Err(PaintError::UnsupportedDepth);
            }
            stroke.per_dab = Some(PerDab {
                engine: DabEngine::ToneNative(NativeToneBrush::new(options, gray)),
                pixels,
                lazy: Some(lazy),
            });
        } else {
            stroke.per_dab = Some(PerDab {
                engine: DabEngine::Tone(ToneBrush::new(options)),
                pixels,
                lazy: Some(lazy),
            });
        }
        Ok(stroke)
    }

    /// A stroke whose dabs run the per-dab `engine` built for the target layer.
    fn begin_retouch(
        doc: &Document,
        path: &str,
        cfg: StrokeConfig,
        engine: impl FnOnce(&Stroke, &Layer) -> DabEngine,
    ) -> Result<Stroke, PaintError> {
        if doc.depth != BitDepth::Eight {
            return Err(PaintError::UnsupportedDepth);
        }
        let mut stroke = Stroke::begin_kind(doc, path, cfg, StrokeKind::Paint)?;
        let target = layer_at(doc, &stroke.layer_path).ok_or(PaintError::NoRasterLayer)?;
        stroke.per_dab = Some(PerDab {
            engine: engine(&stroke, target),
            pixels: layer_rgba(target),
            lazy: None,
        });
        Ok(stroke)
    }

    /// Feed one sample, painting `doc` (the document the stroke began on) in
    /// place. Returns `true` when any pixel's accumulated coverage changed.
    pub fn sample(&mut self, doc: &mut Document, s: StrokeSample) -> bool {
        let mut input = crate::dynamics::DynamicsInput::from_pressure(s.pressure);
        if self
            .per_dab
            .as_ref()
            .is_some_and(|per| matches!(&per.engine, DabEngine::BackgroundErase(_)))
        {
            input.wheel = 1.0;
        }
        self.sample_with(doc, s, input)
    }

    /// Feed one sample with the full tablet input (pressure, tilt, rotation,
    /// wheel). [`Stroke::sample`] supplies pressure only.
    pub fn sample_with(
        &mut self,
        doc: &mut Document,
        s: StrokeSample,
        input: crate::dynamics::DynamicsInput,
    ) -> bool {
        let cfg = self.cfg;
        if !self.ensure_rect_for_sample(doc, s.x, s.y) {
            return false;
        }
        if self.rect.width() <= 0 || self.rect.height() <= 0 {
            return false;
        }
        let sx = s.x - self.rect.left as f32;
        let sy = s.y - self.rect.top as f32;

        if !self.started {
            self.started = true;
            if cfg.auto_erase && self.pixel_rgb_matches(doc, sx, sy, cfg.color) {
                self.paint = cfg.background;
            }
        }

        let tangent = match self.last_sample {
            Some((lx, ly)) => {
                let dx = sx - lx;
                let dy = sy - ly;
                if dx.abs() + dy.abs() > f32::EPSILON {
                    dy.atan2(dx).to_degrees()
                } else {
                    self.last_tangent
                }
            }
            None => 0.0,
        };
        if self.last_sample.is_none() {
            self.initial_tangent = tangent;
        }
        self.last_tangent = tangent;
        let path = if cfg.smoothing {
            smoothing::smooth_path(self.prev_sample, self.last_sample, (sx, sy))
        } else {
            vec![(sx, sy)]
        };
        self.prev_sample = self.last_sample;
        self.last_sample = Some((sx, sy));

        let mut dabs = Vec::new();
        if let Some(dual) = self.dual.as_mut() {
            dual.begin_step();
        }
        for (px, py) in path {
            self.placer.feed(px, py, &mut dabs);
            if let Some(dual) = self.dual.as_mut() {
                dual.feed(px, py, tangent);
            }
        }
        self.last_pressure = s.pressure.clamp(0.0, 1.0);
        self.last_input = input;
        // ponytail: the placer keeps the stroke's spacing; CS6 scales spacing
        // with the live pressure-sized tip, so a very light stroke can space
        // its dabs for the full diameter.
        let sample_cfg = self.cfg.pressure_scaled(self.last_pressure);
        self.paint_dabs(doc, dabs, sample_cfg, tangent)
    }

    /// Dab again at the last sample: the Airbrush's time-driven build-up for a
    /// pointer that has not moved. Returns `true` as [`Stroke::sample`] does.
    pub fn hold(&mut self, doc: &mut Document) -> bool {
        let mut dabs = Vec::new();
        self.placer.repeat_last(&mut dabs);
        let sample_cfg = self.cfg.pressure_scaled(self.last_pressure);
        let tangent = self.last_tangent;
        !dabs.is_empty() && self.paint_dabs(doc, dabs, sample_cfg, tangent)
    }

    fn paint_dabs(
        &mut self,
        doc: &mut Document,
        dabs: Vec<(f32, f32)>,
        cfg: StrokeConfig,
        tangent: f32,
    ) -> bool {
        if self.per_dab.is_some() {
            return self.apply_per_dab(doc, &dabs, tangent);
        }

        let (w, h) = (self.rect.width() as usize, self.rect.height() as usize);
        let mut changed = false;
        // Dissolve draws one random roll per painted pixel in raster order, so
        // its dabs stay on one thread; every other pixel depends on nothing but
        // its own inputs, so the bands give the serial raster's bytes.
        let serial = self.serial || cfg.mode == PaintMode::Dissolve;

        let dynamics = cfg.dynamics;
        let input = dynamics.effective_input(self.last_input);
        // Color Dynamics draws once per stroke unless Apply Per Tip is on.
        if dynamics.color.enabled && !dynamics.color.apply_per_tip && self.stroke_color.is_none() {
            let base = self.paint;
            let background = cfg.background;
            let dab = self.dab_index;
            self.stroke_color = Some(dynamics.color(base, background, input, dab, &mut self.rng));
        }

        // Place and jitter every dab of this step first, so the raster below can
        // split `self` and read the base layer while writing the working one.
        let mut placed: Vec<PlacedDab> = Vec::new();
        for (dab_x, dab_y) in dabs {
            let count = dynamics.count(cfg.count, input, self.dab_index, &mut self.rng);
            for _ in 0..count.max(1) {
                placed.push(self.placed_dab(cfg, input, tangent, dab_x, dab_y));
            }
        }

        // Split the stroke into its disjoint parts so the saved pixels can be
        // read while the layer is written, with the layer path, the channel
        // list and the saved planes all resolved once per sample.
        let Stroke {
            saved,
            locked,
            layer_path,
            scratch,
            applied,
            tip,
            sampled_tip,
            tip_wear,
            rng,
            dirty,
            dab_dirty,
            ch,
            painted,
            rect,
            source,
            inverse_grayscale,
            coverage_clip,
            texture,
            dual,
            ..
        } = self;
        let path: &[usize] = layer_path;
        let Some(work_layer) = layer_at_mut(doc, path).filter(|l| saved.fits(l, *ch)) else {
            return false;
        };
        // Every pixel a dab writes lies in its bounding box, so saving the
        // boxes first leaves the stencil only saved pixels to read.
        for dab in &placed {
            let radius = dab_reach(dab.tip.as_ref().unwrap_or(&cfg))
                * if sampled_tip.is_some() {
                    std::f32::consts::SQRT_2
                } else {
                    1.0
                };
            saved.save(
                work_layer,
                *ch,
                (dab.x - radius).floor() as i32 - 1,
                (dab.y - radius).floor() as i32 - 1,
                (dab.x + radius).ceil() as i32 + 1,
                (dab.y + radius).ceil() as i32 + 1,
            );
        }
        let stencil = Stencil {
            inverse_grayscale: *inverse_grayscale,
            coverage_clip: coverage_clip.as_ref(),
            base: saved,
            locked: *locked,
            cfg,
            source: source.as_ref(),
            rect: *rect,
        };
        // A pressure-scaled diameter needs its own profile; otherwise the
        // stroke's hoisted one is exact.
        let sample_tip = if cfg.pressure_size {
            TipParams::new(&cfg)
        } else {
            *tip
        };

        for dab in placed {
            // The hoisted profile is exact when the dynamics left the tip
            // alone; a jittered dab rebuilds it from its own tip.
            let eff_cfg = dab.tip.unwrap_or(cfg);
            let params = if dab.tip.is_some() {
                TipParams::new(&eff_cfg)
            } else {
                sample_tip
            };
            let radius = dab_reach(&eff_cfg)
                * if sampled_tip.is_some() {
                    std::f32::consts::SQRT_2
                } else {
                    1.0
                };
            let bristle_dab = eff_cfg.bristle.map(|tip| {
                BristleDab::leaned(
                    tip,
                    eff_cfg.diameter as f32,
                    tangent + eff_cfg.angle_deg as f32,
                    dab.pressure,
                    eff_cfg.bristle_lean,
                    dab.bristle_seed,
                )
            });
            let media = eff_cfg
                .media_tip
                .filter(|_| sampled_tip.is_none())
                .map(|tip| {
                    MediaDab::new(
                        tip,
                        *tip_wear,
                        dab.pressure,
                        eff_cfg.hardness,
                        dab.bristle_seed,
                    )
                });
            let y0 = ((dab.y - radius).floor() as i32).max(0);
            let y1 = ((dab.y + radius).ceil() as i32).min(h as i32 - 1);
            if y1 < y0 {
                continue;
            }
            let x0 = ((dab.x - radius).floor() as i32).max(0);
            let x1 = ((dab.x + radius).ceil() as i32).min(w as i32 - 1);
            if x1 < x0 {
                continue;
            }
            let dual_mask = dual
                .as_ref()
                .map(|d| d.near(x0 as f32, y0 as f32, (x1 + 1) as f32, (y1 + 1) as f32));
            let raster = DabRaster {
                params: &params,
                texture: texture.as_ref(),
                texture_depth: dab.texture_depth,
                dual: dual_mask.as_ref(),
                bristle: bristle_dab.as_ref(),
                sampled: sampled_tip.as_ref(),
                media: media.as_ref(),
                dab_x: dab.x,
                dab_y: dab.y,
                flow: dab.flow,
                opacity: dab.opacity,
                paint: dab.paint,
                width: w,
                stencil: &stencil,
            };
            let cells = cells(
                work_layer,
                *ch,
                w,
                h,
                x0 as usize..(x1 + 1) as usize,
                y0 as usize..(y1 + 1) as usize,
                scratch,
                applied,
            );
            let ys = y0 as usize..(y1 + 1) as usize;
            let bbox = raster.raster(cells, ys, serial.then_some(&mut *rng));
            if let Some(bbox) = bbox {
                if let Some(tip) = eff_cfg.media_tip.filter(|_| media.is_some()) {
                    *tip_wear = tip.contact(*tip_wear, dab.pressure);
                }
                Self::grow_dirty(dirty, dab_dirty, bbox.left, bbox.top);
                Self::grow_dirty(dirty, dab_dirty, bbox.right - 1, bbox.bottom - 1);
                *painted = true;
                changed = true;
            }
        }
        changed
    }

    /// The stroke-constant tip state, so a host that rasters dabs on the GPU
    /// derives the same profile the exact stroke does.
    pub fn tip_params(&self) -> TipParams {
        self.tip
    }

    pub fn erodible_wear(&self) -> Option<f32> {
        matches!(self.cfg.media_tip, Some(MediaTip::Erodible(_))).then_some(self.tip_wear)
    }

    pub fn set_sampled_tip(&mut self, tip: SampledTip) {
        self.sampled_tip = Some(tip);
    }

    /// The target layer's pixels in `doc` as a document-sized interleaved
    /// straight-RGBA8 buffer at the layer's document rect; zero outside it.
    /// Called before the first dab, `doc` still holds the pre-stroke pixels the
    /// stencil reads, so a GPU stroke seeded from this starts from the same
    /// source pixels the exact CPU stroke does.
    pub fn base_layer_rgba_doc(&self, doc: &Document) -> Vec<u8> {
        let (dw, dh) = (doc.width as usize, doc.height as usize);
        let mut out = vec![0u8; dw * dh * 4];
        let Some(layer) = layer_at(doc, &self.layer_path) else {
            return out;
        };
        let (lw, lh) = (
            self.rect.width().max(0) as usize,
            self.rect.height().max(0) as usize,
        );
        let [pr, pg, pb, pa] = read_planes(layer, self.ch);
        // A layer that spans the document exactly interleaves straight across,
        // with no per-pixel bounds or plane lookups.
        if self.rect.left == 0 && self.rect.top == 0 && lw == dw && lh == dh {
            if let (Some((r, g)), Some((b, a))) = (pr.zip(pg), pb.zip(pa)) {
                for (px, (((rv, gv), bv), av)) in out
                    .as_chunks_mut::<4>()
                    .0
                    .iter_mut()
                    .zip(r.iter().zip(g).zip(b).zip(a))
                {
                    *px = [*rv, *gv, *bv, *av];
                }
                return out;
            }
        }
        let at = |p: Option<&[u8]>, i: usize| p.and_then(|s| s.get(i)).copied().unwrap_or(0);
        for ly in 0..lh {
            let dy = self.rect.top + ly as i32;
            if dy < 0 || dy >= dh as i32 {
                continue;
            }
            for lx in 0..lw {
                let dx = self.rect.left + lx as i32;
                if dx < 0 || dx >= dw as i32 {
                    continue;
                }
                let i = ly * lw + lx;
                let o = (dy as usize * dw + dx as usize) * 4;
                out[o] = at(pr, i);
                out[o + 1] = at(pg, i);
                out[o + 2] = at(pb, i);
                out[o + 3] = at(pa, i);
            }
        }
        out
    }

    /// Whether the target layer's transparency lock would be violated by the
    /// GPU's source-over alpha. Such a layer stays on the exact CPU path.
    pub fn transparency_locked(&self) -> bool {
        self.locked
    }

    /// Whether the target layer stores an alpha plane; Clear on a layer without
    /// one is a no-op on both the CPU and GPU paths.
    pub fn has_alpha_plane(&self) -> bool {
        self.ch[3].is_some()
    }

    /// Write a GPU dab's region into the working document, clipped to the
    /// layer's own rect. `planes` holds four byte planes (R, G, B, A); plane `k`
    /// starts at `k * plane_stride` and pixel `(row, col)` sits at
    /// `row * doc_rect.width() + col`. Copies run a row at a time straight into
    /// the layer's channel planes, so the GPU only has to de-interleave.
    /// Returns whether any pixel was patched.
    pub fn patch_working_layer(
        &mut self,
        doc: &mut Document,
        doc_rect: PsdRect,
        plane_stride: usize,
        planes: &[u8],
    ) -> bool {
        let bw = doc_rect.width().max(0) as usize;
        let bh = doc_rect.height().max(0) as usize;
        if bw == 0 || bh == 0 || plane_stride < bw * bh {
            return false;
        }
        let (rl, rt) = (self.rect.left, self.rect.top);
        let (lw, lh) = (self.rect.width().max(0), self.rect.height().max(0));
        let left = (doc_rect.left - rl).max(0);
        let top = (doc_rect.top - rt).max(0);
        let right = (doc_rect.right - rl).min(lw);
        let bottom = (doc_rect.bottom - rt).min(lh);
        if right <= left || bottom <= top {
            return false;
        }
        // A plane's bytes are one contiguous run: its columns start `runner`
        // pixels into each region row, at the region row `top - (doc_rect.top - rt)`.
        let runner = (left - (doc_rect.left - rl)) as usize;
        let first_row = (top - (doc_rect.top - rt)) as usize;
        let run = (right - left) as usize;
        let ch = self.ch;
        let Some(layer) = layer_at_mut(doc, &self.layer_path).filter(|l| self.saved.fits(l, ch))
        else {
            return false;
        };
        self.saved.save(layer, ch, left, top, right - 1, bottom - 1);
        let (lwu, lhu) = (lw.max(0) as usize, lh.max(0) as usize);
        for (idx, c) in layer.channels_mut().iter_mut().enumerate() {
            if ch.contains(&Some(idx)) {
                c.data.tile(lwu, lhu);
            }
        }
        let mut current = vec![0u8; run];
        let mut changed: Option<PsdRect> = None;
        for (row, ly) in (top..bottom).enumerate() {
            let src = (first_row + row) * bw + runner;
            let mut row_changed = false;
            for (idx, c) in layer.channels_mut().iter_mut().enumerate() {
                let Some(k) = ch.iter().position(|&x| x == Some(idx)) else {
                    continue;
                };
                let Some(bytes) = planes.get(k * plane_stride + src..) else {
                    continue;
                };
                let (at, y) = (left as usize, ly as usize);
                if at + run > lwu || y >= lhu || c.data.len() != lwu * lhu {
                    continue;
                }
                if let Some(chunk) = bytes.get(..run) {
                    c.data
                        .read_rect_into(at..at + run, y..y + 1, lwu, &mut current);
                    if current[..] != chunk[..] {
                        c.data.write_rect_from(at..at + run, y..y + 1, lwu, chunk);
                        row_changed = true;
                    }
                }
            }
            if row_changed {
                let row_box = PsdRect {
                    top: ly,
                    left,
                    bottom: ly + 1,
                    right,
                };
                changed = Some(changed.map_or(row_box, |c| c.union(row_box)));
            }
        }
        let Some(rect) = changed else {
            return false;
        };
        Self::grow_dirty(&mut self.dirty, &mut self.dab_dirty, rect.left, rect.top);
        Self::grow_dirty(
            &mut self.dirty,
            &mut self.dab_dirty,
            rect.right - 1,
            rect.bottom - 1,
        );
        self.painted = true;
        true
    }

    /// Sample the composite as it was at press time, including where the
    /// active layer gains pixels during the stroke.
    pub fn set_mixer_canvas_source(
        &mut self,
        source: impl Fn(PsdRect) -> RgbaImage + Send + Sync + 'static,
    ) {
        if let Some(PerDab {
            engine: DabEngine::Mixer(mixer),
            ..
        }) = self.per_dab.as_mut()
        {
            mixer.canvas_source = Some(Box::new(source));
        }
    }

    /// Replace the Mixer load with a tip-local sampled image.
    pub fn set_mixer_sampled_load(&mut self, load: RgbaImage, solid: bool) {
        if let Some(PerDab {
            engine: DabEngine::Mixer(mixer),
            ..
        }) = self.per_dab.as_mut()
        {
            mixer.set_sampled_load(load, solid);
        }
    }

    /// The remaining tip-local Mixer load, if spatially varying.
    pub fn mixer_sampled_load(&self) -> Option<RgbaImage> {
        match &self.per_dab {
            Some(PerDab {
                engine: DabEngine::Mixer(mixer),
                ..
            }) => mixer.sampled_load(),
            _ => None,
        }
    }

    /// The paint on a Mixer Brush after the dabs so far; `None` for other kinds.
    pub fn mixer_reservoir(&self) -> Option<Rgba> {
        match &self.per_dab {
            Some(PerDab {
                engine: DabEngine::Mixer(mixer),
                ..
            }) => Some(mixer.reservoir()),
            _ => None,
        }
    }

    /// The document-space rectangle the dabs placed since the last call changed,
    /// then clears it. The next call reports only newer dabs, so the per-dab
    /// refresh cost stays dab-sized instead of growing with the stroke.
    pub fn take_dirty(&mut self) -> Option<PsdRect> {
        self.dab_dirty.take().map(|d| self.dirty_doc(d))
    }

    /// The document rectangle the stroke has changed so far, or `None`.
    pub fn dirty(&self) -> Option<PsdRect> {
        self.dirty.map(|d| self.dirty_doc(d))
    }

    /// End the stroke, leaving its paint in the document. Returns the document
    /// rectangle it changed, or `None` when no pixel changed.
    pub fn finish(self) -> Option<PsdRect> {
        if !self.painted {
            return None;
        }
        let local = self.dirty.expect("painted implies dirty");
        Some(self.dirty_doc(local))
    }

    /// The same stroke rastering every dab on one thread.
    #[cfg(test)]
    fn serialized(mut self) -> Self {
        self.serial = true;
        self
    }

    /// Save every tile up front, as a stroke that copied the whole layer would
    /// have: the oracle the lazily saving stroke is held to.
    #[cfg(test)]
    fn save_all(&mut self, doc: &Document) {
        if let Some(layer) = layer_at(doc, &self.layer_path) {
            let (w, h) = (self.saved.width, self.saved.height);
            self.saved.save(layer, self.ch, 0, 0, w - 1, h - 1);
        }
    }

    /// The document tiles the stroke's undo copy holds, and their bytes.
    #[cfg(test)]
    fn saved_tiles(&self) -> (Vec<(i32, i32)>, usize) {
        (self.saved.saved_tiles(), self.saved.held_bytes())
    }

    /// Abandon the stroke, writing every pixel it changed in `doc` back to its
    /// pre-stroke value and shrinking a layer that grew back to its start rect.
    pub fn cancel(self, doc: &mut Document) {
        if let Some(layer) =
            layer_at_mut(doc, &self.layer_path).filter(|l| self.saved.fits(l, self.ch))
        {
            self.saved.restore(layer, self.ch);
            pictura_core::layer_bounds::shrink_layer_to(layer, self.original_rect);
        }
    }

    fn dirty_doc(&self, local: PsdRect) -> PsdRect {
        PsdRect {
            top: self.rect.top + local.top,
            left: self.rect.left + local.left,
            bottom: self.rect.top + local.bottom,
            right: self.rect.left + local.right,
        }
    }

    fn grow_dirty(dirty: &mut Option<PsdRect>, dab_dirty: &mut Option<PsdRect>, lx: i32, ly: i32) {
        let grow = |d: Option<PsdRect>| {
            Some(match d {
                None => PsdRect {
                    top: ly,
                    left: lx,
                    bottom: ly + 1,
                    right: lx + 1,
                },
                Some(d) => PsdRect {
                    top: d.top.min(ly),
                    left: d.left.min(lx),
                    bottom: d.bottom.max(ly + 1),
                    right: d.right.max(lx + 1),
                },
            })
        };
        *dirty = grow(*dirty);
        *dab_dirty = grow(*dab_dirty);
    }

    fn pixel_rgb_matches(&self, doc: &Document, lx: f32, ly: f32, color: Rgba) -> bool {
        let (w, h) = (self.rect.width(), self.rect.height());
        let px = lx.floor() as i32;
        let py = ly.floor() as i32;
        if px < 0 || py < 0 || px >= w || py >= h {
            return false;
        }
        let i = py as usize * w as usize + px as usize;
        let Some(layer) = layer_at(doc, &self.layer_path) else {
            return false;
        };
        let (r, g, b, _) = read_pixel(layer, i);
        r == color.r && g == color.g && b == color.b
    }

    fn next_f32(rng: &mut u64) -> f32 {
        *rng = rng.wrapping_add(0x9E37_79B9_7F4A_7C15);
        let mut z = *rng;
        z = (z ^ (z >> 30)).wrapping_mul(0xBF58_476D_1CE4_E5B9);
        z = (z ^ (z >> 27)).wrapping_mul(0x94D0_49BB_1331_11EB);
        z ^= z >> 31;
        (z >> 40) as f32 / 16_777_216.0
    }
}

/// The farthest a dab reaches from its centre: a bristle tip's tracks reach
/// beyond the nominal diameter.
fn dab_reach(cfg: &StrokeConfig) -> f32 {
    match cfg.bristle {
        Some(tip) => tip.leaned_reach(cfg.diameter as f32, cfg.bristle_lean),
        None => cfg.diameter as f32 * 0.5,
    }
}

/// Feed a whole sample list into a destructive stroke and commit on success.
pub fn paint_stroke(
    doc: &mut Document,
    path: &str,
    cfg: &StrokeConfig,
    samples: &[StrokeSample],
) -> Option<PsdRect> {
    let mut stroke = Stroke::begin_at(doc, path, *cfg).ok()?;
    for &s in samples {
        stroke.sample(doc, s);
    }
    stroke.finish()
}

/// Positions of the R, G, B and alpha planes in a layer's channel list, or
/// `None` where the layer has no such plane.
type PlaneIndex = [Option<usize>; 4];

/// The plane positions for `layer`; a stroke resolves them once instead of
/// re-scanning `channels` for every changed pixel.
fn plane_index(layer: &Layer) -> PlaneIndex {
    let at = |id| layer.channels().iter().position(|c| c.id == id);
    [at(0), at(1), at(2), at(-1)]
}

/// A layer without an alpha channel (a Background) is opaque.
fn read_idx(layer: &Layer, ch: PlaneIndex, i: usize) -> (u8, u8, u8, u8) {
    let g = |k: Option<usize>, missing: u8| {
        k.and_then(|k| layer.channels().get(k))
            .and_then(|c| c.data.get(i))
            .copied()
            .unwrap_or(missing)
    };
    (g(ch[0], 0), g(ch[1], 0), g(ch[2], 0), g(ch[3], 255))
}

fn read_pixel(layer: &Layer, i: usize) -> (u8, u8, u8, u8) {
    read_idx(layer, plane_index(layer), i)
}

/// The four planes of `layer` at the stroke's resolved positions, borrowed for
/// the life of a sample.
fn read_planes(layer: &Layer, ch: PlaneIndex) -> [Option<&[u8]>; 4] {
    let at = |k: Option<usize>| {
        k.and_then(|k| layer.channels().get(k))
            .map(|c| c.data.as_slice())
    };
    [at(ch[0]), at(ch[1]), at(ch[2]), at(ch[3])]
}

#[cfg(test)]
fn channel_data(layer: &Layer, id: i16) -> Option<&[u8]> {
    layer
        .channels()
        .iter()
        .find(|c| c.id == id)
        .map(|c| c.data.as_slice())
}

#[cfg(test)]
fn channel_data_mut(layer: &mut Layer, id: i16) -> Option<&mut [u8]> {
    layer
        .channels_mut()
        .iter_mut()
        .find(|c| c.id == id)
        .map(|c| c.data.as_mut_slice())
}

pub(crate) fn layer_at<'a>(doc: &'a Document, path: &[usize]) -> Option<&'a Layer> {
    let mut node = doc.layers.get(*path.first()?)?;
    for &idx in &path[1..] {
        node = node.children().get(idx)?;
    }
    Some(node)
}

pub(crate) fn layer_at_mut<'a>(doc: &'a mut Document, path: &[usize]) -> Option<&'a mut Layer> {
    let mut node = doc.layers.get_mut(*path.first()?)?;
    for &idx in &path[1..] {
        node = node.children_mut().expect("group").get_mut(idx)?;
    }
    Some(node)
}

/// Resolve a panel path (`"0"`, `"0/1"`) to layer indices; `None` when malformed.
pub(crate) fn parse_layer_path(path: &str) -> Option<Vec<usize>> {
    path.split('/')
        .map(|part| part.parse::<usize>().ok())
        .collect()
}

mod blend;
mod dynamics;
mod per_dab;
mod smoothing;
mod stencil;
use dynamics::PlacedDab;
pub use stencil::Coverage;
use stencil::Stencil;
#[cfg(test)]
mod clip_tests;
mod grow;
#[cfg(test)]
mod hold_tests;
mod raster;
mod saved;
#[cfg(test)]
mod texture_tests;
use saved::Saved;
mod surface;
#[cfg(test)]
mod tests;

pub(crate) use blend::blend_pixel;
#[cfg(test)]
pub(crate) use surface::layer_rgba_serial;
pub(crate) use surface::{layer_planes, layer_rgba};
