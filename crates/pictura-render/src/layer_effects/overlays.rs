//! Object-based overlay layer effects: `SoFi` Color Overlay, `GrFl` Gradient
//! Overlay and `patternFill` Pattern Overlay.
//!
//! An overlay fills the layer's own content coverage with a source colour,
//! composited **above** the layer content. The masked content matte `M` supplies
//! the coverage and the source alpha is `M · source_alpha · opacity/100`, with
//! the overlay's own blend mode.
//!
//! ponytail: the effect object class ids are `SoFi`/`GrFl`/`patternFill`, not
//! the `SoCo`/`PtFl` fill-layer ids (two independent implementations agree).
//! Gradient `Ofst`, noise and CS6 `Dither` are not modelled; pattern `Angl`
//! rotation is decoded but not applied; the unaligned gradient buffer is
//! canvas-sized; the exact inter-effect order among the overlays and
//! Stroke is not modelled.

use pictura_adjust::{GradientFillParams, GradientKind, GradientStop, PatternFillParams};
use pictura_codec::DescValue;
use pictura_core::{BlendMode, Document, Layer, PsdRect};
use rayon::prelude::*;

use crate::composite::desc_item;

use super::apply_mask;
use super::planes::{EffectPass, PassWriter};
use super::BuildRegion;
use super::{
    bool_or, clamp_finite, content_matte, effect_blend_mode, effect_source_rect, num_clamped,
    num_or, rect_empty, MAX_OPACITY,
};

/// The typed color overlay decoded from a layer's `lfx2` block.
#[derive(Debug, Clone, PartialEq)]
pub struct ColorOverlay {
    pub enabled: bool,
    pub present: bool,
    pub blend_mode: BlendMode,
    /// Red, green, blue on the `0..=255` scale; default red `(inferred)`.
    pub color: [u8; 3],
    /// Percent, `0..=100`.
    pub opacity: f32,
}

/// The typed gradient overlay decoded from a layer's `lfx2` block.
#[derive(Debug, Clone, PartialEq)]
pub struct GradientOverlay {
    pub enabled: bool,
    pub present: bool,
    pub blend_mode: BlendMode,
    /// Percent, `0..=100`.
    pub opacity: f32,
    pub stops: Vec<GradientStop>,
    pub reverse: bool,
    pub kind: GradientKind,
    pub angle_deg: f32,
    /// Percent.
    pub scale: f32,
    pub align_with_layer: bool,
}

/// The typed pattern overlay decoded from a layer's `lfx2` block.
#[derive(Debug, Clone, PartialEq)]
pub struct PatternOverlay {
    pub enabled: bool,
    pub present: bool,
    pub blend_mode: BlendMode,
    /// Percent, `0..=100`.
    pub opacity: f32,
    pub pattern_id: String,
    /// Percent.
    pub scale: f32,
    /// Decoded for symmetry; not applied.
    pub angle_deg: f32,
    pub align_with_layer: bool,
    /// The optional `phase` `Pnt ` tile origin, default `(0, 0)`.
    pub origin: (i32, i32),
}

/// Read a layer's effects block into its top-level descriptor object.
fn read_effect(layer: &Layer) -> Option<DescValue> {
    super::block::read_effects_object(layer)
}

/// The effect object under `key` whose class id is `class_id`; a missing or
/// wrongly-classed object is `None`.
fn effect_object<'a>(top: &'a DescValue, key: &[u8], class_id: &[u8]) -> Option<&'a DescValue> {
    let value = desc_item(top, key)?;
    let DescValue::Object { class_id: id, .. } = value else {
        return None;
    };
    (id.as_slice() == class_id).then_some(value)
}

/// The blend mode stored in `Md  ` (typeID `BlnM`); absent or an unknown value
/// is `Normal`, a wrong typeID or wrong-typed item rejects.
fn decode_blend_mode(obj: &DescValue) -> Option<BlendMode> {
    match desc_item(obj, b"Md  ") {
        None => Some(BlendMode::Normal),
        Some(DescValue::Enum { kind, value }) if kind.as_slice() == b"BlnM" => {
            Some(effect_blend_mode(value, BlendMode::Normal))
        }
        Some(_) => None,
    }
}

/// The four fields every overlay shares: `enab`, `present`, `Md  ` and `Opct`.
fn common(obj: &DescValue) -> Option<(bool, bool, BlendMode, f32)> {
    Some((
        bool_or(obj, b"enab", false)?,
        bool_or(obj, b"present", false)?,
        decode_blend_mode(obj)?,
        num_clamped(obj, b"Opct", 100.0, 0.0, MAX_OPACITY)?,
    ))
}

/// Decode a layer's `lfx2` Color Overlay (`SoFi`). Missing keys default to
/// `Normal`, red and opacity 100; malformed input is `None`. Never panics.
pub fn decode_color_overlay(layer: &Layer) -> Option<ColorOverlay> {
    let top = read_effect(layer)?;
    let obj = effect_object(&top, b"SoFi", b"SoFi")?;
    decode_color_overlay_object(obj)
}

pub(super) fn decode_color_overlay_object(obj: &DescValue) -> Option<ColorOverlay> {
    let DescValue::Object { class_id, .. } = obj else {
        return None;
    };
    if class_id.as_slice() != b"SoFi" {
        return None;
    }
    let (enabled, present, blend_mode, opacity) = common(obj)?;
    let color = match desc_item(obj, b"Clr ") {
        None => [255, 0, 0],
        Some(value) => super::decode_color(value)?,
    };
    Some(ColorOverlay {
        enabled,
        present,
        blend_mode,
        color,
        opacity,
    })
}

/// Decode a layer's `lfx2` Gradient Overlay (`GrFl`). The gradient fields are
/// decoded by the reused `fill::gradient_params_from_desc`; an absent `Angl`
/// defaults to 0 and an absent `Type` to `Linear` (the reference's defaults, which
/// the strict `GdFl` helper does not supply). Missing `Rvrs`, `Scl `, `Algn`,
/// `Md  ` and `Opct` likewise take the reference defaults. Malformed input is
/// `None`. Never panics.
pub fn decode_gradient_overlay(layer: &Layer) -> Option<GradientOverlay> {
    let top = read_effect(layer)?;
    let obj = effect_object(&top, b"GrFl", b"GrFl")?;
    decode_gradient_overlay_object(obj)
}

pub(super) fn decode_gradient_overlay_object(obj: &DescValue) -> Option<GradientOverlay> {
    let DescValue::Object { class_id, .. } = obj else {
        return None;
    };
    if class_id.as_slice() != b"GrFl" {
        return None;
    }
    let (enabled, present, blend_mode, opacity) = common(obj)?;
    let params = crate::fill::gradient_params_from_desc(&super::with_gradient_defaults(obj))?;
    Some(GradientOverlay {
        enabled,
        present,
        blend_mode,
        opacity,
        stops: params.stops,
        reverse: params.reverse,
        kind: params.kind,
        angle_deg: params.angle_deg,
        scale: params.scale,
        align_with_layer: bool_or(obj, b"Algn", true)?,
    })
}

/// Decode a layer's `lfx2` Pattern Overlay (`patternFill`). The pattern fields
/// are decoded by the reused `fill::pattern_params_from_desc`; `Angl` is
/// decoded for symmetry but not applied, and the optional `phase` origin is
/// carried for the render path. Missing `Scl `, `Algn`, `Md  ` and `Opct` take
/// the reference defaults. Malformed input is `None`. Never panics.
pub fn decode_pattern_overlay(layer: &Layer) -> Option<PatternOverlay> {
    let top = read_effect(layer)?;
    let obj = effect_object(&top, b"patternFill", b"patternFill")?;
    let (enabled, present, blend_mode, opacity) = common(obj)?;
    let params = crate::fill::pattern_params_from_desc(obj)?;
    Some(PatternOverlay {
        enabled,
        present,
        blend_mode,
        opacity,
        pattern_id: params.pattern_id,
        scale: params.scale,
        angle_deg: num_or(obj, b"Angl", 0.0)?,
        align_with_layer: params.link_with_layer,
        origin: params.origin,
    })
}

/// A canvas region `(x0, y0, x1, y1)`.
type Region = (i32, i32, i32, i32);

/// The content region, its masked coverage matte, and the clamped opacity.
type Coverage = (Region, Vec<f32>, f32);

fn coverage(
    layer: &Layer,
    doc: &Document,
    opacity: f32,
    build: BuildRegion,
    fill: Option<&pictura_core::FillContent>,
) -> Option<Coverage> {
    let (w, h) = (
        doc.width.min(i32::MAX as u32) as i32,
        doc.height.min(i32::MAX as u32) as i32,
    );
    if w == 0 || h == 0 {
        return None;
    }
    let region = effect_source_rect(layer, w, h);
    if rect_empty(region) {
        return None;
    }
    let region = build.output_tuple(region)?;
    let opacity = clamp_finite(opacity, MAX_OPACITY) / 100.0;
    if opacity == 0.0 {
        return None;
    }
    let (x0, y0, x1, _) = region;
    let rw = (x1 - x0) as usize;
    let mut matte = content_matte(layer, doc, region, fill);
    if super::job_cancelled() {
        return None;
    }
    apply_mask(&mut matte, rw, x0, y0, layer, build.mask_clip);
    if super::job_cancelled() {
        return None;
    }
    if super::matte_empty(&matte) {
        return None;
    }
    Some((region, matte, opacity))
}

pub(super) fn build_color_overlay(
    layer: &Layer,
    doc: &Document,
    overlay: &ColorOverlay,
    build: BuildRegion,
    fill: Option<&pictura_core::FillContent>,
) -> Vec<EffectPass> {
    let Some((region, matte, opacity)) = coverage(layer, doc, overlay.opacity, build, fill) else {
        return Vec::new();
    };
    let (x0, y0, x1, y1) = region;
    let w = (x1 - x0) as usize;
    let color = [
        overlay.color[0] as f32 / 255.0,
        overlay.color[1] as f32 / 255.0,
        overlay.color[2] as f32 / 255.0,
    ];
    if super::job_cancelled() {
        return Vec::new();
    }
    let rect = PsdRect {
        top: y0,
        left: x0,
        bottom: y1,
        right: x1,
    };
    let job = pictura_core::job::current();
    let mut writer = PassWriter::constant(rect, overlay.blend_mode, color);
    writer
        .alpha_mut()
        .par_chunks_mut(w)
        .enumerate()
        .for_each(|(row, out)| {
            if job.as_ref().is_some_and(|job| job.cancelled()) {
                return;
            }
            for (col, value) in out.iter_mut().enumerate() {
                let m = matte[row * w + col];
                if m > 0.0 {
                    *value = m * opacity;
                }
            }
        });
    if job.as_ref().is_some_and(|job| job.cancelled()) {
        return Vec::new();
    }
    vec![writer.finish()]
}

pub(super) fn build_gradient_overlay(
    layer: &Layer,
    doc: &Document,
    overlay: &GradientOverlay,
    build: BuildRegion,
    fill: Option<&pictura_core::FillContent>,
) -> Vec<EffectPass> {
    let Some((region, matte, opacity)) = coverage(layer, doc, overlay.opacity, build, fill) else {
        return Vec::new();
    };
    let params = GradientFillParams {
        stops: overlay.stops.clone(),
        reverse: overlay.reverse,
        kind: overlay.kind,
        angle_deg: overlay.angle_deg,
        scale: overlay.scale,
    };
    let (gw, gh, left, top) = if overlay.align_with_layer {
        (
            layer.rect.width(),
            layer.rect.height(),
            layer.rect.left,
            layer.rect.top,
        )
    } else {
        (
            doc.width.min(i32::MAX as u32) as i32,
            doc.height.min(i32::MAX as u32) as i32,
            0,
            0,
        )
    };
    if gw <= 0 || gh <= 0 {
        return Vec::new();
    }
    let (x0, y0, x1, y1) = region;
    let Some(grad) = crate::fill::gradient_rgba_region_cancellable(
        gw,
        gh,
        (x0 - left, y0 - top, x1 - left, y1 - top),
        &params,
    ) else {
        return Vec::new();
    };
    let rect = PsdRect {
        top: y0,
        left: x0,
        bottom: y1,
        right: x1,
    };
    let job = pictura_core::job::current();
    let mut writer = PassWriter::per_pixel(rect, overlay.blend_mode);
    let Some((alpha, [red, green, blue], width)) = writer.per_pixel_rows_mut() else {
        return Vec::new();
    };
    alpha
        .par_chunks_mut(width)
        .zip(red.par_chunks_mut(width))
        .zip(green.par_chunks_mut(width))
        .zip(blue.par_chunks_mut(width))
        .enumerate()
        .for_each(|(row, (((alpha_row, red_row), green_row), blue_row))| {
            if job.as_ref().is_some_and(|job| job.cancelled()) {
                return;
            }
            for col in 0..width {
                if col.is_multiple_of(256) && job.as_ref().is_some_and(|job| job.cancelled()) {
                    return;
                }
                let m = matte[row * width + col];
                if m <= 0.0 {
                    continue;
                }
                // The sample is in range for both rects; the guard makes a craft
                // struct's non-finite `scale` (an all-zero gradient) a bounded no-op.
                let Some(c) = grad.get(row * width + col) else {
                    continue;
                };
                let a = m * opacity;
                if a > 0.0 {
                    alpha_row[col] = a;
                    red_row[col] = c[0];
                    green_row[col] = c[1];
                    blue_row[col] = c[2];
                }
            }
        });
    if job.as_ref().is_some_and(|job| job.cancelled()) {
        return Vec::new();
    }
    vec![writer.finish()]
}

pub(super) fn build_pattern_overlay(
    layer: &Layer,
    doc: &Document,
    overlay: &PatternOverlay,
    build: BuildRegion,
    fill: Option<&pictura_core::FillContent>,
) -> Vec<EffectPass> {
    let Some((region, matte, opacity)) = coverage(layer, doc, overlay.opacity, build, fill) else {
        return Vec::new();
    };
    let (lw, lh) = (layer.rect.width(), layer.rect.height());
    if lw <= 0 || lh <= 0 {
        return Vec::new();
    }
    let origin = overlay.origin;
    let params = PatternFillParams {
        pattern_id: overlay.pattern_id.clone(),
        scale: overlay.scale,
        link_with_layer: overlay.align_with_layer,
        origin,
    };
    let patterns = pictura_codec::decode_patterns(doc);
    let (x0, y0, x1, y1) = region;
    let Some(tile) = crate::fill::pattern_tile_region_cancellable(
        &patterns,
        &params,
        (layer.rect.left, layer.rect.top),
        (x0, y0, x1, y1),
    ) else {
        return Vec::new();
    };
    let rect = PsdRect {
        top: y0,
        left: x0,
        bottom: y1,
        right: x1,
    };
    let job = pictura_core::job::current();
    let mut writer = PassWriter::per_pixel(rect, overlay.blend_mode);
    let Some((alpha, [red, green, blue], width)) = writer.per_pixel_rows_mut() else {
        return Vec::new();
    };
    alpha
        .par_chunks_mut(width)
        .zip(red.par_chunks_mut(width))
        .zip(green.par_chunks_mut(width))
        .zip(blue.par_chunks_mut(width))
        .enumerate()
        .for_each(|(row, (((alpha_row, red_row), green_row), blue_row))| {
            if job.as_ref().is_some_and(|job| job.cancelled()) {
                return;
            }
            for col in 0..width {
                if col.is_multiple_of(256) && job.as_ref().is_some_and(|job| job.cancelled()) {
                    return;
                }
                let m = matte[row * width + col];
                if m <= 0.0 {
                    continue;
                }
                let Some(c) = tile.get(row * width + col) else {
                    continue;
                };
                let a = m * (c[3] as f32 / 255.0) * opacity;
                if a > 0.0 {
                    alpha_row[col] = a;
                    red_row[col] = c[0];
                    green_row[col] = c[1];
                    blue_row[col] = c[2];
                }
            }
        });
    if job.as_ref().is_some_and(|job| job.cancelled()) {
        return Vec::new();
    }
    vec![writer.finish()]
}
