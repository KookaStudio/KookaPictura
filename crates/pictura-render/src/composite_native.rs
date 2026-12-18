//! Native-depth compositing: the high-depth adjustment branch and the
//! source-depth composite output. Split from `composite.rs` for the file-size
//! cap.

use pictura_adjust::{AdjustError, Adjustment, ColorBalanceMode};
use pictura_core::{
    BitDepth, ColorMode, Document, Layer, PixelBuffer, PsdRect, Samples, SourcePlanes,
};

use rayon::prelude::*;

use crate::composite::{composite_layers, to_u8, Canvas};
use crate::composite_blend::{blend_into_row_ctx, BlendCtx, BlendOverride};
use crate::composite_plan::CompositePlan;
use crate::composite_rows::{for_each_row, serial};

/// The layer's native sample for channel `id` at layer-pixel index `li`, in the
/// unit `f32` domain, when the document's native store is authoritative for
/// that channel (`Document::authoritative_plane`): a high-depth
/// Grayscale/RGB read (`source_depth` set, `source_mode` unset) and this layer
/// retains a store matching its rect and that depth. `None` otherwise, so the
/// caller keeps the 8-bit channel path. A converted mode (Lab/CMYK) is
/// excluded because its store holds source-mode planes, not working RGB.
#[cfg(test)]
pub(crate) fn native_unit(layer: &Layer, doc: &Document, id: i16, li: usize) -> Option<f32> {
    let samples = doc.authoritative_plane(layer, id)?;
    sample_unit(samples, li)
}

#[cfg(test)]
fn sample_unit(samples: &Samples, i: usize) -> Option<f32> {
    match samples {
        Samples::U16(v) => v.get(i).map(|&x| x as f32 / 65535.0),
        Samples::F32(v) => v.get(i).map(|&x| x.clamp(0.0, 1.0)),
        Samples::U8(v) => v.get(i).map(|&x| x as f32 / 255.0),
    }
}

/// The layer mask gate in the unit `f32` domain: the native `-2` mask sample
/// when the high-depth document retains one for this layer, else the 8-bit
/// raster byte, combined with the vector-mask coverage. Mirrors `mask_alpha`'s
/// absent/disabled/no-data (`1.0`) and out-of-rect/empty (`default_color/255`)
/// branches through its raster fallback.
#[cfg(test)]
pub(crate) fn mask_alpha_unit(doc: &Document, layer: &Layer, clip: PsdRect, x: i32, y: i32) -> f32 {
    // No native `-2` sample (8-bit document, or absent/disabled/out-of-rect
    // mask) keeps the exact 8-bit combine, so the fallback is byte-identical.
    let Some(raster) = native_mask_unit(doc, layer, x, y) else {
        return crate::composite::mask_alpha(layer, clip, x, y) as f32 / 255.0;
    };
    let vector = crate::mask_refine::vector(layer.vector_mask.as_ref(), clip, x, y) as f32 / 255.0;
    raster * vector
}

/// The `-2` mask sample at a canvas pixel in unit space, only for a high-depth
/// document whose layer retains a plane whose length matches the mask rect.
/// Masks are valid in any high-depth mode, so `source_mode` is not gated.
#[cfg(test)]
fn native_mask_unit(doc: &Document, layer: &Layer, x: i32, y: i32) -> Option<f32> {
    doc.source.depth()?;
    let mask = layer.mask.as_ref()?;
    // ponytail: a refined mask samples through the 8-bit path, so density and
    // feather quantize a high-depth mask to 8 bits.
    if mask.disabled
        || mask.data.is_none()
        || crate::mask_refine::is_refined(mask.density, mask.feather())
    {
        return None;
    }
    let mw = mask.rect.width();
    let mh = mask.rect.height();
    if mw <= 0 || mh <= 0 {
        return None;
    }
    let mx = x - mask.rect.left;
    let my = y - mask.rect.top;
    if mx < 0 || my < 0 || mx >= mw || my >= mh {
        return None;
    }
    let (_, samples) = layer
        .source_channels
        .as_ref()?
        .planes
        .iter()
        .find(|(id, _)| *id == -2)?;
    if samples.len() != mw as usize * mh as usize {
        return None;
    }
    sample_unit(samples, my as usize * mw as usize + mx as usize)
}

/// A high-depth layer mask's retained native `-2` plane, resolved once per
/// layer pass.
pub(crate) struct NativeMask<'a> {
    pub(crate) samples: &'a Samples,
    pub(crate) rect: PsdRect,
    pub(crate) default_color: u8,
}

/// The layer's native `-2` mask when the high-depth document retains one whose
/// length matches the mask rect. Mirrors the per-pixel `native_mask_unit` gate,
/// so the
/// compositor can resolve it once instead of per pixel.
pub(crate) fn resolve_native_mask<'a>(doc: &Document, layer: &'a Layer) -> Option<NativeMask<'a>> {
    doc.source.depth()?;
    let mask = layer.mask.as_ref()?;
    if mask.disabled
        || mask.data.is_none()
        || crate::mask_refine::is_refined(mask.density, mask.feather())
    {
        return None;
    }
    let mw = mask.rect.width();
    let mh = mask.rect.height();
    if mw <= 0 || mh <= 0 {
        return None;
    }
    let (_, samples) = layer
        .source_channels
        .as_ref()?
        .planes
        .iter()
        .find(|(id, _)| *id == -2)?;
    if samples.len() != mw as usize * mh as usize {
        return None;
    }
    Some(NativeMask {
        samples,
        rect: mask.rect,
        default_color: mask.default_color,
    })
}

/// Apply a decoded adjustment to the running backdrop, then gate the result by
/// the layer's mask/opacity/blend (the reference applies the adjustment to the
/// backdrop and blends the adjusted result back).
pub(crate) fn composite_adjustment(
    canvas: &mut Canvas,
    layer: &Layer,
    doc: &Document,
    adjustment: &Adjustment,
    ctx: &BlendCtx<'_>,
    over: Option<&BlendOverride>,
) {
    // Fill content is generative: it adds color inside the layer's rect instead
    // of transforming the backdrop, so it takes the normal-content path.

    let n = canvas.w * canvas.h;
    if n == 0 {
        return;
    }
    // The adjustment layers follow the document's visible mode: a Lab or CMYK
    // document shifts its own chroma/ink channels even though the raster is RGB.
    let mode = ColorBalanceMode::from(crate::document_color_mode(doc));
    // CS6 exposes no Fill for adjustments: a stored value must not gate the
    // transformed backdrop. Generative fill content returned above keeps its
    // Fill. The gated context lets both the native and 8-bit gates read fill 255.
    let gated_over = BlendOverride {
        fill: Some(255),
        ..over.copied().unwrap_or_default()
    };
    let gated = ctx.with_override(&BlendOverride {
        fill: Some(255),
        ..Default::default()
    });
    // A CMYK Channel Mixer mixes ink values, which the RGB working canvas does
    // not hold. Convert, mix, and gate the adjusted colors; a monochrome mixer
    // keeps the RGB path.
    if let Adjustment::ChannelMixer(params) = adjustment {
        if !params.monochrome {
            if let Some(mix) = crate::channel_mixer_cmyk::CmykMix::for_document(doc) {
                let mut adjusted = canvas.clone();
                if crate::channel_mixer_cmyk::apply_canvas(&mut adjusted, params, &mix) {
                    let colors: Vec<[f32; 3]> =
                        adjusted.px.iter().map(|p| [p.r, p.g, p.b]).collect();
                    gate_adjusted(canvas, layer, doc, &colors, &gated, Some(&gated_over));
                }
                return;
            }
        }
    }
    // A document read at 16/32 applies the adjustment to the f32 accumulator
    // at native precision. An adjustment outside `apply_native`'s set falls
    // back to the 8-bit path below.
    if doc.source.depth().is_some() {
        match apply_native_rgb(canvas, adjustment, mode) {
            Ok(adjusted) => {
                gate_adjusted(canvas, layer, doc, &adjusted, &gated, Some(&gated_over));
                return;
            }
            Err(AdjustError::Unsupported(_)) => {}
            Err(_) => return, // invalid parameters: no-op, matching the 8-bit path
        }
    }
    let mut buf = PixelBuffer::new(canvas.w as u32, canvas.h as u32, 3);
    {
        let (r, rest) = buf.data.split_at_mut(n);
        let (g, b) = rest.split_at_mut(n);
        if serial() {
            for (i, p) in canvas.px.iter().enumerate() {
                r[i] = to_u8(p.r);
                g[i] = to_u8(p.g);
                b[i] = to_u8(p.b);
            }
        } else {
            r.par_iter_mut()
                .zip(g.par_iter_mut())
                .zip(b.par_iter_mut())
                .zip(canvas.px.par_iter())
                .for_each(|(((r, g), b), p)| {
                    *r = to_u8(p.r);
                    *g = to_u8(p.g);
                    *b = to_u8(p.b);
                });
        }
    }
    if pictura_adjust::apply_in_mode(adjustment, &mut buf, mode).is_err() {
        return; // invalid/unsupported parameters: no-op, never an error
    }
    let w = canvas.w;
    let ox = canvas.ox;
    let oy = canvas.oy;
    let x0 = canvas.x0();
    let x1 = canvas.x1();
    let y0 = canvas.y0();
    let y1 = canvas.y1();
    let clip = canvas.clip();
    let buf = &buf;
    for_each_row(canvas, y0, y1, |y, row, mut cover| {
        let base = (y - oy) as usize * w;
        for x in x0..x1 {
            // Source coverage is the backdrop's own alpha: an adjustment adds no
            // content where the backdrop is transparent.
            let local = (x - ox) as usize;
            let i = base + local;
            let backdrop_alpha = row[local].a;
            if backdrop_alpha <= 0.0 {
                continue;
            }
            let cs = [
                buf.data[i] as f32 / 255.0,
                buf.data[n + i] as f32 / 255.0,
                buf.data[2 * n + i] as f32 / 255.0,
            ];
            blend_into_row_ctx(
                row,
                cover.as_deref_mut(),
                ox,
                &gated,
                layer,
                doc,
                clip,
                Some(&gated_over),
                x,
                y,
                cs,
                backdrop_alpha,
            );
        }
    });
}

/// Apply `adjustment` to the canvas RGB at native precision through
/// `apply_native` on an `f32` sample store, returning the adjusted color per
/// pixel. `canvas` (the original backdrop) is left untouched so the layer gate
/// still sees it. Alpha is untouched.
fn apply_native_rgb(
    canvas: &Canvas,
    adjustment: &Adjustment,
    mode: ColorBalanceMode,
) -> Result<Vec<[f32; 3]>, AdjustError> {
    let n = canvas.w * canvas.h;
    let mut samples = Vec::with_capacity(n * 3);
    for p in &canvas.px {
        samples.push(p.r);
    }
    for p in &canvas.px {
        samples.push(p.g);
    }
    for p in &canvas.px {
        samples.push(p.b);
    }
    let mut store = Samples::F32(samples.into());
    pictura_adjust::apply_native_in_mode(adjustment, &mut store, canvas.w, canvas.h, 3, mode)?;
    let Samples::F32(v) = store else {
        return Err(AdjustError::InvalidParams(
            "native store changed type".into(),
        ));
    };
    Ok((0..n).map(|i| [v[i], v[n + i], v[2 * n + i]]).collect())
}

/// Gate the adjusted color through the layer's mask/opacity/blend, blending it
/// over the original backdrop still held in `canvas.px`.
fn gate_adjusted(
    canvas: &mut Canvas,
    layer: &Layer,
    doc: &Document,
    adjusted: &[[f32; 3]],
    ctx: &BlendCtx<'_>,
    over: Option<&BlendOverride>,
) {
    let w = canvas.w;
    let ox = canvas.ox;
    let oy = canvas.oy;
    let x0 = canvas.x0();
    let x1 = canvas.x1();
    let y0 = canvas.y0();
    let y1 = canvas.y1();
    let clip = canvas.clip();
    for_each_row(canvas, y0, y1, |y, row, mut cover| {
        let base = (y - oy) as usize * w;
        for x in x0..x1 {
            let local = (x - ox) as usize;
            let i = base + local;
            let backdrop_alpha = row[local].a;
            if backdrop_alpha <= 0.0 {
                continue;
            }
            blend_into_row_ctx(
                row,
                cover.as_deref_mut(),
                ox,
                ctx,
                layer,
                doc,
                clip,
                over,
                x,
                y,
                adjusted[i],
                backdrop_alpha,
            );
        }
    });
}

/// The document's composite at its recorded source depth: `Samples::U16` at 16
/// and `Samples::F32` at 32, in planar RGBA order with straight alpha clamped to
/// `[0, 1]`. `None` for a document with no recorded 16/32-bit source depth.
pub(crate) fn composite_native(doc: &Document) -> Option<Samples> {
    let depth = doc.source.depth()?;
    if !matches!(depth, BitDepth::Sixteen | BitDepth::ThirtyTwo) {
        return None;
    }
    let clip = PsdRect {
        top: 0,
        left: 0,
        bottom: doc.height.min(i32::MAX as u32) as i32,
        right: doc.width.min(i32::MAX as u32) as i32,
    };
    let plan = CompositePlan::build(doc, clip, None);
    let mut canvas = Canvas::new(doc.width as usize, doc.height as usize);
    composite_layers(&mut canvas, doc, &plan);
    Some(emit_native(&canvas, depth))
}

fn emit_native(canvas: &Canvas, depth: BitDepth) -> Samples {
    let n = canvas.w * canvas.h;
    match depth {
        BitDepth::Sixteen => {
            let mut out = vec![0u16; n * 4];
            for (i, p) in canvas.px.iter().enumerate() {
                out[i] = to_u16(p.r);
                out[n + i] = to_u16(p.g);
                out[2 * n + i] = to_u16(p.b);
                out[3 * n + i] = to_u16(p.a);
            }
            Samples::U16(out.into())
        }
        _ => {
            let mut out = vec![0f32; n * 4];
            for (i, p) in canvas.px.iter().enumerate() {
                out[i] = p.r;
                out[n + i] = p.g;
                out[2 * n + i] = p.b;
                out[3 * n + i] = p.a.clamp(0.0, 1.0);
            }
            Samples::F32(out.into())
        }
    }
}

fn to_u16(v: f32) -> u16 {
    (v.clamp(0.0, 1.0) * 65535.0).round() as u16
}

/// Bytes per sample for a native store; `None` for the 8-bit store, which the
/// refresh gate excludes.
fn sample_stride(samples: &Samples) -> Option<usize> {
    match samples {
        Samples::U16(_) => Some(2),
        Samples::F32(_) => Some(4),
        Samples::U8(_) => None,
    }
}

/// The document composite at its recorded 16/32-bit source depth, for a
/// full-precision reader such as the Histogram panel's uncached refresh (#515).
/// Same layout and gate as the composite a save re-emits.
pub fn native_composite_samples(doc: &Document) -> Option<Samples> {
    composite_native(doc)
}

/// Recompute a dirty high-depth document's composite at its source depth and
/// splice the native color planes into the retained source planes, so a save
/// re-emits native samples instead of widening the 8-bit working composite.
///
/// Returns `false` without mutation for a document outside the gate: no recorded
/// 16/32-bit source depth, a converted source mode (whose retained planes are
/// source-mode, not working RGB), no layers, or no retained source planes. Alpha
/// and extra planes, and `doc.channels`, are left untouched.
pub fn refresh_native_composite(doc: &mut Document) -> bool {
    refresh_native_composite_inner(doc, false)
}

/// Rebuild a real merged image from retained native layers after omission.
pub fn restore_native_composite(doc: &mut Document) -> bool {
    refresh_native_composite_inner(doc, true)
}

fn refresh_native_composite_inner(doc: &mut Document, restore: bool) -> bool {
    if !matches!(
        doc.source.depth(),
        Some(BitDepth::Sixteen | BitDepth::ThirtyTwo)
    ) || doc.source.mode().is_some()
        || doc.layers.is_empty()
    {
        return false;
    }
    let store = doc.source.planes().as_ref();
    if store.is_none() && !(restore && doc.retains_source_depth()) {
        return false;
    }
    let Some(native) = composite_native(doc) else {
        return false;
    };

    let plane = doc.width as usize * doc.height as usize;
    let color_channels = doc.mode.color_channels() as usize;
    if let Some(store) = store {
        let Some(sample_size) = sample_stride(&store.samples) else {
            return false;
        };
        let cut = color_channels * plane * sample_size;
        let mut bytes = store.samples.to_bytes();
        if bytes.len() < cut {
            return false;
        }
        bytes[..cut].copy_from_slice(&native.to_bytes()[..cut]);
        if matches!(doc.mode, ColorMode::Rgb | ColorMode::Grayscale)
            && doc.composite.signed_merged_alpha()
        {
            let alpha_end = cut + plane * sample_size;
            if bytes.len() >= alpha_end {
                let alpha_start = 3 * plane * sample_size;
                bytes[cut..alpha_end].copy_from_slice(
                    &native.to_bytes()[alpha_start..alpha_start + plane * sample_size],
                );
            }
        }
        doc.source
            .replace_samples(Samples::from_bytes(&bytes, store.depth))
            .expect("native refresh preserves source depth");
    } else {
        doc.source
            .replace_planes(Some(SourcePlanes {
                depth: doc.source.depth().expect("recorded native depth"),
                width: doc.width,
                height: doc.height,
                samples: native
                    .slice(0..color_channels * plane)
                    .expect("native color planes"),
            }))
            .expect("valid restored native composite");
    }

    let narrowed = native.narrow_to_u8();
    doc.composite
        .replace(if doc.mode == ColorMode::Rgb {
            PixelBuffer {
                width: doc.width,
                height: doc.height,
                channels: 4,
                data: narrowed.into(),
            }
        } else {
            let mut data = narrowed[..plane].to_vec();
            let alpha = doc.mode == ColorMode::Grayscale && doc.composite.signed_merged_alpha();
            if alpha {
                data.extend_from_slice(&narrowed[3 * plane..4 * plane]);
            }
            PixelBuffer {
                width: doc.width,
                height: doc.height,
                channels: color_channels as u8 + u8::from(alpha),
                data: data.into(),
            }
        })
        .expect("valid composite");
    true
}
