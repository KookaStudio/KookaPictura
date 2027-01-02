//! Native focus and smudge. A float colour is scene-referred, so the usual
//! display conversion to a unit sample would lose both shadows and highlights.

use super::*;
use crate::fill_native::{native_plan, NativePlan};
use crate::focus::{restrict_color, Focus, RetouchMode};
use crate::replace::grow;
use pictura_core::{Coverage, Samples};

#[cfg(test)]
mod tests;

#[derive(Clone, Copy)]
pub(super) enum Tool {
    Focus(FocusOptions),
    Smudge(SmudgeOptions),
}

impl Stroke {
    pub(super) fn start_retouch(
        doc: &Document,
        path: &str,
        cfg: StrokeConfig,
        tool: Tool,
        sampled: Option<RgbaImage>,
    ) -> Result<Self, PaintError> {
        if doc.depth == BitDepth::One || doc.source.depth() == Some(BitDepth::One) {
            return Err(PaintError::UnsupportedDepth);
        }
        let mut stroke = Self::begin_kind(doc, path, cfg, StrokeKind::Paint)?;
        let target = layer_at(doc, &stroke.layer_path).ok_or(PaintError::NoRasterLayer)?;
        let locked = layer_transparency_locked(target);
        let paint = [cfg.color.r, cfg.color.g, cfg.color.b, cfg.color.a];
        let gray = doc.mode == ColorMode::Grayscale;
        let engine = match native_plan(doc, path, gray) {
            NativePlan::Copy => match tool {
                Tool::Focus(options) => DabEngine::Focus(FocusBrush::new(options, sampled, locked)),
                Tool::Smudge(options) => {
                    DabEngine::Smudge(SmudgeBrush::new(options, sampled, locked, paint))
                }
            },
            NativePlan::Refused => return Err(PaintError::UnsupportedDepth),
            NativePlan::Store(_) => {
                let mut ids = if gray { vec![0] } else { vec![0, 1, 2] };
                if doc.authoritative_plane(target, -1).is_some() {
                    ids.push(-1);
                }
                if !stroke.saved.enable_native(target, &ids) {
                    return Err(PaintError::UnsupportedDepth);
                }
                let rect = target.rect;
                let sampled = sampled
                    .filter(|s| s.width == rect.width() && s.height == rect.height())
                    .map(|s| Patch {
                        rect,
                        data: s.data.into_iter().map(from_bytes).collect(),
                    });
                DabEngine::RetouchNative(Brush {
                    tool,
                    gray,
                    locked,
                    paint: from_bytes(paint),
                    sampled,
                    live_sample: None,
                    carried: None,
                })
            }
        };
        stroke.per_dab = Some(PerDab {
            engine,
            pixels: layer_rgba(target),
            lazy: None,
        });
        Ok(stroke)
    }

    /// Sample All Layers uses a press-time snapshot for focus, but Smudge
    /// must see its previous dab in the original stacking order.
    pub fn set_retouch_sampler(&mut self, doc: &Document, sample: SceneSampler) {
        if let Some(PerDab {
            engine: DabEngine::RetouchNative(brush),
            ..
        }) = &mut self.per_dab
        {
            match brush.tool {
                Tool::Focus(_) => {
                    brush.sampled = sample(doc, self.rect).map(|(rect, data)| Patch { rect, data });
                }
                Tool::Smudge(_) => brush.live_sample = Some(sample),
            }
        }
    }
}

type Pixel = [f32; 4];
type SceneSampler = fn(&Document, PsdRect) -> Option<(PsdRect, Vec<Pixel>)>;

fn from_bytes(p: [u8; 4]) -> Pixel {
    p.map(|v| f32::from(v) / 255.0)
}

// Document coordinates keep the patch stable when a stroke grows the layer.
struct Patch {
    rect: PsdRect,
    data: Vec<Pixel>,
}

impl Patch {
    fn get(&self, x: i32, y: i32) -> Option<Pixel> {
        let r = self.rect;
        if x < r.left || y < r.top || x >= r.right || y >= r.bottom {
            return None;
        }
        self.data
            .get(((y - r.top) * r.width() + x - r.left) as usize)
            .copied()
    }
}

pub(super) struct Brush {
    tool: Tool,
    gray: bool,
    locked: bool,
    paint: Pixel,
    sampled: Option<Patch>,
    live_sample: Option<SceneSampler>,
    carried: Option<(Patch, f32, f32)>,
}

struct Surface<'a> {
    planes: [Option<&'a mut Samples>; 4],
    pixels: &'a mut RgbaImage,
    gray: bool,
}

impl Surface<'_> {
    fn get(&self, x: i32, y: i32) -> Pixel {
        let at = (y * self.pixels.width + x) as usize;
        let mut p = from_bytes(self.pixels.get(x, y));
        for (c, plane) in self.planes.iter().enumerate() {
            match plane {
                Some(Samples::U16(v)) => p[c] = f32::from(v[at]) / 65535.0,
                Some(Samples::F32(v)) => p[c] = v[at],
                _ => {}
            }
        }
        if self.gray {
            p[1] = p[0];
            p[2] = p[0];
        }
        p[3] = p[3].clamp(0.0, 1.0);
        p
    }

    fn set(&mut self, x: i32, y: i32, out: Pixel) -> bool {
        let at = (y * self.pixels.width + x) as usize;
        let mut changed = false;
        let mirror = &mut self.pixels.data[at];
        for (c, plane) in self.planes.iter_mut().enumerate() {
            match plane {
                Some(Samples::U16(v)) => {
                    let sample = (out[c].clamp(0.0, 1.0) * 65535.0).round() as u16;
                    if v[at] != sample {
                        v[at] = sample;
                        mirror[c] = (sample >> 8) as u8;
                        changed = true;
                    }
                }
                Some(Samples::F32(v)) if out[c].is_finite() && v[at] != out[c] => {
                    v[at] = out[c];
                    mirror[c] = Samples::narrow_f32(out[c]);
                    changed = true;
                }
                None if c == 3 => {
                    let alpha = (out[3] * 255.0).round() as u8;
                    changed |= mirror[3] != alpha;
                    mirror[3] = alpha;
                }
                _ => {}
            }
        }
        changed
    }
}

impl Brush {
    pub(super) fn dab(
        &mut self,
        doc: &mut Document,
        path: &[usize],
        pixels: &mut RgbaImage,
        cfg: &StrokeConfig,
        (cx, cy): (f32, f32),
        clip: Option<&Coverage>,
    ) -> Option<PsdRect> {
        let (strength, mode) = match self.tool {
            Tool::Focus(o) => (o.strength, o.mode),
            Tool::Smudge(o) => (o.strength, o.mode),
        };
        let strength = strength.clamp(0.0, 1.0);
        let region = dab_bounds(pixels, cfg, cx, cy)?;
        let layer = layer_at_mut(doc, path)?;
        let rect = layer.rect;
        let (dx, dy) = (rect.left, rect.top);
        let (px, py) = (cx + dx as f32, cy + dy as f32);
        let keep_alpha = self.locked || !layer.channels().iter().any(|c| c.id == -1);
        let mut planes = [None, None, None, None];
        let (channels, source) = layer.channels_and_source_mut();
        for (id, values) in &mut source.as_mut()?.planes {
            let slot = match *id {
                0 => 0,
                1 | 2 if !self.gray => *id as usize,
                -1 => 3,
                _ => continue,
            };
            planes[slot].get_or_insert(values);
        }
        // A byte-only alpha is authoritative until the next sample writes
        // the mirror. Publish it now for the next composite in the same drag.
        let mut byte_alpha = channels
            .iter_mut()
            .find(|c| c.id == -1 && planes[3].is_none() && self.live_sample.is_some());
        let mut surface = Surface {
            planes,
            pixels,
            gray: self.gray,
        };
        let tip = TipParams::new(cfg);
        // Defer writes so every neighbourhood sees the same pre-dab pixels.
        let mut updates = Vec::new();
        for y in region.top..region.bottom {
            for x in region.left..region.right {
                let cover = tip.coverage(x as f32 + 0.5 - cx, y as f32 + 0.5 - cy);
                let mask = clip.map_or(255, |c| c.sample(x + dx, y + dy));
                let t = cover * strength * f32::from(mask) / 255.0;
                if t <= 0.0 {
                    continue;
                }
                let dst = surface.get(x, y);
                if self.locked && dst[3] == 0.0 {
                    continue;
                }
                let worked = match self.tool {
                    Tool::Focus(o) => focus(dst, o, |u, v| {
                        let sx = (x + u).clamp(0, rect.width() - 1);
                        let sy = (y + v).clamp(0, rect.height() - 1);
                        match &self.sampled {
                            Some(s) => s.get(sx + dx, sy + dy).unwrap_or_default(),
                            None => surface.get(sx, sy),
                        }
                    }),
                    Tool::Smudge(_) => {
                        let Some((patch, lx, ly)) = &self.carried else {
                            continue;
                        };
                        let Some(src) = patch.get(
                            x + dx - (px - lx).round() as i32,
                            y + dy - (py - ly).round() as i32,
                        ) else {
                            continue;
                        };
                        src
                    }
                };
                let mut out = mix(dst, worked, mode, t);
                if keep_alpha {
                    out[3] = dst[3];
                }
                if out != dst {
                    updates.push((x, y, out));
                }
            }
        }
        let mut dirty = None;
        for (x, y, out) in updates {
            if surface.set(x, y, out) {
                if let Some(alpha) = &mut byte_alpha {
                    let i = (y * rect.width() + x) as usize;
                    alpha.data[i] = surface.pixels.data[i][3];
                }
                dirty = Some(grow(dirty, x, y));
            }
        }
        if let Tool::Smudge(o) = self.tool {
            let reach = cfg.diameter as i32 / 2 + 1;
            let rect = PsdRect {
                left: (region.left + dx - reach).max(rect.left),
                top: (region.top + dy - reach).max(rect.top),
                right: (region.right + dx + reach).min(rect.right),
                bottom: (region.bottom + dy + reach).min(rect.bottom),
            };
            let loaded = o.finger_painting && self.carried.is_none();
            if let Some(sample) = self.live_sample.filter(|_| !loaded) {
                let (rect, data) = sample(doc, rect).unwrap_or_else(|| (rect, Vec::new()));
                self.carried = Some((Patch { rect, data }, px, py));
                return dirty;
            }
            let mut data = Vec::with_capacity(rect.width() as usize * rect.height() as usize);
            for y in rect.top..rect.bottom {
                for x in rect.left..rect.right {
                    let pickup = if loaded {
                        self.paint
                    } else if let Some(bg) = self.sampled.as_ref().and_then(|s| s.get(x, y)) {
                        bg
                    } else {
                        surface.get(x - dx, y - dy)
                    };
                    data.push(pickup);
                }
            }
            self.carried = Some((Patch { rect, data }, px, py));
        }
        dirty
    }
}

fn mix(dst: Pixel, src: Pixel, mode: RetouchMode, t: f32) -> Pixel {
    let rgb = |p: Pixel| [p[0], p[1], p[2]];
    // Nonseparable mode math clips to unit gamut. Use a shared affine
    // transform to keep that gamut relative to the scene's colour range.
    let low = rgb(dst).into_iter().chain(rgb(src)).fold(0.0, f32::min) as f64;
    let high = rgb(dst).into_iter().chain(rgb(src)).fold(1.0, f32::max) as f64;
    let unit = |p| rgb(p).map(|v| ((v as f64 - low) / (high - low)) as f32);
    let mut target = src;
    if mode != RetouchMode::Normal {
        let color = match mode {
            RetouchMode::Darken | RetouchMode::Lighten => restrict_color(rgb(dst), rgb(src), mode),
            _ => restrict_color(unit(dst), unit(src), mode)
                .map(|v| (low + v as f64 * (high - low)) as f32),
        };
        target[..3].copy_from_slice(&color);
        target[3] = dst[3];
    }
    std::array::from_fn(|i| ((1.0 - t as f64) * dst[i] as f64 + t as f64 * target[i] as f64) as f32)
}

fn focus(dst: Pixel, options: FocusOptions, read: impl Fn(i32, i32) -> Pixel) -> Pixel {
    let mut sum = [0.0f64; 4];
    let mut low = [f32::INFINITY; 3];
    let mut high = [f32::NEG_INFINITY; 3];
    for y in -1..=1 {
        for x in -1..=1 {
            let p = read(x, y);
            let weight = (if x == 0 { 2.0 } else { 1.0 }) * (if y == 0 { 2.0 } else { 1.0 });
            let alpha = weight * p[3] as f64;
            sum[3] += alpha;
            for c in 0..3 {
                sum[c] += alpha * p[c] as f64;
                low[c] = low[c].min(p[c]);
                high[c] = high[c].max(p[c]);
            }
        }
    }
    let mut out = dst;
    for c in 0..3 {
        let mean = if sum[3] > 0.0 { sum[c] / sum[3] } else { 0.0 };
        out[c] = match options.focus {
            Focus::Blur => mean as f32,
            Focus::Sharpen => {
                let v = (2.0 * dst[c] as f64 - mean).clamp(f32::MIN as f64, f32::MAX as f64) as f32;
                if options.protect_detail && low[c] <= high[c] {
                    v.clamp(low[c], high[c])
                } else {
                    v
                }
            }
        };
    }
    if options.focus == Focus::Blur {
        out[3] = (sum[3] / 16.0) as f32;
    }
    out
}
