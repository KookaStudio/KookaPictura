//! Painting a layer mask: the exact stroke on the mask's coverage document, the
//! GPU stroke for a large brush, and, when the GPU stroke is not taken, the
//! reduced-resolution preview replayed exactly at the commit.

use super::super::document_session::SessionKind;
use super::super::document_session::{
    MaskPreview, MaskStroke, MaskStrokeFinish, PreviewSample, PreviewStroke, StrokePlan,
};
use super::super::helpers::{memory_gate, paint_timing};
use super::super::hit_testing::stroke_selection_clip;
use super::super::qobject;
use super::super::state::PictureViewRust;
use super::{gpu_paint_mode, mask_gpu, preview_clip, preview_level};
use crate::cxxqt_object::edit::Edit;
use core::pin::Pin;
use cxx_qt::CxxQtType;
use pictura_core::PsdRect;
use pictura_paint::spacing::DabPlacer;
use pictura_paint::{PaintMode, Stroke, StrokeConfig, StrokeSample};
use pictura_render::gpu::{GpuStroke, GpuStrokeParams};
use pictura_render::planar::display_rgba_bytes;
use std::time::Instant;

/// `rect` in mask-local coordinates moved to the document space of a mask at
/// `origin`.
fn to_document(rect: PsdRect, origin: PsdRect) -> PsdRect {
    PsdRect {
        top: rect.top + origin.top,
        left: rect.left + origin.left,
        bottom: rect.bottom + origin.top,
        right: rect.right + origin.left,
    }
}

/// The reduced-resolution preview a mask stroke of `cfg` on the mask of the
/// layer at `path` starts with, or `None` when its dab fits the raster budget
/// or the preview level is not built.
fn mask_preview(rust: &PictureViewRust, path: &str, cfg: StrokeConfig) -> Option<PreviewStroke> {
    let doc = rust.session.doc.as_ref()?;
    let level = preview_level(cfg.diameter as i32, doc.width, doc.height)?;
    let t = Instant::now();
    let snapshot = rust.level_snapshot(level)?;
    let mut preview = PreviewStroke::new(level, snapshot, (doc.width, doc.height), cfg)?;
    preview.clip = stroke_selection_clip(rust);
    let whole = PsdRect {
        top: 0,
        left: 0,
        bottom: doc.height as i32,
        right: doc.width as i32,
    };
    let proxy = pictura_render::FilterProxy::new(doc, None, whole, 1.0 / preview.scale as f64)?;
    let extremes = proxy.mask_extremes(path)?;
    let display = |buffer| display_rgba_bytes(&pictura_codec::buffer_to_srgb(doc, buffer));
    preview.mask = Some(MaskPreview {
        width: extremes.width,
        height: extremes.height,
        hidden: display(&extremes.hidden),
        revealed: display(&extremes.revealed),
        coverage: extremes.coverage,
    });
    paint_timing::record("mask_preview_new (proxy)", t.elapsed());
    Some(preview)
}

/// The premultiplied level-space region for `rect` of a mask stroke's preview:
/// the stroke-start snapshot moved toward the revealed (or hidden) composite by
/// as much as the accumulated coverage moves each pixel's mask value. Behind
/// presents no change, since the mask document is opaque.
///
/// The proxy grid can be a pixel short of the level's, so its last row and
/// column stand in for the missing one.
pub(super) fn mask_preview_blend(
    preview: &PreviewStroke,
    mask: &MaskPreview,
    rect: PsdRect,
) -> Vec<u8> {
    let (rw, rh) = (rect.width().max(0) as usize, rect.height().max(0) as usize);
    if rw == 0 || rh == 0 || mask.width == 0 || mask.height == 0 {
        return Vec::new();
    }
    let cfg = preview.cfg;
    let strength = if cfg.mode == PaintMode::Behind {
        0.0
    } else {
        cfg.opacity as f32 / 100.0 * cfg.color.a as f32 / 255.0
    };
    // `mask_stroke_config` paints the foreground's luma in every channel.
    let value = cfg.color.r as f32;
    let (mw, mh) = (mask.width as usize, mask.height as usize);
    let mut rgba = vec![0u8; rw * rh * 4];
    for y in 0..rh {
        let ly = rect.top as usize + y;
        let my = ly.min(mh - 1);
        for x in 0..rw {
            let lx = rect.left as usize + x;
            let li = ly * preview.width as usize + lx;
            let mi = my * mw + lx.min(mw - 1);
            let coverage = if cfg.wet_edges {
                pictura_paint::wet_edge(preview.coverage[li])
            } else {
                preview.coverage[li]
            };
            let clip = preview_clip(preview, lx as i32, ly as i32);
            let k = strength * coverage as f32 / 255.0 * clip as f32 / 255.0;
            let start = mask.coverage[mi] as f32;
            let t = (value - start) * k / 255.0;
            let o = (y * rw + x) * 4;
            for c in 0..4 {
                let delta = mask.revealed[mi * 4 + c] as f32 - mask.hidden[mi * 4 + c] as f32;
                let v = preview.snapshot[li * 4 + c] as f32 + t * delta;
                rgba[o + c] = v.round().clamp(0.0, 255.0) as u8;
            }
        }
    }
    rgba
}

/// The stroke-start snapshot of `preview` over the level-space `rect`.
fn snapshot_region(preview: &PreviewStroke, rect: PsdRect) -> Vec<u8> {
    let (rw, rh) = (rect.width().max(0) as usize, rect.height().max(0) as usize);
    let mut rgba = Vec::with_capacity(rw * rh * 4);
    for y in 0..rh {
        let row = (rect.top as usize + y) * preview.width as usize + rect.left as usize;
        rgba.extend_from_slice(&preview.snapshot[row * 4..(row + rw) * 4]);
    }
    rgba
}

impl qobject::PictureView {
    /// Begin a stroke on the raster mask of the layer at `path`: the mask is
    /// exposed as a canvas-sized grayscale document and an ordinary [`Stroke`]
    /// runs on it, so the mask gains the exact brush behaviour. A dab over the
    /// raster budget runs the GPU stroke, or previews at a pyramid level when
    /// the GPU stroke is not taken. False without a mask, or when the stroke is refused.
    pub(in super::super) fn begin_mask_paint(
        mut self: Pin<&mut Self>,
        path: &str,
        cfg: StrokeConfig,
        label: &str,
    ) -> bool {
        self.as_mut().rust_mut().begin_mask_paint(path, cfg, label)
    }

    pub(in super::super) fn begin_mask_paint_with_tip(
        mut self: Pin<&mut Self>,
        path: &str,
        cfg: StrokeConfig,
        label: &str,
        tip: Option<pictura_paint::stroke::SampledTip>,
    ) -> bool {
        self.as_mut()
            .rust_mut()
            .begin_mask_paint_with_tip(path, cfg, label, tip)
    }
}

impl PictureViewRust {
    /// Begin a stroke on the raster mask of the layer at `path`: the mask is
    /// exposed as a canvas-sized grayscale document and an ordinary [`Stroke`]
    /// runs on it, so the mask gains the exact brush behaviour. False without
    /// a mask or when the stroke is refused.
    pub(in crate::cxxqt_object) fn begin_mask_paint(
        &mut self,
        path: &str,
        cfg: StrokeConfig,
        label: &str,
    ) -> bool {
        self.begin_mask_paint_with_tip(path, cfg, label, None)
    }

    fn begin_mask_paint_with_tip(
        &mut self,
        path: &str,
        cfg: StrokeConfig,
        label: &str,
        tip: Option<pictura_paint::stroke::SampledTip>,
    ) -> bool {
        self.begin_stroke(
            SessionKind::MaskPaint,
            label,
            &cfg,
            crate::cxxqt_object::impl_paint::tool_recording::ToolStrokeKind::Mask,
            Default::default(),
            |rust| mask_plan_with_tip(rust, path, cfg, tip),
        )
    }
}

/// Build the mask stroke and the accelerator the exact stroke can use.
pub(super) fn mask_plan(
    rust: &PictureViewRust,
    path: &str,
    cfg: StrokeConfig,
) -> Option<StrokePlan> {
    mask_plan_with_tip(rust, path, cfg, None)
}

fn mask_plan_with_tip(
    rust: &PictureViewRust,
    path: &str,
    cfg: StrokeConfig,
    tip: Option<pictura_paint::stroke::SampledTip>,
) -> Option<StrokePlan> {
    let doc = rust.session.doc.as_ref()?;
    if !memory_gate::admit_resident(u64::from(doc.width) * u64::from(doc.height) * 4).admitted() {
        return None;
    }
    let mask = pictura_render::mask_document_coverage(doc, path)?;
    let mut stroke = Stroke::begin_at(&mask.document, "0", cfg).ok()?;
    stroke.set_coverage_clip(stroke_selection_clip(rust));
    let sampled = tip.is_some();
    if let Some(tip) = tip {
        stroke.set_sampled_tip(tip);
    }
    let base = crate::cxxqt_object::hit_testing::mask_target_base(path);
    let mask_stroke = MaskStroke {
        path: path.to_string(),
        baseline: pictura_render::resolve_path(doc, base).cloned(),
        rect: mask.rect,
        document: mask.document,
        stroke,
    };
    if sampled {
        Some(StrokePlan::mask(mask_stroke))
    } else {
        let (gpu, placer, preview) = mask_backend(rust, path, cfg, &mask_stroke);
        Some(StrokePlan::mask(mask_stroke).with_backend(gpu, placer, preview))
    }
}

/// The GPU or reduced-level preview a mask stroke starts with.
fn mask_backend(
    rust: &PictureViewRust,
    path: &str,
    cfg: StrokeConfig,
    mask_stroke: &MaskStroke,
) -> (Option<GpuStroke>, Option<DabPlacer>, Option<PreviewStroke>) {
    // A large mask brush runs the same GPU stroke the pixel path uses, with one
    // channel: the shader blends the coverage byte only, so the mask gains
    // accelerator parity without an RGBA round-trip. The shader has no paper
    // grain or wet-edge curve, so such a tip stays on the CPU.
    let (mw, mh) = (mask_stroke.document.width, mask_stroke.document.height);
    let gpu = match (
        preview_level(cfg.diameter as i32, mw, mh),
        gpu_paint_mode(cfg.mode).filter(|_| {
            cfg.grain == 0
                && !cfg.wet_edges
                && !cfg.noise
                && !cfg.smoothing
                && !cfg.pressure_size
                && !cfg.pressure_opacity
                && cfg.dynamics.is_default()
        }),
        rust.gpu_compute && rust.session.selection.is_none(),
    ) {
        (Some(_), Some(mode), true) => {
            let seed = mask_gpu::mask_rgba_seed(&mask_stroke.document);
            let tip = mask_stroke.stroke.tip_params();
            let params = GpuStrokeParams {
                radius: tip.radius,
                round_radius: tip.round_radius,
                sin_t: tip.sin,
                cos_t: tip.cos,
                core: tip.core,
                denom: tip.denom,
                flow: cfg.flow as f32 / 100.0,
                opacity: cfg.opacity as f32 / 100.0,
                color: [
                    cfg.color.r as f32 / 255.0,
                    cfg.color.g as f32 / 255.0,
                    cfg.color.b as f32 / 255.0,
                    cfg.color.a as f32 / 255.0,
                ],
                aliased: tip.aliased,
                flip_x: tip.flip_x,
                flip_y: tip.flip_y,
                mode,
                channels: 1,
            };
            GpuStroke::new(mw, mh, &seed, params).ok()
        }
        _ => None,
    };
    // Without the GPU stroke (no compute, or a mode only the CPU raster models),
    // a large brush previews at a pyramid level like a pixel one.
    let preview = match gpu {
        Some(_) => None,
        None => mask_preview(rust, path, cfg.sanitized()),
    };
    let placer = gpu
        .as_ref()
        .map(|_| DabPlacer::new(cfg.spacing, cfg.diameter as f32));
    (gpu, placer, preview)
}

pub(super) fn write_mask_sample(rust: &mut PictureViewRust, dirty: PsdRect) -> bool {
    let (Some(doc), Some(ctx)) = (rust.session.doc.as_mut(), rust.session.live.mask_stroke())
    else {
        return false;
    };
    let Some(base) = ctx.path.strip_suffix("/@sf") else {
        return pictura_render::write_mask_back(doc, &ctx.path, &ctx.document, Some(dirty));
    };
    // Share the brush's tiles for display. Commit patches the original retained
    // mask, so an imported mask's samples off canvas survive the stroke.
    let Some(channel) = ctx.document.layers[0].channels().iter().find(|c| c.id == 0) else {
        return false;
    };
    let Some(layer) = pictura_render::resolve_path_mut(doc, base) else {
        return false;
    };
    pictura_codec::edit_layer(layer, |parts| {
        let Some(object) = parts.smart_object.as_mut() else {
            return false;
        };
        object.filter_mask = Some(pictura_core::FilterMask {
            rect: ctx.rect,
            data: channel.data.clone(),
        });
        true
    })
}

impl qobject::PictureView {
    /// One dab of a mask stroke: sample the mask-local point on the mask
    /// document, copy the changed region back into the real mask, and present
    /// it. Returns whether a pixel changed.
    pub(super) fn mask_dab(mut self: Pin<&mut Self>, x: f64, y: f64, pressure: f64) -> bool {
        if self.rust().session.live.gpu_stroke().is_some() {
            return self.as_mut().mask_gpu_dab(x, y, pressure);
        }
        // A previewed mask stroke previews like a pixel one; the exact mask
        // stroke runs at the commit.
        if self.rust().session.live.preview().is_some() {
            return self.as_mut().preview_dab(x, y, pressure);
        }
        let (dirty, rect) = {
            let mut rust = self.as_mut().rust_mut();
            let rust = &mut *rust;
            let Some(ctx) = rust.session.live.mask_stroke_mut() else {
                return false;
            };
            let sample = StrokeSample {
                x: (x - ctx.rect.left as f64) as f32,
                y: (y - ctx.rect.top as f64) as f32,
                pressure: pressure as f32,
            };
            if !ctx.stroke.sample(&mut ctx.document, sample) {
                return false;
            }
            (ctx.stroke.take_dirty(), ctx.rect)
        };
        let Some(dirty) = dirty else {
            return false;
        };
        if !write_mask_sample(&mut self.as_mut().rust_mut(), dirty) {
            self.as_mut().cancel_paint();
            return false;
        }
        let pad = self.rust().session.live.paint_pad();
        let present = to_document(dirty, rect).grow(pad);
        if let Some(region) = self.as_mut().rust_mut().queue_present(present) {
            self.as_mut().refresh_region(region);
        }
        true
    }

    /// A held dab of a mask stroke: hold the mask document's exact stroke, copy
    /// the changed region back into the real mask, and present it.
    pub(super) fn mask_hold(mut self: Pin<&mut Self>) -> bool {
        if self.rust().session.live.gpu_stroke().is_some() {
            return self.as_mut().mask_gpu_hold();
        }
        if self.rust().session.live.preview().is_some() {
            return self.as_mut().preview_hold();
        }
        let (dirty, rect) = {
            let mut rust = self.as_mut().rust_mut();
            let rust = &mut *rust;
            let Some(ctx) = rust.session.live.mask_stroke_mut() else {
                return false;
            };
            if !ctx.stroke.hold(&mut ctx.document) {
                return false;
            }
            (ctx.stroke.take_dirty(), ctx.rect)
        };
        let Some(dirty) = dirty else {
            return false;
        };
        if !write_mask_sample(&mut self.as_mut().rust_mut(), dirty) {
            self.as_mut().cancel_paint();
            return false;
        }
        let pad = self.rust().session.live.paint_pad();
        let present = to_document(dirty, rect).grow(pad);
        if let Some(region) = self.as_mut().rust_mut().queue_present(present) {
            self.as_mut().refresh_region(region);
        }
        true
    }

    /// Commit a mask stroke. Exact and GPU dabs already published coverage.
    /// A previewed stroke never fed the exact stroke, so its log is
    /// replayed on the mask document and written back once, and the preview's
    /// level goes back to its stroke-start snapshot first: the preview can paint
    /// level pixels the exact stroke never touches (a dab crossing the mask's
    /// rectangle, a sample the exact spacing skips), which the refresh of the
    /// exact stroke's regions would otherwise leave behind. The stroke's regions
    /// are then refreshed and recorded; a stroke that changed nothing
    /// recomposites and records nothing.
    pub(super) fn end_mask_paint(mut self: Pin<&mut Self>, finish: MaskStrokeFinish) -> bool {
        let MaskStrokeFinish {
            mask_stroke: mut ctx,
            preview,
            label,
            stroke_tiles: mut tiles,
            paint_pad,
        } = finish;
        let replayed = preview.is_some();
        if let Some(preview) = preview {
            let t = Instant::now();
            let mut rust = self.as_mut().rust_mut();
            let rust = &mut *rust;
            if let Some(extent) = preview.extent {
                let restore = snapshot_region(&preview, extent);
                rust.patch_display_level(preview.level as usize, extent, &restore);
                rust.canvas_revision = rust.canvas_revision.wrapping_add(1);
            }
            for entry in preview.samples {
                match entry {
                    PreviewSample::Move(sample) => {
                        let local = StrokeSample {
                            x: sample.x - ctx.rect.left as f32,
                            y: sample.y - ctx.rect.top as f32,
                            ..sample
                        };
                        ctx.stroke.sample(&mut ctx.document, local);
                    }
                    PreviewSample::Hold => {
                        ctx.stroke.hold(&mut ctx.document);
                    }
                }
                if let Some(rect) = ctx.stroke.take_dirty() {
                    // The paint session left the slot before this replay, so
                    // mark the tiles it was taken with, not the slot's.
                    tiles.mark(to_document(rect, ctx.rect).grow(paint_pad));
                }
            }
            paint_timing::record("commit_replay_mask_stroke", t.elapsed());
        }
        let filter_mask = ctx.path.strip_suffix("/@sf");
        if let Some(dirty) = ctx
            .stroke
            .dirty()
            .filter(|_| replayed || filter_mask.is_some())
        {
            let written = (|| {
                let mut rust = self.as_mut().rust_mut();
                let doc = rust.session.doc.as_mut()?;
                if let Some(base) = filter_mask {
                    // The exact stroke displayed its working plane, while the
                    // reduced-resolution preview left the stored layer alone.
                    let layer = pictura_render::resolve_path_mut(doc, base)?;
                    *layer = ctx.baseline.take()?;
                }
                pictura_render::write_mask_back(doc, &ctx.path, &ctx.document, Some(dirty))
                    .then_some(())
            })();
            if written.is_none() {
                self.as_mut()
                    .refresh_region(to_document(dirty, ctx.rect).grow(paint_pad));
                return false;
            }
        }
        match ctx.stroke.finish() {
            None => {
                self.as_mut().recomposite();
                false
            }
            Some(rect) => {
                let rect = to_document(rect, ctx.rect).grow(paint_pad);
                let regions = tiles.regions(rect);
                self.as_mut()
                    .edit(&label, |_| Edit::regions(regions, false));
                true
            }
        }
    }
}

#[cfg(test)]
mod tests {
    use super::{mask_preview_blend, snapshot_region, MaskPreview, PreviewStroke};
    use pictura_core::PsdRect;
    use pictura_paint::{PaintMode, Rgba, StrokeConfig};

    #[test]
    fn filter_mask_stroke_shares_working_coverage() {
        let mut rust = super::PictureViewRust::default();
        let mut doc = pictura_core::Document::new(
            32,
            32,
            pictura_core::ColorMode::Grayscale,
            pictura_core::BitDepth::Eight,
        );
        let mut object = pictura_core::SmartObject::default();
        object.filter_mask = Some(pictura_core::FilterMask {
            rect: PIXEL,
            data: vec![255].into(),
        });
        let layer = pictura_codec::layer_from_parts(pictura_core::LayerParts {
            smart_object: Some(object),
            ..Default::default()
        });
        let original = layer.smart_object().unwrap().filter_mask.clone();
        doc.layers = pictura_core::LayerStack::from_layers(vec![layer]);
        rust.session.doc.set(Some(doc));
        let history = rust.session.history.count();
        let mut brush = black(PaintMode::Normal);
        brush.diameter = 4;
        assert!(rust.begin_mask_paint("0/@sf", brush, "Brush"));

        for x in [8.0, 24.0] {
            let ctx = rust.session.live.mask_stroke_mut().unwrap();
            assert!(ctx.stroke.sample(
                &mut ctx.document,
                pictura_paint::StrokeSample {
                    x,
                    y: 16.0,
                    pressure: 1.0
                },
            ));
            let dirty = ctx.stroke.take_dirty().unwrap();
            assert!(super::write_mask_sample(&mut rust, dirty));
            let ctx = rust.session.live.mask_stroke().unwrap();
            let working = &ctx.document.layers[0].channels()[0].data;
            let doc = rust.session.doc.as_ref().unwrap();
            let displayed = doc.layers[0]
                .smart_object()
                .unwrap()
                .filter_mask
                .as_ref()
                .unwrap();
            assert!(displayed.data.shares(working));
            assert_eq!(displayed.rect, ctx.rect);
        }

        assert!(rust.cancel_stroke().is_some());
        let doc = rust.session.doc.as_ref().unwrap();
        assert_eq!(doc.layers[0].smart_object().unwrap().filter_mask, original);
        assert_eq!(rust.session.history.count(), history);
    }

    const PIXEL: PsdRect = PsdRect {
        top: 0,
        left: 0,
        bottom: 1,
        right: 1,
    };

    fn black(mode: PaintMode) -> StrokeConfig {
        StrokeConfig {
            color: Rgba {
                r: 0,
                g: 0,
                b: 0,
                a: 255,
            },
            mode,
            ..Default::default()
        }
    }

    fn preview(coverage: u8, snapshot: [u8; 4], cfg: StrokeConfig) -> PreviewStroke {
        PreviewStroke {
            level: 3,
            scale: 8,
            width: 1,
            height: 1,
            snapshot: snapshot.to_vec(),
            coverage: vec![coverage],
            extent: Some(PIXEL),
            samples: Vec::new(),
            cfg,
            mask: None,
            clip: None,
        }
    }

    fn revealed_mask() -> MaskPreview {
        MaskPreview {
            width: 1,
            height: 1,
            coverage: vec![255],
            hidden: vec![255, 255, 255, 255],
            revealed: vec![34, 68, 170, 255],
        }
    }

    #[test]
    fn mask_preview_moves_the_snapshot_by_the_coverage_change() {
        let mask = revealed_mask();
        let snapshot = [34, 68, 170, 255];
        assert_eq!(
            mask_preview_blend(
                &preview(0, snapshot, black(PaintMode::Normal)),
                &mask,
                PIXEL
            ),
            snapshot.to_vec(),
            "zero coverage presents the snapshot"
        );
        assert_eq!(
            mask_preview_blend(
                &preview(255, snapshot, black(PaintMode::Normal)),
                &mask,
                PIXEL
            ),
            mask.hidden,
            "full black coverage over a revealing mask presents the hidden composite"
        );
        let half = mask_preview_blend(
            &preview(128, snapshot, black(PaintMode::Normal)),
            &mask,
            PIXEL,
        );
        assert!(
            (140..150).contains(&half[0]),
            "half coverage lands halfway: {half:?}"
        );
        assert_eq!(
            mask_preview_blend(
                &preview(255, snapshot, black(PaintMode::Behind)),
                &mask,
                PIXEL
            ),
            snapshot.to_vec(),
            "Behind changes nothing on the opaque mask"
        );
    }

    #[test]
    fn mask_preview_applies_wet_edges_like_the_commit() {
        let mask = revealed_mask();
        let snapshot = [34, 68, 170, 255];
        let wet = StrokeConfig {
            wet_edges: true,
            ..black(PaintMode::Normal)
        };
        let out = mask_preview_blend(&preview(255, snapshot, wet), &mask, PIXEL);
        let k = pictura_paint::wet_edge(255) as f32 / 255.0;
        let expected = 34.0 + k * (255.0 - 34.0);
        assert!(
            (out[0] as f32 - expected).abs() <= 1.0,
            "full coverage previews the wet-edged interior, not the full hidden tone: {out:?}"
        );
    }

    #[test]
    fn mask_preview_clamps_to_the_proxy_grid() {
        // A 2×1 level over a 1×1 proxy: the second column reads the proxy's last.
        let mut p = preview(255, [34, 68, 170, 255], black(PaintMode::Normal));
        p.width = 2;
        p.snapshot.extend_from_slice(&[34, 68, 170, 255]);
        p.coverage.push(255);
        let rect = PsdRect { right: 2, ..PIXEL };
        let mask = revealed_mask();
        let out = mask_preview_blend(&p, &mask, rect);
        assert_eq!(out[4..], mask.hidden[..]);
    }

    #[test]
    fn a_dab_past_the_stored_mask_edge_is_editable_and_preview_restores() {
        use super::super::super::tests::pixel_layer;
        use super::super::rasterize_preview;
        use pictura_core::{BitDepth, ColorMode, Document, LayerMask};
        use pictura_paint::StrokeSample;
        use pictura_render::planar::display_rgba_bytes;

        // A 64² layer whose mask covers only its top 32 rows; below, the
        // mask's default colour reveals the layer.
        let mut doc = Document::new(64, 64, ColorMode::Rgb, BitDepth::Eight);
        let mut layer = pixel_layer("top", 64, 64, (200, 100, 50));
        layer.mask = Some(LayerMask {
            rect: PsdRect {
                top: 0,
                left: 0,
                bottom: 32,
                right: 64,
            },
            default_color: 255,
            data: Some(vec![255u8; 64 * 32].into()),
            ..Default::default()
        });
        doc.layers = pictura_core::LayerStack::from_layers(vec![layer]);
        let whole = PsdRect {
            top: 0,
            left: 0,
            bottom: 64,
            right: 64,
        };
        let proxy = pictura_render::FilterProxy::new(&doc, None, whole, 1.0 / 8.0).unwrap();
        let ex = proxy.mask_extremes("0").unwrap();
        let display = |b| display_rgba_bytes(&pictura_codec::buffer_to_srgb(&doc, b));
        let revealed = display(&ex.revealed);
        let mask = MaskPreview {
            width: ex.width,
            height: ex.height,
            hidden: display(&ex.hidden),
            revealed: revealed.clone(),
            coverage: ex.coverage,
        };
        let cfg = StrokeConfig {
            diameter: 32,
            hardness: 100,
            ..black(PaintMode::Normal)
        };
        let mut p = preview(0, [0; 4], cfg);
        (p.width, p.height) = (8, 8);
        p.coverage = vec![0; 64];
        p.snapshot = revealed;
        assert!(rasterize_preview(
            &mut p,
            StrokeSample {
                x: 32.0,
                y: 30.0,
                pressure: 1.0
            }
        ));
        let extent = p.extent.unwrap();
        assert!(extent.bottom > 4, "the dab crosses the mask's last row");
        // Level pixel (4, 4) covers document rows 32..40, below the mask.
        let below = PsdRect {
            top: 4,
            left: 4,
            bottom: 5,
            right: 5,
        };
        let start = snapshot_region(&p, below);
        assert_ne!(
            mask_preview_blend(&p, &mask, below),
            start,
            "the preview paints past the mask's rectangle"
        );
        let mut mask_doc = pictura_render::mask_document_coverage(&doc, "0").unwrap();
        assert_eq!(mask_doc.document.height, 64, "the canvas is editable");
        let mut stroke = pictura_paint::Stroke::begin_at(&mask_doc.document, "0", cfg).unwrap();
        assert!(stroke.sample(
            &mut mask_doc.document,
            StrokeSample {
                x: 32.0,
                y: 30.0,
                pressure: 1.0
            }
        ));
        let dirty = stroke.finish().unwrap();
        assert_eq!(
            mask_doc.document.layers[0].channels()[0].data[36 * 64 + 32],
            0
        );
        assert!(pictura_render::write_mask_back(
            &mut doc,
            "0",
            &mask_doc.document,
            Some(dirty)
        ));
        assert_eq!(doc.layers[0].mask.as_ref().unwrap().rect, whole);
        let restore = snapshot_region(&p, extent);
        let row = (below.top - extent.top) as usize * extent.width() as usize;
        let i = (row + (below.left - extent.left) as usize) * 4;
        assert_eq!(
            restore[i..i + 4],
            start[..],
            "the commit restore puts it back"
        );
    }

    #[test]
    fn snapshot_region_crops_the_stroke_start_level() {
        // A 3×2 level whose pixel (x, y) is [x, y, 0, 255].
        let mut p = preview(0, [0; 4], black(PaintMode::Normal));
        (p.width, p.height) = (3, 2);
        p.snapshot = (0..2u8)
            .flat_map(|y| (0..3u8).flat_map(move |x| [x, y, 0, 255]))
            .collect();
        let rect = PsdRect {
            top: 1,
            left: 1,
            bottom: 2,
            right: 3,
        };
        assert_eq!(snapshot_region(&p, rect), vec![1, 1, 0, 255, 2, 1, 0, 255]);
    }
}
