//! M6-C: destructive filter application to a pixel layer's color channels.
//!
//! See `openspec/specs/imaging/filter-application/spec.md`. The filter runs on channels
//! `0,1,2`, and on the transparency channel (`-1`) unless the layer is
//! transparency-locked. [`apply_filter_region`] bounds the work to a document
//! rectangle for viewport-sized previews.

mod configured_auto;

pub use configured_auto::apply_configured_auto_native;

use pictura_adjust::{Adjustment, ColorBalanceMode};
use pictura_core::{
    layer_pixel_locked, layer_transparency_locked, Coverage, Layer, PixelBuffer, PsdRect,
};
use pictura_filters::{Filter, FilterError};
use rayon::prelude::*;

#[cfg(feature = "gpu")]
fn apply_kernel_filter(
    filter: &Filter,
    buf: &mut PixelBuffer,
    gpu: bool,
) -> Result<(), FilterError> {
    crate::gpu_filter::apply_filter_active(filter, buf, gpu).map(|_| ())
}

#[cfg(not(feature = "gpu"))]
fn apply_kernel_filter(
    filter: &Filter,
    buf: &mut PixelBuffer,
    _gpu: bool,
) -> Result<(), FilterError> {
    pictura_filters::apply(filter, buf)
}

/// Apply a destructive `filter` to a pixel layer's color channels (0,1,2),
/// gated by an optional document-coordinate coverage `mask` (`None` = full
/// frame). An unlocked layer's transparency is filtered too; a transparency
/// lock preserves `-1` and leaves clear pixels untouched.
///
/// When `gpu_enabled` is set the filter runs through the GPU kernels when the
/// build carries them (`gpu_filter::apply_filter_active`, gated on the `gpu`
/// feature) and falls back to the CPU oracle otherwise.
pub fn apply_filter(
    layer: &mut Layer,
    filter: &Filter,
    mask: Option<&Coverage>,
    gpu_enabled: bool,
) -> Result<(), FilterError> {
    let region = layer.rect;
    apply_filter_region(layer, filter, mask, gpu_enabled, region)
}

/// As [`apply_filter`], but only over `region` (clamped to the layer rect).
///
/// A neighborhood filter reads up to its support outside `region`, where the
/// source is clamped as if the region were the whole layer. A preview that
/// passes a viewport-sized region expanded by a support-sized apron is correct
/// across the viewport and cheaper than filtering the whole layer.
pub fn apply_filter_region(
    layer: &mut Layer,
    filter: &Filter,
    mask: Option<&Coverage>,
    gpu_enabled: bool,
    region: PsdRect,
) -> Result<(), FilterError> {
    // A clipped Liquify mesh confines itself to the active selection's
    // bounding rectangle, which CS6 processes whole; the coverage mask would
    // narrow that to the selection's shape.
    let mask = match filter {
        Filter::Liquify { mesh } if mesh.clip().is_some() => None,
        _ => mask,
    };
    apply_op_region(
        layer,
        Op::Filter(filter, gpu_enabled),
        mask,
        region,
        None,
        ColorBalanceMode::Rgb,
    )
}

/// Apply a destructive Image > Adjustments `adjustment` to a pixel layer's
/// colour channels, gated by an optional coverage `mask`, over `region`
/// (clamped to the layer rect). Unlike a filter it leaves transparency alone,
/// and a transparency lock keeps clear pixels untouched.
pub fn apply_adjustment_region(
    layer: &mut Layer,
    adjustment: &Adjustment,
    mask: Option<&Coverage>,
    region: PsdRect,
) -> Result<(), FilterError> {
    apply_adjustment_region_in_mode(layer, adjustment, mask, region, None, ColorBalanceMode::Rgb)
}

/// As [`apply_adjustment_region`], with the document's CMYK state so a Channel
/// Mixer mixes ink values, and its visible mode so Color Balance maps into Lab
/// or CMYK. `None` / `Rgb` keep the RGB path.
pub fn apply_adjustment_region_in_mode(
    layer: &mut Layer,
    adjustment: &Adjustment,
    mask: Option<&Coverage>,
    region: PsdRect,
    cmyk: Option<&crate::channel_mixer_cmyk::CmykMix>,
    color_balance: ColorBalanceMode,
) -> Result<(), FilterError> {
    apply_op_region(
        layer,
        Op::Adjustment(adjustment),
        mask,
        region,
        cmyk,
        color_balance,
    )
}

/// Resolve retained storage and document-depth support for a local adjustment.
pub fn adjustment_native_target(
    doc: &pictura_core::Document,
    path: &str,
    adjustment: &Adjustment,
) -> Result<bool, FilterError> {
    if !local_shadows_highlights(adjustment) {
        return Ok(false);
    }
    use pictura_core::BitDepth;
    match crate::document_bit_depth(doc) {
        BitDepth::Eight => Ok(false),
        BitDepth::Sixteen => crate::apply_image_native(doc, path),
        _ => Err(FilterError::Unsupported(
            "Shadows/Highlights supports 8 and 16 bits per channel".into(),
        )),
    }
}

/// Apply in authoritative native storage when the document owns the planes.
pub fn apply_adjustment_region_with_native(
    layer: &mut Layer,
    adjustment: &Adjustment,
    mask: Option<&Coverage>,
    region: PsdRect,
    cmyk: Option<&crate::channel_mixer_cmyk::CmykMix>,
    mode: ColorBalanceMode,
    native: bool,
) -> Result<(), FilterError> {
    if native && local_shadows_highlights(adjustment) {
        return crate::shadow_highlight::apply_native_region(layer, adjustment, mask, region, mode);
    }
    apply_adjustment_region_in_mode(layer, adjustment, mask, region, cmyk, mode)
}

fn local_shadows_highlights(adjustment: &Adjustment) -> bool {
    matches!(adjustment, Adjustment::ShadowsHighlights(params) if params.local.is_some())
}

/// What [`apply_op_region`] runs on the working buffer.
#[derive(Clone, Copy)]
enum Op<'a> {
    Filter(&'a Filter, bool),
    Adjustment(&'a Adjustment),
}

fn apply_op_region(
    layer: &mut Layer,
    op: Op,
    mask: Option<&Coverage>,
    region: PsdRect,
    cmyk: Option<&crate::channel_mixer_cmyk::CmykMix>,
    color_balance: ColorBalanceMode,
) -> Result<(), FilterError> {
    if let (Op::Filter(..), Some(job)) = (op, pictura_core::job::current()) {
        let mut staged = layer.clone();
        apply_op_region_inner(&mut staged, op, mask, region, cmyk, color_balance)?;
        let original = job
            .commit_if_active(|| std::mem::replace(layer, staged))
            .map_err(|_| FilterError::Cancelled)?;
        drop(original);
        return Ok(());
    }
    apply_op_region_inner(layer, op, mask, region, cmyk, color_balance)
}

fn apply_op_region_inner(
    layer: &mut Layer,
    op: Op,
    mask: Option<&Coverage>,
    region: PsdRect,
    cmyk: Option<&crate::channel_mixer_cmyk::CmykMix>,
    color_balance: ColorBalanceMode,
) -> Result<(), FilterError> {
    let cancellable = matches!(op, Op::Filter(..));
    if cancellable {
        check_cancel()?;
    }
    let lrect = layer.rect;
    // A lock outranks the empty-rect no-op: a locked layer must refuse the
    // filter, not report a successful no-op (#1208).
    if layer_pixel_locked(layer) {
        return Err(FilterError::Locked);
    }
    if lrect.width() <= 0 || lrect.height() <= 0 {
        return Ok(());
    }
    let Some(clip) = region.intersect(lrect) else {
        return Ok(());
    };
    let local = matches!(op, Op::Adjustment(adjustment) if local_shadows_highlights(adjustment));
    let source = if local { lrect } else { clip };
    let sw = source.width() as usize;
    let sh = source.height() as usize;
    let sx = (source.left - lrect.left) as usize;
    let sy = (source.top - lrect.top) as usize;
    let lw = lrect.width() as usize;
    let full_n = lw * lrect.height() as usize;
    let cw = clip.width() as usize;
    let ch = clip.height() as usize;
    let n = cw * ch;
    let ox = (clip.left - lrect.left) as usize;
    let oy = (clip.top - lrect.top) as usize;

    // Validate the layer's full color planes (data length == layer w*h).
    let c0 = channel_plane(layer, 0)
        .ok_or_else(|| FilterError::InvalidParams("layer is missing color channel 0".into()))?;
    if c0.len() != full_n {
        return Err(FilterError::InvalidParams(format!(
            "channel 0 has {} samples, expected {full_n}",
            c0.len()
        )));
    }
    // A Grayscale layer carries only channel 0; a color layer carries all three.
    // A mix (one of 1/2 present) is malformed and refused, as before.
    let grayscale = match (channel_plane(layer, 1), channel_plane(layer, 2)) {
        (Some(c1), Some(c2)) => {
            for (id, data) in [(1, c1), (2, c2)] {
                if data.len() != full_n {
                    return Err(FilterError::InvalidParams(format!(
                        "channel {id} has {} samples, expected {full_n}",
                        data.len()
                    )));
                }
            }
            false
        }
        (None, None) => true,
        _ => {
            return Err(FilterError::InvalidParams(
                "layer is missing a color channel".into(),
            ));
        }
    };

    // Crop the clip out of the layer into a clip-sized working buffer. The
    // layer's transparency is folded in as a fourth plane whenever the op can
    // touch it (a filter on an unlocked layer that has alpha), so each kernel
    // receives the alpha plane and decides it: a moving kernel filters it with
    // the colour, a value kernel leaves it bit-identical. There is no second
    // pass and no call-site allowlist — the plane counts and write-backs below
    // are the whole protocol.
    if cancellable {
        check_render_checkpoint("extract", 0)?;
    }
    let job = if cancellable {
        pictura_core::job::current()
    } else {
        None
    };
    let alpha_locked = layer_transparency_locked(layer);
    let alpha_original: Option<Vec<u8>> = channel_plane(layer, -1)
        .map(|data| -> Result<Vec<u8>, FilterError> {
            let mut crop = filter_zeros(n, job.as_ref(), "alpha-allocate")?;
            crop.par_chunks_mut(cw)
                .enumerate()
                .try_for_each(|(row, out)| {
                    if job.as_ref().is_some_and(|job| job.cancelled()) {
                        return Err(FilterError::Cancelled);
                    }
                    let from = (oy + row) * lw + ox;
                    for (offset, dst) in out.chunks_mut(4096).enumerate() {
                        if job.as_ref().is_some_and(|job| job.cancelled()) {
                            return Err(FilterError::Cancelled);
                        }
                        data.read_into(from + offset * 4096, dst);
                    }
                    Ok(())
                })?;
            Ok(crop)
        })
        .transpose()?;
    let fold_alpha = matches!(op, Op::Filter(..)) && !alpha_locked && alpha_original.is_some();
    let sources: [&pictura_core::Plane<u8>; 3] = if grayscale {
        [c0, c0, c0]
    } else {
        [
            c0,
            channel_plane(layer, 1).unwrap(),
            channel_plane(layer, 2).unwrap(),
        ]
    };
    let channels = if fold_alpha { 4 } else { 3 };
    let mut buf = PixelBuffer {
        width: sw as u32,
        height: sh as u32,
        channels,
        data: filter_zeros(
            sw * sh * usize::from(channels),
            job.as_ref(),
            "buffer-allocate",
        )?
        .into(),
    };
    buf.data
        .as_mut_slice()
        .par_chunks_mut(sw)
        .enumerate()
        .try_for_each(|(i, row)| {
            if render_checkpoint(job.as_ref(), "extract-tile", i as u64) {
                return Err(FilterError::Cancelled);
            }
            let r = i % sh;
            let from = (sy + r) * lw + sx;
            if i / sh < 3 {
                for (offset, dst) in row.chunks_mut(4096).enumerate() {
                    if job.as_ref().is_some_and(|job| job.cancelled()) {
                        return Err(FilterError::Cancelled);
                    }
                    sources[i / sh].read_into(from + offset * 4096, dst);
                }
            } else {
                let src = &alpha_original.as_ref().expect("folded")[r * cw..(r + 1) * cw];
                for (dst, src) in row.chunks_mut(4096).zip(src.chunks(4096)) {
                    if job.as_ref().is_some_and(|job| job.cancelled()) {
                        return Err(FilterError::Cancelled);
                    }
                    dst.copy_from_slice(src);
                }
            }
            Ok(())
        })?;

    if cancellable {
        check_cancel()?;
    }
    // A transparency lock preserves the alpha plane exactly and leaves fully
    // transparent pixels untouched; only opaque pixels take the filter colour.
    // Without a mask or a transparency lock every pixel takes the filtered
    // value whole, so the pre-filter copy is kept only for the blend.
    let crop_to_clip = |buffer: PixelBuffer| -> Result<PixelBuffer, FilterError> {
        if source == clip {
            return Ok(buffer);
        }
        let left = (clip.left - source.left) as usize;
        let top = (clip.top - source.top) as usize;
        let mut cropped = PixelBuffer {
            width: cw as u32,
            height: ch as u32,
            channels: buffer.channels,
            data: filter_zeros(
                cw * ch * usize::from(buffer.channels),
                job.as_ref(),
                "crop-allocate",
            )?
            .into(),
        };
        for (i, row) in cropped.data.as_mut_slice().chunks_exact_mut(cw).enumerate() {
            let from = (i / ch) * sw * sh + (top + i % ch) * sw + left;
            for (dst, src) in row
                .chunks_mut(4096)
                .zip(buffer.data[from..from + cw].chunks(4096))
            {
                if job.as_ref().is_some_and(|job| job.cancelled()) {
                    return Err(FilterError::Cancelled);
                }
                dst.copy_from_slice(src);
            }
        }
        Ok(cropped)
    };
    let orig = if mask.is_some() || alpha_locked {
        Some(crop_to_clip(buf.clone())?)
    } else {
        None
    };
    // Auto's histograms count only selected pixels. The coverage plane is in
    // clip coordinates; any nonzero coverage selects the pixel.
    let coverage_plane = if !local && matches!(op, Op::Adjustment(..)) {
        mask.map(|mask| {
            let mut plane = vec![0u8; n];
            plane.par_chunks_mut(cw).enumerate().for_each(|(y, row)| {
                coverage_row(Some(mask), clip.left, clip.top + y as i32, row);
            });
            plane
        })
    } else {
        None
    };
    match op {
        Op::Filter(filter, gpu_enabled) => {
            let gpu = gpu_enabled && !filter.cpu_outruns_gpu();
            apply_kernel_filter(filter, &mut buf, gpu)?;
        }
        Op::Adjustment(adjustment) => {
            let ink = match (cmyk, adjustment) {
                (Some(mix), Adjustment::ChannelMixer(params)) if !params.monochrome => Some(mix),
                _ => None,
            };
            if let (Some(mix), Adjustment::ChannelMixer(params)) = (ink, adjustment) {
                if !crate::channel_mixer_cmyk::apply_planes(&mut buf, params, mix) {
                    return Ok(());
                }
            } else if let Adjustment::BrightnessContrast(params) = adjustment {
                // Legacy pivots on the whole target's mean, not this section's,
                // so a preview of part of the layer matches the commit.
                let pivot = if params.use_legacy {
                    legacy_pivot(
                        [
                            sources[0].as_slice(),
                            sources[1].as_slice(),
                            sources[2].as_slice(),
                        ],
                        lrect,
                        mask,
                        channel_plane(layer, -1).map(|alpha| alpha.as_slice()),
                    )
                } else {
                    128
                };
                pictura_adjust::apply_brightness_contrast_with_pivot(params, &mut buf, pivot)
                    .map_err(|error| FilterError::InvalidParams(error.to_string()))?
            } else {
                pictura_adjust::apply_with_coverage_in_mode(
                    adjustment,
                    &mut buf,
                    coverage_plane.as_deref(),
                    if local && grayscale {
                        ColorBalanceMode::Grayscale
                    } else {
                        color_balance
                    },
                )
                .map_err(|error| FilterError::InvalidParams(error.to_string()))?
            }
        }
    }

    if cancellable {
        check_cancel()?;
    }
    let buf = crop_to_clip(buf)?;
    let at = Placement {
        lw,
        ox,
        oy,
        cw,
        left: clip.left,
        top: clip.top,
    };
    // A Grayscale result is a single plane; a color result has all three.
    let write_planes: &[i16] = if grayscale { &[0] } else { &[0, 1, 2] };
    for &c in write_planes {
        let plane = c as usize * n;
        let blend = orig.as_ref().map(|orig| Blend {
            source: &orig.data[plane..plane + n],
            mask,
            keep_clear: if alpha_locked {
                alpha_original.as_deref()
            } else {
                None
            },
        });
        if let Some(job) = job.as_ref() {
            let out = channel_plane_mut(layer, c).expect("channel presence validated above");
            write_back_tiled(out, &buf.data[plane..plane + n], blend, at, job)?;
        } else {
            let out = channel_mut(layer, c).expect("channel presence validated above");
            write_back(out, &buf.data[plane..plane + n], blend, at, None);
        }
        if cancellable {
            check_cancel()?;
        }
    }

    // Write the transparency the kernel left in the fourth plane (unlocked
    // layers that had alpha; a value kernel leaves the plane bit-identical, so
    // this is a no-op write for those).
    if let (Some(source), true) = (alpha_original.as_ref(), fold_alpha) {
        let blend = mask.is_some().then_some(Blend {
            source,
            mask,
            keep_clear: None,
        });
        if let Some(job) = job.as_ref() {
            let out = channel_plane_mut(layer, -1).expect("alpha presence checked above");
            write_back_tiled(out, &buf.data[3 * n..4 * n], blend, at, job)?;
        } else {
            let out = channel_mut(layer, -1).expect("alpha presence checked above");
            write_back(out, &buf.data[3 * n..4 * n], blend, at, None);
        }
        if cancellable {
            check_cancel()?;
        }
    }
    if cancellable {
        check_cancel()?;
    }
    Ok(())
}

/// Where a clip-sized result lands in a layer-wide plane: the layer width,
/// the clip's offset and width inside the layer, and its document origin.
#[derive(Clone, Copy)]
struct Placement {
    lw: usize,
    ox: usize,
    oy: usize,
    cw: usize,
    left: i32,
    top: i32,
}

/// How [`write_back`] mixes a filtered plane into the layer: each pixel moves
/// from `source` toward the filtered value by the `mask` coverage, and pixels
/// clear in `keep_clear` (a transparency-locked alpha crop) keep their value.
#[derive(Clone, Copy)]
struct Blend<'a> {
    source: &'a [u8],
    mask: Option<&'a Coverage>,
    keep_clear: Option<&'a [u8]>,
}

/// Write the clip-sized `filtered` plane into the layer-wide `out`, row-parallel.
/// Without a `blend` every pixel takes the filtered value, which is what the
/// blend yields at full coverage.
fn write_back(
    out: &mut [u8],
    filtered: &[u8],
    blend: Option<Blend>,
    at: Placement,
    job: Option<&std::sync::Arc<pictura_core::job::JobProgress>>,
) {
    let Placement {
        lw,
        ox,
        oy,
        cw,
        left,
        top,
    } = at;
    let rows = filtered.len() / cw;
    let completed = std::sync::atomic::AtomicU64::new(0);
    out[oy * lw..(oy + rows) * lw]
        .par_chunks_mut(lw)
        .enumerate()
        .for_each(|(ly, row)| {
            let done = completed.load(std::sync::atomic::Ordering::Relaxed);
            if (done > 0 && render_checkpoint(job, "writeback-after-row", done))
                || (blend.is_some() && render_checkpoint(job, "mask-blend", done))
                || job.is_some_and(|job| job.cancelled())
            {
                return;
            }
            let dst = &mut row[ox..ox + cw];
            let src = &filtered[ly * cw..(ly + 1) * cw];
            let Some(blend) = blend else {
                for (dst, src) in dst.chunks_mut(1024).zip(src.chunks(1024)) {
                    if job.is_some_and(|job| job.cancelled()) {
                        return;
                    }
                    dst.copy_from_slice(src);
                }
                if job.is_some() {
                    completed.fetch_add(1, std::sync::atomic::Ordering::Relaxed);
                }
                return;
            };
            let mut covs = vec![0u8; cw];
            coverage_row(blend.mask, left, top + ly as i32, &mut covs);
            for lx in 0..cw {
                if lx.is_multiple_of(1024) && job.is_some_and(|job| job.cancelled()) {
                    return;
                }
                let i = ly * cw + lx;
                if blend.keep_clear.is_some_and(|a| a[i] == 0) {
                    continue;
                }
                let cov = covs[lx];
                if cov == 0 {
                    continue;
                }
                let o = blend.source[i] as f64;
                let f = src[lx] as f64;
                dst[lx] = (o + (f - o) * cov as f64 / 255.0).round().clamp(0.0, 255.0) as u8;
            }
            if job.is_some() {
                completed.fetch_add(1, std::sync::atomic::Ordering::Relaxed);
            }
        });
}

fn channel_plane(layer: &Layer, id: i16) -> Option<&pictura_core::Plane<u8>> {
    layer
        .channels()
        .iter()
        .find(|c| c.id == id)
        .map(|c| &c.data)
}

fn channel_plane_mut(layer: &mut Layer, id: i16) -> Option<&mut pictura_core::Plane<u8>> {
    layer
        .channels_mut()
        .iter_mut()
        .find(|c| c.id == id)
        .map(|c| &mut c.data)
}

fn write_back_tiled(
    out: &mut pictura_core::Plane<u8>,
    filtered: &[u8],
    blend: Option<Blend>,
    at: Placement,
    job: &std::sync::Arc<pictura_core::job::JobProgress>,
) -> Result<(), FilterError> {
    let height = out.len() / at.lw;
    out.tile_cancellable_with_progress(
        at.lw,
        height,
        || job.cancelled(),
        |copied| render_checkpoint(Some(job), "writeback-tile", copied as u64),
    )
    .ok_or(FilterError::Cancelled)?;
    let mut row = vec![0u8; 1024];
    let mut coverage = vec![0u8; 1024];
    let rows = filtered.len() / at.cw;
    let observe_mask = blend.is_some_and(|blend| blend.mask.is_some())
        && pictura_core::job::profile::observing(job, "mask-blend");
    for y in 0..rows {
        let mut fractional = false;
        if y > 0
            && (render_checkpoint(Some(job), "writeback-after-row", y as u64)
                || (blend.is_some() && render_checkpoint(Some(job), "mask-blend", y as u64)))
            || job.cancelled()
        {
            return Err(FilterError::Cancelled);
        }
        for x in (0..at.cw).step_by(row.len()) {
            if job.cancelled() {
                return Err(FilterError::Cancelled);
            }
            let count = (at.cw - x).min(row.len());
            let start = y * at.cw + x;
            let target = &mut row[..count];
            if let Some(blend) = blend {
                out.read_into((at.oy + y) * at.lw + at.ox + x, target);
                coverage_row(
                    blend.mask,
                    at.left + x as i32,
                    at.top + y as i32,
                    &mut coverage[..count],
                );
                for i in 0..count {
                    let index = start + i;
                    if blend.keep_clear.is_some_and(|alpha| alpha[index] == 0) {
                        continue;
                    }
                    let cov = coverage[i];
                    if cov != 0 {
                        fractional |= observe_mask && cov < 255;
                        let original = blend.source[index] as f64;
                        target[i] = (original
                            + (filtered[index] as f64 - original) * cov as f64 / 255.0)
                            .round()
                            .clamp(0.0, 255.0) as u8;
                    }
                }
            } else {
                target.copy_from_slice(&filtered[start..start + count]);
            }
            out.write_rect_from(
                at.ox + x..at.ox + x + count,
                at.oy + y..at.oy + y + 1,
                at.lw,
                target,
            );
        }
        if fractional {
            pictura_core::job::profile::checkpoint(job, "mask-blend", (y + 1) as u64);
        }
    }
    Ok(())
}

fn channel_mut(layer: &mut Layer, id: i16) -> Option<&mut [u8]> {
    layer
        .channels_mut()
        .iter_mut()
        .find(|c| c.id == id)
        .map(|c| c.data.as_mut_slice())
}

/// Coverage of an optional editing constraint at a document pixel.
pub(crate) fn coverage(mask: Option<&Coverage>, x: i32, y: i32) -> u8 {
    mask.map_or(255, |mask| mask.sample(x, y))
}

/// Legacy Brightness/Contrast's pivot over the layer's selected pixels,
/// skipping fully transparent ones. Summed by rows, so a live preview with a
/// selection allocates one row of coverage per row, not a layer-sized plane.
fn legacy_pivot(
    planes: [&[u8]; 3],
    lrect: PsdRect,
    mask: Option<&Coverage>,
    alpha: Option<&[u8]>,
) -> u8 {
    let lw = lrect.width() as usize;
    let (sum, count) = (0..lrect.height() as usize)
        .into_par_iter()
        .map(|y| {
            let row = y * lw..(y + 1) * lw;
            let coverage = mask.map(|mask| {
                let mut out = vec![0u8; lw];
                coverage_row(Some(mask), lrect.left, lrect.top + y as i32, &mut out);
                out
            });
            let alpha = alpha.map(|a| &a[row.clone()]);
            // ponytail: Photoshop's weighting of transparent or partly selected
            // pixels is unmeasured; any coverage and any alpha count the pixel whole.
            pictura_adjust::luma_sum(
                &planes[0][row.clone()],
                &planes[1][row.clone()],
                &planes[2][row],
                |x| coverage.as_ref().is_none_or(|c| c[x] != 0) && alpha.is_none_or(|a| a[x] != 0),
            )
        })
        .reduce(|| (0, 0), |a, b| (a.0 + b.0, a.1 + b.1));
    pictura_adjust::pivot_from_luma_sum((sum, count))
}

pub(crate) fn coverage_row(mask: Option<&Coverage>, left: i32, y: i32, out: &mut [u8]) {
    match mask {
        Some(mask) => mask.read_row(left, y, out),
        None => out.fill(255),
    }
}

fn filter_zeros(
    len: usize,
    job: Option<&std::sync::Arc<pictura_core::job::JobProgress>>,
    stage: &'static str,
) -> Result<Vec<u8>, FilterError> {
    if job.is_none() {
        return Ok(vec![0; len]);
    }
    let mut out = Vec::with_capacity(len);
    while out.len() < len {
        if (!out.is_empty() && render_checkpoint(job, stage, out.len() as u64))
            || job.is_some_and(|job| job.cancelled())
        {
            return Err(FilterError::Cancelled);
        }
        out.resize(out.len().saturating_add(4096).min(len), 0);
    }
    Ok(out)
}

fn check_cancel() -> Result<(), FilterError> {
    if pictura_core::job::current().is_some_and(|job| job.cancelled()) {
        return Err(FilterError::Cancelled);
    }
    Ok(())
}

fn check_render_checkpoint(stage: &'static str, completed: u64) -> Result<(), FilterError> {
    let job = pictura_core::job::current();
    if render_checkpoint(job.as_ref(), stage, completed) {
        return Err(FilterError::Cancelled);
    }
    Ok(())
}

fn render_checkpoint(
    job: Option<&std::sync::Arc<pictura_core::job::JobProgress>>,
    stage: &'static str,
    completed: u64,
) -> bool {
    #[cfg(test)]
    if let Some(job) = job {
        return cancel_test_support::checkpoint(job, stage, completed);
    }
    #[cfg(not(test))]
    let _ = (stage, completed);
    job.is_some_and(|job| job.cancelled())
}

#[cfg(test)]
pub(crate) mod cancel_test_support;

#[cfg(test)]
use pictura_core::LayerMask;

#[cfg(test)]
mod tests;
