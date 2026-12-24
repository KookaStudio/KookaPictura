//! The healing gesture: accumulate a brush-stroke coverage mask over a layer,
//! then solve the complete repair on release. The mask is what [`heal_region`] and
//! [`clone_region`] take, so a spot click and a dragged repair share one path.
//!
//! [`heal_region`]: super::heal_region
//! [`clone_region`]: super::clone_region

use super::layer::{heal_layer_channels, HealError};
use super::{
    clamped_shift, clone_region, clone_region_from, clone_region_sampled, clone_region_transformed,
    heal_region, proximity, HealMode, RgbaImage, Transfer, BORDER,
};
use crate::spacing::{DabPlacer, SpacingMode};
use crate::stamp::{SourceTransform, StampSource};
use crate::stroke::{layer_at, layer_at_mut, parse_layer_path};
use crate::tip::tip_coverage;
use crate::{StrokeConfig, StrokeOutcome};
use pictura_core::{layer_pixel_locked, Document, PsdRect};
use std::sync::Arc;

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum HealBlendMode {
    #[default]
    Normal,
    Replace,
    Multiply,
    Screen,
    Darken,
    Lighten,
    Color,
    Luminosity,
}

impl HealBlendMode {
    pub fn from_i32(value: i32) -> Option<Self> {
        [
            Self::Normal,
            Self::Replace,
            Self::Multiply,
            Self::Screen,
            Self::Darken,
            Self::Lighten,
            Self::Color,
            Self::Luminosity,
        ]
        .get(usize::try_from(value).ok()?)
        .copied()
    }
}

struct Repair {
    mode: HealMode,
    source: Option<(i32, i32)>,
    transfer: Transfer,
    transform: Option<((f32, f32), SourceTransform)>,
    sweeps: usize,
}

/// A live healing gesture over one pixel layer.
pub struct HealStroke {
    coverage: Vec<f32>,
    selection: Option<pictura_core::Coverage>,
    blend_mode: HealBlendMode,
    diffusion: u8,
    source_surface: Option<Arc<RgbaImage>>,
    source_repeats: bool,
    rect: PsdRect,
    canvas: PsdRect,
    path: String,
    cfg: StrokeConfig,
    placer: DabPlacer,
    dirty: Option<PsdRect>,
    pending_preview: Option<PsdRect>,
    painted: bool,
}

impl HealStroke {
    /// Start a gesture on the pixel layer at `path` (a panel path such as
    /// `"0"`). The layer must be a painted pixel layer.
    pub fn begin(
        doc: &Document,
        path: &str,
        diameter: u32,
        hardness: u8,
    ) -> Result<Self, HealError> {
        let indices = parse_layer_path(path).ok_or(HealError::NoRasterLayer)?;
        let target = layer_at(doc, &indices).ok_or(HealError::NoRasterLayer)?;
        let mode = doc.document_color_mode();
        if doc.document_bit_depth() != pictura_core::BitDepth::Eight
            || !matches!(
                mode,
                pictura_core::ColorMode::Rgb
                    | pictura_core::ColorMode::Grayscale
                    | pictura_core::ColorMode::Cmyk
                    | pictura_core::ColorMode::Lab
                    | pictura_core::ColorMode::Multichannel
            )
            || mode != doc.mode
            || (!matches!(
                mode,
                pictura_core::ColorMode::Rgb | pictura_core::ColorMode::Grayscale
            ) && target.source_channels.is_some())
        {
            return Err(HealError::UnsupportedFormat);
        }
        if target.is_group() || target.has_adjustment_content() {
            return Err(HealError::NoRasterLayer);
        }
        if layer_pixel_locked(target) {
            return Err(HealError::Locked);
        }
        let rect = target.rect;
        let len = (rect.width().max(0) * rect.height().max(0)) as usize;
        let cfg = StrokeConfig {
            diameter,
            hardness,
            ..StrokeConfig::default()
        }
        .sanitized();
        Ok(HealStroke {
            coverage: vec![0.0; len],
            selection: None,
            blend_mode: HealBlendMode::Normal,
            diffusion: 0,
            source_surface: None,
            source_repeats: false,
            rect,
            canvas: PsdRect {
                left: 0,
                top: 0,
                right: doc.width as i32,
                bottom: doc.height as i32,
            },
            path: path.to_string(),
            placer: DabPlacer::new(SpacingMode::Fixed(25), cfg.diameter as f32),
            cfg,
            dirty: None,
            pending_preview: None,
            painted: false,
        })
    }

    pub fn set_selection(&mut self, selection: pictura_core::Coverage) {
        self.selection = Some(selection);
    }

    pub fn set_source_surface(&mut self, source: RgbaImage) {
        self.source_surface = Some(Arc::new(source));
    }

    pub fn set_pattern_surface(&mut self, source: RgbaImage) {
        self.set_source_surface(source);
        self.source_repeats = true;
    }

    pub fn set_blend_mode(&mut self, mode: HealBlendMode) {
        self.blend_mode = mode;
    }

    pub fn configure_tip(&mut self, spacing: u16, angle: i32, roundness: u8, diffusion: u8) {
        self.cfg.angle_deg = angle.clamp(-180, 180);
        self.cfg.roundness = roundness.min(100);
        self.cfg.spacing = SpacingMode::Fixed(spacing.clamp(1, 1000));
        self.placer = DabPlacer::new(self.cfg.spacing, self.cfg.diameter as f32);
        self.diffusion = diffusion.min(7);
    }

    pub fn layer_rect(&self) -> PsdRect {
        self.rect
    }

    pub fn is_painted(&self) -> bool {
        self.painted
    }

    /// Add a dab at document-space `(x, y)`. Returns the document rectangle the
    /// mask grew by (for a preview), or `None` when nothing changed.
    pub fn dab(&mut self, x: f32, y: f32) -> Option<PsdRect> {
        self.dab_scaled(x, y, 1.0)
    }

    pub fn dab_scaled(&mut self, x: f32, y: f32, scale: f32) -> Option<PsdRect> {
        let diameter = (self.cfg.diameter as f32 * scale.clamp(0.0, 1.0))
            .round()
            .max(1.0) as u32;
        let cfg = StrokeConfig {
            diameter,
            ..self.cfg
        };
        let reach = self.cfg.diameter as f32 * 0.5 + 12.0;
        let wanted = PsdRect {
            left: (x - reach).floor() as i32,
            top: (y - reach).floor() as i32,
            right: (x + reach).ceil() as i32,
            bottom: (y + reach).ceil() as i32,
        }
        .intersect(self.canvas);
        if let Some(wanted) = wanted {
            let expanded = if self.rect.is_empty() {
                wanted
            } else {
                self.rect.union(wanted)
            };
            if expanded != self.rect {
                let old = self.rect;
                let old_w = old.width().max(0) as usize;
                let old_h = old.height().max(0) as usize;
                let new_w = expanded.width().max(0) as usize;
                let new_h = expanded.height().max(0) as usize;
                let dx = if old.is_empty() {
                    0
                } else {
                    (old.left - expanded.left) as usize
                };
                let dy = if old.is_empty() {
                    0
                } else {
                    (old.top - expanded.top) as usize
                };
                let mut coverage = vec![0.0; new_w * new_h];
                for row in 0..old_h {
                    coverage[(row + dy) * new_w + dx..(row + dy) * new_w + dx + old_w]
                        .copy_from_slice(&self.coverage[row * old_w..(row + 1) * old_w]);
                }
                self.coverage = coverage;
                self.dirty = self.dirty.map(|r| PsdRect {
                    left: r.left + dx as i32,
                    right: r.right + dx as i32,
                    top: r.top + dy as i32,
                    bottom: r.bottom + dy as i32,
                });
                self.placer.shift(dx as f32, dy as f32);
                self.rect = expanded;
            }
        }
        let w = self.rect.width();
        let h = self.rect.height();
        if w <= 0 || h <= 0 {
            return None;
        }
        let (wu, _hu) = (w as usize, h as usize);
        let lx = x - self.rect.left as f32;
        let ly = y - self.rect.top as f32;
        let mut dabs = Vec::new();
        self.placer.feed(lx, ly, &mut dabs);
        if dabs.is_empty() {
            return None;
        }
        let radius = cfg.diameter as f32 * 0.5;
        let mut changed: Option<PsdRect> = None;
        for (cx, cy) in dabs {
            let x0 = ((cx - radius).floor() as i32).max(0);
            let x1 = ((cx + radius).ceil() as i32).min(w - 1);
            let y0 = ((cy - radius).floor() as i32).max(0);
            let y1 = ((cy + radius).ceil() as i32).min(h - 1);
            for py in y0..=y1 {
                for px in x0..=x1 {
                    let tip = tip_coverage(&cfg, (px as f32 + 0.5) - cx, (py as f32 + 0.5) - cy)
                        * self.selection.as_ref().map_or(1.0, |selection| {
                            f32::from(selection.sample(px + self.rect.left, py + self.rect.top))
                                / 255.0
                        });
                    if tip <= 0.0 {
                        continue;
                    }
                    let i = py as usize * wu + px as usize;
                    // Peaks like the paint engine: overlapping dabs do not push
                    // a pixel past its tip coverage.
                    self.coverage[i] = self.coverage[i].max(tip);
                    let r = PsdRect {
                        top: py,
                        left: px,
                        bottom: py + 1,
                        right: px + 1,
                    };
                    changed = union(changed, Some(r));
                    self.painted = true;
                }
            }
        }
        self.dirty = union(self.dirty, changed);
        let changed = changed.map(|r| offset(r, self.rect));
        self.pending_preview = union(self.pending_preview, changed);
        changed
    }

    /// Run the heal against `doc` on release. `source` is the clone offset for
    /// the Healing Brush (`None` for Spot Healing, which infers its source from
    /// the surroundings). Returns what changed, or `None` when the mask was
    /// empty.
    pub fn commit(
        self,
        doc: &mut Document,
        mode: HealMode,
        source: Option<(i32, i32)>,
        transfer: Transfer,
    ) -> Result<Option<StrokeOutcome>, HealError> {
        self.commit_transformed(doc, mode, source, transfer, None)
    }

    pub fn commit_transformed(
        self,
        doc: &mut Document,
        mode: HealMode,
        source: Option<(i32, i32)>,
        transfer: Transfer,
        transform: Option<((f32, f32), SourceTransform)>,
    ) -> Result<Option<StrokeOutcome>, HealError> {
        let outcome = self.finish(doc, mode, source, transfer, transform)?;
        if let Some(result) = &outcome {
            *doc = result.document.clone();
        }
        Ok(outcome)
    }

    /// Return the repaired document for an owner that installs the result itself.
    pub fn finish(
        self,
        doc: &Document,
        mode: HealMode,
        source: Option<(i32, i32)>,
        transfer: Transfer,
        transform: Option<((f32, f32), SourceTransform)>,
    ) -> Result<Option<StrokeOutcome>, HealError> {
        let Some(dirty) = self.dirty else {
            return Ok(None);
        };
        let request = Repair {
            mode,
            source,
            transfer,
            transform,
            sweeps: super::RELAX_SWEEPS,
        };
        self.solve(doc, offset(dirty, self.rect), request)
    }

    /// Build a temporary repair over the newest dabs without touching history or the source.
    pub fn preview(
        &mut self,
        doc: &Document,
        source: (i32, i32),
        anchor: (f32, f32),
        transform: SourceTransform,
        point: (i32, i32),
    ) -> Option<StrokeOutcome> {
        let changed = self.pending_preview.take()?;
        let dirty = offset(self.dirty?, self.rect);
        // Keep the per-event solve local even for a long stroke or a large pointer jump.
        let focus = PsdRect {
            left: point.0 - 72,
            top: point.1 - 72,
            right: point.0 + 72,
            bottom: point.1 + 72,
        };
        let area = changed.grow(8).intersect(dirty)?.intersect(focus)?;
        let request = Repair {
            mode: HealMode::default(),
            source: Some(source),
            transfer: Transfer::Full,
            transform: Some((anchor, transform)),
            sweeps: 12,
        };
        self.solve(doc, area, request).ok().flatten()
    }

    fn solve(
        &self,
        doc: &Document,
        region: PsdRect,
        request: Repair,
    ) -> Result<Option<StrokeOutcome>, HealError> {
        let Repair {
            mode,
            source,
            transfer,
            transform,
            sweeps,
        } = request;
        let dirty = PsdRect {
            left: region.left - self.rect.left,
            top: region.top - self.rect.top,
            right: region.right - self.rect.left,
            bottom: region.bottom - self.rect.top,
        };
        let coverage = slice(&self.coverage, self.rect, dirty);
        let mut donor = None;
        let window = match source {
            Some(_) if self.source_surface.is_some() && self.selection.is_none() => {
                region.grow(BORDER)
            }
            Some((dx, dy)) => {
                let source = if let Some((anchor, t)) = transform {
                    let mut left = i32::MAX;
                    let mut top = i32::MAX;
                    let mut right = i32::MIN;
                    let mut bottom = i32::MIN;
                    let (sin, cos) = t.angle_deg.to_radians().sin_cos();
                    let work = region.grow(BORDER + 2);
                    for x in [work.left, work.right] {
                        for y in [work.top, work.bottom] {
                            let px = x as f32 - anchor.0;
                            let py = y as f32 - anchor.1;
                            let sx = anchor.0 + dx as f32 + (px * cos - py * sin) / t.scale_x;
                            let sy = anchor.1 + dy as f32 + (px * sin + py * cos) / t.scale_y;
                            left = left.min(sx.floor() as i32 - 2);
                            top = top.min(sy.floor() as i32 - 2);
                            right = right.max(sx.ceil() as i32 + 2);
                            bottom = bottom.max(sy.ceil() as i32 + 2);
                        }
                    }
                    PsdRect {
                        left,
                        top,
                        right,
                        bottom,
                    }
                    .intersect(self.rect)
                    .unwrap_or(region)
                } else {
                    clamped_shift(region, dx, dy, self.rect)
                };
                // Keep the solver boundary local. Only the donor reads need the offset.
                if doc.mode == pictura_core::ColorMode::Rgb
                    && self.selection.is_none()
                    && transform.is_some()
                    && (dx, dy) != (0, 0)
                {
                    donor = Some(source);
                    region.grow(BORDER)
                } else {
                    region.union(source).grow(BORDER)
                }
            }
            None => match mode {
                HealMode::ProximityMatch => proximity::search_window(region),
                HealMode::CreateTexture => region.grow(proximity::MAX_MARGIN + BORDER),
                HealMode::ContentAware => region.grow(BORDER),
            },
        };
        let path = self.path.as_str();
        let indices = parse_layer_path(path).ok_or(HealError::NoRasterLayer)?;
        let mut staged = doc.clone();
        let target = layer_at_mut(&mut staged, &indices).ok_or(HealError::NoRasterLayer)?;
        if let Some(grow_to) = healing_growth_rect(target.rect, region, self.canvas) {
            pictura_core::layer_bounds::grow_layer_to(target, grow_to, "a healing stroke")
                .map_err(|_| HealError::NoRasterLayer)?;
        }
        let actual_window = window.intersect(target.rect).unwrap_or(target.rect);
        let blend_mode = self.blend_mode;
        let diffusion = self.diffusion;
        let separate = if let (Some(rect), Some((dx, dy)), Some((anchor, t))) = (
            donor.and_then(|r| r.intersect(target.rect)),
            source,
            transform,
        ) {
            let (rgb, alpha) = super::layer::rgb_planes(target)?;
            let pixels = super::layer::read_window(target, rect, rgb, alpha);
            Some(StampSource::transformed(
                pixels,
                (
                    dx + actual_window.left - rect.left,
                    dy + actual_window.top - rect.top,
                ),
                (
                    anchor.0 - actual_window.left as f32,
                    anchor.1 - actual_window.top as f32,
                ),
                t,
            ))
        } else {
            None
        };
        let source_surface = self.source_surface.as_ref();
        let source_repeats = self.source_repeats;
        let selection = self.selection.as_ref();
        let changed = heal_layer_channels(
            &mut staged,
            path,
            region,
            &coverage,
            Some(window),
            move |img, local, cov| {
                if let (Some(sample), HealBlendMode::Normal) = (&separate, blend_mode) {
                    let repaired = clone_region_sampled(img, sample, local, cov, transfer, sweeps)?;
                    if diffusion > 1 {
                        diffuse_repair(img, local, cov, diffusion);
                    }
                    return Some(repaired);
                }
                let original = img.clone();
                if let Some(selection) = selection {
                    if !extend_selection_boundary(img, selection, actual_window) {
                        return None;
                    }
                }
                let replace_coverage;
                let solve_cov = if blend_mode != HealBlendMode::Normal {
                    replace_coverage = cov
                        .iter()
                        .map(|&weight| if weight > 0.0 { 1.0 } else { 0.0 })
                        .collect::<Vec<_>>();
                    replace_coverage.as_slice()
                } else {
                    cov
                };
                let changed = match (source, source_surface, separate.as_ref()) {
                    (_, _, Some(sample)) => {
                        clone_region_sampled(img, sample, local, solve_cov, transfer, sweeps)
                    }
                    (Some((dx, dy)), Some(surface), None) => {
                        let mut working = img.clone();
                        if !source_repeats {
                            for y in 0..working.height {
                                for x in 0..working.width {
                                    let sx = x + actual_window.left;
                                    let sy = y + actual_window.top;
                                    if working.get(x, y)[3] == 0
                                        && sx >= 0
                                        && sy >= 0
                                        && sx < surface.width
                                        && sy < surface.height
                                    {
                                        working.set(x, y, surface.get(sx, sy));
                                    }
                                }
                            }
                        }
                        let before = working.clone();
                        let offset = (dx + actual_window.left, dy + actual_window.top);
                        let changed = match transform {
                            Some((anchor, t)) if !source_repeats && !t.is_identity() => {
                                let anchor = (
                                    anchor.0 - actual_window.left as f32,
                                    anchor.1 - actual_window.top as f32,
                                );
                                let source = StampSource::transformed(
                                    Arc::clone(surface),
                                    offset,
                                    anchor,
                                    t,
                                );
                                clone_region_sampled(
                                    &mut working,
                                    &source,
                                    local,
                                    solve_cov,
                                    transfer,
                                    sweeps,
                                )
                            }
                            _ => clone_region_from(
                                &mut working,
                                surface,
                                local,
                                solve_cov,
                                offset,
                                transfer,
                                source_repeats,
                            ),
                        };
                        if let Some(rect) = changed {
                            for y in rect.top..rect.bottom {
                                for x in rect.left..rect.right {
                                    let pixel = working.get(x, y);
                                    if pixel != before.get(x, y) {
                                        img.set(x, y, pixel);
                                    }
                                    copy_transparent_sample(
                                        img,
                                        &original,
                                        pixel,
                                        local,
                                        cov,
                                        (x, y),
                                        blend_mode == HealBlendMode::Normal,
                                    );
                                }
                            }
                        }
                        changed
                    }
                    (Some(offset), None, None) => match transform {
                        Some((anchor, t)) if offset != (0, 0) || !t.is_identity() => {
                            clone_region_transformed(
                                img,
                                local,
                                solve_cov,
                                offset,
                                (
                                    anchor.0 - actual_window.left as f32,
                                    anchor.1 - actual_window.top as f32,
                                ),
                                t,
                                transfer,
                            )
                        }
                        _ if selection.is_some() => clone_region_from(
                            img, &original, local, solve_cov, offset, transfer, false,
                        ),
                        _ => clone_region(img, local, solve_cov, offset, transfer),
                    },
                    (None, Some(surface), None) => {
                        let mut composite = img.clone();
                        for y in 0..composite.height {
                            for x in 0..composite.width {
                                let sx = x + actual_window.left;
                                let sy = y + actual_window.top;
                                if sx >= 0 && sy >= 0 && sx < surface.width && sy < surface.height {
                                    composite.set(x, y, surface.get(sx, sy));
                                }
                            }
                        }
                        if let Some(selection) = selection {
                            if !extend_selection_boundary(&mut composite, selection, actual_window)
                            {
                                return None;
                            }
                        }
                        let before = composite.clone();
                        let changed = if blend_mode == HealBlendMode::Normal {
                            heal_region(&mut composite, local, solve_cov, mode)
                        } else {
                            super::heal_region_with_write_strength(
                                &mut composite,
                                local,
                                solve_cov,
                                mode,
                                super::Adaptation::Medium,
                                true,
                            )
                        };
                        if let Some(rect) = changed {
                            for y in rect.top..rect.bottom {
                                for x in rect.left..rect.right {
                                    let pixel = composite.get(x, y);
                                    if pixel != before.get(x, y) {
                                        img.set(x, y, pixel);
                                    }
                                    copy_transparent_sample(
                                        img,
                                        &original,
                                        pixel,
                                        local,
                                        cov,
                                        (x, y),
                                        blend_mode == HealBlendMode::Normal,
                                    );
                                }
                            }
                        }
                        changed
                    }
                    (None, None, None) => {
                        if blend_mode == HealBlendMode::Normal {
                            heal_region(img, local, solve_cov, mode)
                        } else {
                            super::heal_region_with_write_strength(
                                img,
                                local,
                                solve_cov,
                                mode,
                                super::Adaptation::Medium,
                                true,
                            )
                        }
                    }
                };
                if let Some(dirty) = changed {
                    if diffusion > 1 {
                        diffuse_repair(img, local, cov, diffusion);
                    }
                    if blend_mode != HealBlendMode::Normal {
                        blend_result(
                            img,
                            &original,
                            local,
                            cov,
                            dirty,
                            blend_mode,
                            source.is_none().then_some((mode, solve_cov)),
                        );
                    }
                    if let Some(selection) = selection {
                        for y in dirty.top..dirty.bottom {
                            for x in dirty.left..dirty.right {
                                if selection.sample(x + actual_window.left, y + actual_window.top)
                                    == 0
                                {
                                    img.set(x, y, original.get(x, y));
                                }
                            }
                        }
                    }
                }
                changed
            },
        )?;
        Ok(changed.map(|dirty| StrokeOutcome {
            document: staged,
            dirty,
        }))
    }
}

// Smooth the repair within its brush coverage, preserving its alpha.
fn diffuse_repair(image: &mut RgbaImage, region: PsdRect, coverage: &[f32], diffusion: u8) {
    let source = &*image;
    let pixels: Vec<_> = (region.top..region.bottom)
        .flat_map(|y| (region.left..region.right).map(move |x| source.get(x, y)))
        .collect();
    let width = region.width() as usize;
    let height = region.height() as usize;
    let strength = f32::from(diffusion - 1) / 6.0;
    for y in 0..height {
        for x in 0..width {
            let at = y * width + x;
            if coverage[at] <= 0.0 {
                continue;
            }
            let mut weight = 0.0;
            let mut average = [0.0; 3];
            for dy in y.saturating_sub(1)..=(y + 1).min(height - 1) {
                for dx in x.saturating_sub(1)..=(x + 1).min(width - 1) {
                    let nearby = dy * width + dx;
                    let pixel = pixels[nearby];
                    let sample_weight = coverage[nearby] * f32::from(pixel[3]);
                    for (sum, component) in average.iter_mut().zip(pixel) {
                        *sum += f32::from(component) * sample_weight;
                    }
                    weight += sample_weight;
                }
            }
            if weight > 0.0 {
                let mut pixel = pixels[at];
                let mix = strength * coverage[at];
                for i in 0..3 {
                    let original = f32::from(pixel[i]);
                    pixel[i] = (original + mix * (average[i] / weight - original)).round() as u8;
                }
                image.set(region.left + x as i32, region.top + y as i32, pixel);
            }
        }
    }
}

pub(super) fn healing_growth_rect(
    layer: PsdRect,
    region: PsdRect,
    canvas: PsdRect,
) -> Option<PsdRect> {
    let requested = region
        .grow(BORDER + proximity::MAX_MARGIN)
        .intersect(canvas)?;
    Some(if layer.is_empty() {
        requested
    } else {
        layer.union(requested)
    })
}

fn slice(coverage: &[f32], layer: PsdRect, dirty: PsdRect) -> Vec<f32> {
    let lw = layer.width().max(0) as usize;
    (dirty.top..dirty.bottom)
        .flat_map(|y| (dirty.left..dirty.right).map(move |x| (x, y)))
        .map(|(x, y)| coverage[y as usize * lw + x as usize])
        .collect()
}

fn union(a: Option<PsdRect>, b: Option<PsdRect>) -> Option<PsdRect> {
    match (a, b) {
        (None, None) => None,
        (Some(r), None) | (None, Some(r)) => Some(r),
        (Some(a), Some(b)) => Some(a.union(b)),
    }
}

fn offset(r: PsdRect, by: PsdRect) -> PsdRect {
    PsdRect {
        top: r.top + by.top,
        left: r.left + by.left,
        bottom: r.bottom + by.top,
        right: r.right + by.left,
    }
}

fn copy_transparent_sample(
    image: &mut RgbaImage,
    original: &RgbaImage,
    pixel: [u8; 4],
    region: PsdRect,
    coverage: &[f32],
    position: (i32, i32),
    apply_coverage: bool,
) {
    let (x, y) = position;
    if original.get(x, y)[3] != 0
        || x < region.left
        || x >= region.right
        || y < region.top
        || y >= region.bottom
    {
        return;
    }
    let i = ((y - region.top) * region.width() + x - region.left) as usize;
    let Some(&weight) = coverage.get(i) else {
        return;
    };
    if weight <= 0.0 {
        return;
    }
    let mut pixel = pixel;
    if apply_coverage {
        pixel[3] = (f32::from(pixel[3]) * weight).round() as u8;
    }
    image.set(x, y, pixel);
}

pub(super) fn blend_result(
    image: &mut super::RgbaImage,
    original: &super::RgbaImage,
    region: PsdRect,
    coverage: &[f32],
    dirty: PsdRect,
    mode: HealBlendMode,
    spot: Option<(HealMode, &[f32])>,
) {
    use pictura_core::BlendMode;
    let blend = match mode {
        HealBlendMode::Normal | HealBlendMode::Replace => BlendMode::Normal,
        HealBlendMode::Multiply => BlendMode::Multiply,
        HealBlendMode::Screen => BlendMode::Screen,
        HealBlendMode::Darken => BlendMode::Darken,
        HealBlendMode::Lighten => BlendMode::Lighten,
        HealBlendMode::Color => BlendMode::Color,
        HealBlendMode::Luminosity => BlendMode::Luminosity,
    };
    let width = region.width().max(0) as usize;
    let margin_work = spot.and_then(|(kind, _)| {
        let margin = match kind {
            HealMode::ContentAware => 0,
            HealMode::ProximityMatch | HealMode::CreateTexture => {
                proximity::margin(region, coverage)
            }
        };
        super::Work::new(image.rect(), region, coverage, margin)
    });
    for y in dirty.top..dirty.bottom {
        for x in dirty.left..dirty.right {
            let inside =
                x >= region.left && x < region.right && y >= region.top && y < region.bottom;
            let weight = if let Some(work) = margin_work.as_ref() {
                if x < work.rect.left
                    || x >= work.rect.right
                    || y < work.rect.top
                    || y >= work.rect.bottom
                {
                    0.0
                } else {
                    work.weight
                        [(y - work.rect.top) as usize * work.w + (x - work.rect.left) as usize]
                }
            } else if inside {
                let i = (y - region.top) as usize * width + (x - region.left) as usize;
                coverage.get(i).copied().unwrap_or(0.0)
            } else {
                0.0
            };
            if weight <= 0.0 {
                image.set(x, y, original.get(x, y));
                continue;
            }
            let base = original.get(x, y);
            let healed = image.get(x, y);
            let mut result = healed;
            if mode == HealBlendMode::Replace {
                for c in 0..4 {
                    result[c] = (f32::from(base[c]) * (1.0 - weight)
                        + f32::from(healed[c]) * weight)
                        .round() as u8;
                }
            } else if base[3] == 0 {
                result[3] = (f32::from(healed[3]) * weight).round() as u8;
            } else {
                let base_rgb = [base[0], base[1], base[2]].map(|v| f32::from(v) / 255.0);
                let heal_rgb = [healed[0], healed[1], healed[2]].map(|v| f32::from(v) / 255.0);
                let mixed = pictura_core::blend::blend(blend, base_rgb, heal_rgb);
                for c in 0..3 {
                    result[c] = (255.0 * (base_rgb[c] + weight * (mixed[c] - base_rgb[c])))
                        .round()
                        .clamp(0.0, 255.0) as u8;
                }
            }
            image.set(x, y, result);
        }
    }
}

// Extend the nearest selected pixel across a selection edge before the solve.
// ponytail: Manhattan nearest-neighbour extension approximates Neumann boundaries.
fn extend_selection_boundary(
    image: &mut RgbaImage,
    selection: &pictura_core::Coverage,
    origin: PsdRect,
) -> bool {
    use std::collections::VecDeque;
    let (width, height) = (image.width as usize, image.height as usize);
    let mut distance = vec![usize::MAX; width * height];
    let mut queue = VecDeque::new();
    for y in 0..height {
        for x in 0..width {
            let index = y * width + x;
            if selection.sample(x as i32 + origin.left, y as i32 + origin.top) > 0 {
                distance[index] = index;
                queue.push_back(index);
            }
        }
    }
    if queue.is_empty() {
        return false;
    }
    while let Some(index) = queue.pop_front() {
        let (x, y) = (index % width, index / width);
        for next in [
            x.checked_sub(1).map(|nx| y * width + nx),
            (x + 1 < width).then_some(y * width + x + 1),
            y.checked_sub(1).map(|ny| ny * width + x),
            (y + 1 < height).then_some((y + 1) * width + x),
        ]
        .into_iter()
        .flatten()
        {
            if distance[next] == usize::MAX {
                distance[next] = distance[index];
                queue.push_back(next);
            }
        }
    }
    let original = image.data.clone();
    for (index, &source) in distance.iter().enumerate() {
        image.data[index] = original[source];
    }
    true
}
