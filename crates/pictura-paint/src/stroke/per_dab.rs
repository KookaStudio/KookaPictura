use super::*;
use crate::dynamics::Control;

impl Stroke {
    pub(super) fn apply_per_dab(
        &mut self,
        doc: &mut Document,
        dabs: &[(f32, f32)],
        tangent: f32,
    ) -> bool {
        let mut cfg = self.cfg;
        // The composite engines keep their own alpha, but a layer without an
        // alpha plane cannot store Clear: match the regular raster's no-op.
        if cfg.mode == PaintMode::Clear && self.ch[3].is_none() {
            return false;
        }
        let Some(per) = self.per_dab.as_mut() else {
            return false;
        };
        if cfg.bristle.is_some() && matches!(per.engine, DabEngine::Mixer(_)) {
            let input = cfg.dynamics.effective_input(self.last_input);
            cfg.bristle_lean = cfg.dynamics.bristle_lean(input);
        }
        let clip = self.coverage_clip.as_ref();
        let native = matches!(
            per.engine,
            DabEngine::ToneNative(_) | DabEngine::RetouchNative(_)
        );
        if native
            && !layer_at(doc, &self.layer_path).is_some_and(|layer| self.saved.fits(layer, self.ch))
        {
            return false;
        }
        let premultiplied = matches!(&per.engine, DabEngine::BackgroundErase(_));
        let mut changed = Vec::with_capacity(dabs.len());
        for &(x, y) in dabs {
            if let Some(lazy) = per.lazy.as_mut() {
                let Some(layer) = layer_at(doc, &self.layer_path) else {
                    return false;
                };
                if !self.saved.fits(layer, self.ch) {
                    return false;
                }
                if let Some(region) = dab_bounds(&per.pixels, &cfg, x, y) {
                    lazy.load(layer, &mut per.pixels, region);
                }
            }
            if native {
                if let Some(region) = dab_bounds(&per.pixels, &cfg, x, y) {
                    if let Some(layer) = layer_at_mut(doc, &self.layer_path) {
                        self.saved.save(
                            layer,
                            self.ch,
                            region.left,
                            region.top,
                            region.right - 1,
                            region.bottom - 1,
                        );
                    }
                }
            }
            let dirty = match &mut per.engine {
                DabEngine::Replace(replacer) => {
                    replacer.dab(&mut per.pixels, &cfg, x, y, cfg.color)
                }
                DabEngine::Mixer(mixer) => {
                    mixer.canvas_origin = (self.rect.left, self.rect.top);
                    let mut mixer_cfg = cfg;
                    let dynamics = cfg.dynamics;
                    if matches!(
                        dynamics.shape.size_control,
                        Control::PenPressure | Control::StylusWheel
                    ) {
                        let size = dynamics.size_factor(
                            0,
                            dynamics.effective_input(self.last_input),
                            self.dab_index,
                            tangent,
                            self.initial_tangent,
                            &mut self.rng,
                        );
                        mixer_cfg.diameter = ((cfg.diameter as f32 * size).round() as u32).max(1);
                    }
                    mixer.dab_tangent(&mut per.pixels, &mixer_cfg, x, y, tangent)
                }
                DabEngine::ArtHistory(brush) => brush.dab(&mut per.pixels, &cfg, x, y),
                DabEngine::BackgroundErase(eraser) => {
                    eraser.dab_with_input(&mut per.pixels, &cfg, x, y, cfg.color, self.last_input)
                }
                DabEngine::Focus(brush) => brush.dab(&mut per.pixels, &cfg, x, y),
                DabEngine::Smudge(brush) => brush.dab(&mut per.pixels, &cfg, x, y),
                DabEngine::Tone(brush) => brush.dab(&mut per.pixels, &cfg, x, y),
                DabEngine::RetouchNative(brush) => {
                    brush.dab(doc, &self.layer_path, &mut per.pixels, &cfg, (x, y), clip)
                }
                DabEngine::ToneNative(brush) => {
                    let Some(layer) = layer_at_mut(doc, &self.layer_path) else {
                        return false;
                    };
                    brush.dab(layer, &mut per.pixels, &cfg, x, y, clip)
                }
            };
            changed.extend(dirty);
        }
        if changed.is_empty() {
            return false;
        }
        if !native {
            stencil::mask_dabs(
                clip,
                self.rect,
                doc,
                &self.layer_path,
                &mut per.pixels,
                &changed,
                premultiplied,
            );
        }
        let ch = self.ch;
        let Some(layer) = layer_at_mut(doc, &self.layer_path).filter(|l| self.saved.fits(l, ch))
        else {
            return false;
        };
        // Each dab's own box: on a fast drag the union of a sample's dabs is
        // mostly pixels no dab reached.
        let mut written: Option<PsdRect> = None;
        for rect in changed {
            self.saved.save(
                layer,
                ch,
                rect.left,
                rect.top,
                rect.right - 1,
                rect.bottom - 1,
            );
            let bbox = write_back(
                layer,
                ch,
                &per.pixels,
                rect,
                &mut self.scratch,
                &mut self.applied,
                self.serial,
            );
            if let Some(bbox) = bbox {
                written = Some(written.map_or(bbox, |w| w.union(bbox)));
            }
            if native {
                // A native change can narrow to the same 8-bit byte; the native
                // dab still has to commit and refresh its box.
                written = Some(written.map_or(rect, |w| w.union(rect)));
            }
        }
        let Some(rect) = written else {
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
}
