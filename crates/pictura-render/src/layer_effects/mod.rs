//! Object-based layer effects: the `lfx2` Drop Shadow, Outer Glow, Inner
//! Shadow and Inner Glow.
//!
//! A layer's effects live in the `lfx2` additional-layer-information block as a
//! `DescriptorBlock2`: the top-level `DrSh` object holds the drop shadow, the
//! `OrGl` object holds the outer glow, the `IrSh` object holds the inner shadow,
//! and the `IrGl` object holds the inner glow. This slice decodes and renders
//! all four.
//!
//! ponytail: the document global light (resources 1037/1049) is resolved into
//! effects with `uglg` before their passes are built (`light::effective`).
//! Contour (`TrnS`), noise (`Nose`) and anti-alias (`AntA`) are not applied. A shadow always composites behind the layer
//! content, so a semi-transparent layer shows it through (the `knocks_out =
//! false` look). The matte is a full-canvas `f32` buffer, matching the
//! compositor's ceiling.
//!
//! A glow has no offset: `GlwT` `PrBL` (Precise) is decoded but rendered as
//! `SfBL` (Softer), `Range` (`Inpr`), contour, noise, jitter (`ShdN`),
//! anti-alias and gradient mode (`Grad`) are ignored, the spread is a max-filter
//! dilate of radius `round(spread / 100 * size)` (not the reference's spread-then-
//! blur split), and the exterior is the multiplicative `1 - matte` rather than
//! the exact knock-out equation.
//! An inner shadow composites **above** the layer content (interior-only): it is
//! the offset, choke-eroded and blurred inverted matte multiplied by the content
//! matte. ponytail: `knocks_out` (`layerConceals`) is decoded but inert — the
//! confinement is unconditional; the interior effect blends against the
//! layer-over-backdrop result rather than an isolated content buffer, so
//! `Blend Interior Effects As Group` is not modelled; contour (`TrnS`), noise
//! (`Nose`) and anti-alias (`AntA`) are ignored; the effective angle comes from
//! `light::effective` (global when `uglg` is on).
//!
//! An inner glow also composites **above** the content: the choke-eroded content
//! matte is blurred and turned into an interior field. ponytail: `Source =
//! Center` lights the interior far from any edge (the libpsd complement-of-edge
//! approximation), not a bounded radius-`size` blob measured from the centroid;
//! `choke` maps to a min-filter erode of radius `round(choke / 100 · size)`
//! rather than libpsd's blur-then-edge-find (the documented 50 % piecewise
//! behavior is not modelled); `Precise` renders as `Softer`; contour (`TrnS`),
//! noise (`Nose`), the `Range` (`Inpr`) remap and anti-alias (`AntA`) are
//! ignored; and the interior effect blends against the layer-over-backdrop
//! result rather than an isolated content buffer.
//!
//! A stroke (`FrFX`) also composites **above** the content: an exact
//! integer-width band at the content edge, outside, inside or straddling it,
//! filled from the stroke's `fill` — a flat colour, a gradient (over the layer
//! rect when aligned, else the canvas) or a pattern (tiled, anchored to the
//! layer rect when linked, else the canvas origin). ponytail: the aligned
//! gradient clamps at the layer-rect edge and the pattern is anchored to the
//! layer rect (design D4), an approximation; gradient noise/`Dither`/`Ofst` and
//! stop midpoints, and pattern `Angl` rotation, are not applied; contour
//! (`TrnS`), anti-alias (`AntA`) and `overprint` are ignored; the solid colour
//! defaults to black; and the exact inter-effect order among the
//! above-content effects is not modelled.
//!
//! The overlays (`SoFi` Color, `GrFl` Gradient, `patternFill` Pattern) also
//! composite **above** the content: they fill the masked content coverage `M`
//! with a source (a flat colour, the gradient geometry or the document pattern)
//! at alpha `M · source_alpha · opacity/100`. ponytail: the effect object class
//! ids are `SoFi`/`GrFl`/`patternFill`, not the `SoCo`/`PtFl` fill-layer ids;
//! gradient `Ofst`, noise and `Dither` are not modelled; pattern `Angl` rotation
//! is decoded but not applied; the unaligned gradient buffer is canvas-sized.
//!
//! A satin (`ChFX`) composites **above** the content: the blurred content matte
//! is differenced against itself shifted by `distance` along `angle`, and the
//! absolute difference tints the interior band. ponytail: contour (`MpgS`),
//! anti-alias (`AntA`), `uglg` and `showInDialog` are ignored; satin keeps its
//! stored `lagl` even when `uglg` is set; the band is
//! confined to `M` once rather than libpsd's extra knockout multiplication; the
//! build region pads by `dist_reach + blur_support` rather than `size`; the
//! exact inter-effect order among the above-content effects is not modelled.
//!
//! A bevel & emboss (`ebbl`) also composites **above** the content: the content
//! matte `M` is blurred by `size` into a height field, its central-difference
//! normal is lit from `Angle`/`Altitude`, and the signed shading tints the
//! interior. ponytail: the chisel techniques, the `Outer`/`Emboss`/`Pillow`
//! styles and the gloss/edge contours render as described; the `Stroke` style
//! renders nothing; anti-alias (`AntA`/`antialiasGloss`), texture and
//! `showInDialog` are decoded/ignored; the light comes from `light::effective` (global when
//! `uglg` is on); the height profile is a Gaussian blur of `M`
//! rather than the reference's distance transform; `scale = size · depth/100` and the
//! `dot(N,L) - sin(alt)` flat-offset are ungrounded model choices; the build
//! region pads by the blur supports only; the exact inter-effect and
//! highlight/shadow order are not modelled.
//!
//! The legacy `lrFX` block is decoded by [`legacy`] and exposed through the
//! single [`decode_layer_effects`] resolver: an `lfx2` block is authoritative
//! when present, and the legacy block supplies the mapped set only when `lfx2`
//! is absent, so the two are never combined or double-applied.

use pictura_codec::DescValue;
use pictura_core::mask_ops::{self, Border};
use pictura_core::{BlendMode, Document, Layer, PixelBuffer, PsdRect};
use rayon::prelude::*;

use crate::composite::Canvas;
use crate::composite_rows::serial;

mod anchor;
mod bevel;
pub(crate) mod block;
pub(crate) use anchor::translation_invariant;
#[cfg(test)]
pub(crate) use bevel::blur_reference;
pub mod contour;
mod glows;
pub(crate) mod legacy;
mod light;
mod materialize;
mod overlays;
mod parallel;
mod planes;
mod resolved;
pub(crate) use planes::content_matte;
mod satin;
mod shadows;
mod strokes;

#[cfg(test)]
pub(crate) use legacy::decode_legacy_effects;
#[cfg(any(feature = "gpu", test))]
pub(crate) use planes::EffectColor;
pub(crate) use planes::EffectPass;

pub use bevel::{
    decode_bevel_emboss, BevelDirection, BevelEmboss, BevelHighlight, BevelShadow, BevelStyle,
    BevelTechnique, BevelTexture,
};
pub use contour::Contour;
pub use glows::{decode_inner_glow, decode_outer_glow, GlowSource, InnerGlow, OuterGlow};
pub use overlays::{
    decode_color_overlay, decode_gradient_overlay, decode_pattern_overlay, ColorOverlay,
    GradientOverlay, PatternOverlay,
};
pub use satin::{decode_satin, Satin};
pub use shadows::{decode_drop_shadow, decode_inner_shadow, DropShadow, InnerShadow};
pub use strokes::{decode_stroke, DashPattern, Stroke, StrokeFill, StrokeLine, StrokePosition};

/// Documented Drop Shadow parameter caps (`docs/05-layers/layer-styles.md`).
const MAX_OPACITY: f32 = 100.0;
const MAX_DISTANCE: f32 = 30_000.0;
const MAX_SPREAD: f32 = 100.0;
const MAX_CHOKE: f32 = 100.0;
const MAX_SIZE: f32 = 250.0;
/// Documented Bevel & Emboss caps (`docs/05-layers/layer-styles.md`).
const MAX_DEPTH: f32 = 1000.0;
const MAX_ALTITUDE: f32 = 90.0;

/// The blur technique stored in `GlwT` (typeID `BETE`).
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum GlowTechnique {
    /// `SfBL`: the ordinary Gaussian blur.
    Softer,
    /// `PrBL`: the reference's distance-measure technique, rendered as `Softer`
    /// (a stated ceiling).
    Precise,
}

/// Read a numeric key as `f32`. A value that is non-finite as an `f64`, or
/// finite as an `f64` but overflows to infinity as an `f32`, is rejected.
fn num_or(obj: &DescValue, key: &[u8], default: f32) -> Option<f32> {
    match crate::composite::desc_item(obj, key) {
        None => Some(default),
        Some(DescValue::UnitFloat { value, .. }) if value.is_finite() => finite_f32(*value),
        Some(DescValue::Double(v)) if v.is_finite() => finite_f32(*v),
        Some(_) => None,
    }
}

fn finite_f32(value: f64) -> Option<f32> {
    let v = value as f32;
    v.is_finite().then_some(v)
}

/// Read a numeric key and clamp it to its documented range. Out-of-range but
/// finite values are clamped; non-finite values reject the whole effect.
fn num_clamped(obj: &DescValue, key: &[u8], default: f32, min: f32, max: f32) -> Option<f32> {
    num_or(obj, key, default).map(|v| v.clamp(min, max))
}

fn bool_or(obj: &DescValue, key: &[u8], default: bool) -> Option<bool> {
    match crate::composite::desc_item(obj, key) {
        None => Some(default),
        Some(DescValue::Bool(b)) => Some(*b),
        Some(_) => None,
    }
}

fn decode_color(value: &DescValue) -> Option<[u8; 3]> {
    let DescValue::Object { class_id, .. } = value else {
        return None;
    };
    if class_id.as_slice() != b"RGBC" {
        return None;
    }
    let component = |key: &[u8]| match crate::composite::desc_item(value, key) {
        Some(DescValue::Double(v)) if v.is_finite() => Some(v.round().clamp(0.0, 255.0) as u8),
        Some(DescValue::UnitFloat { value, .. }) if value.is_finite() => {
            Some(value.round().clamp(0.0, 255.0) as u8)
        }
        _ => None,
    };
    Some([
        component(b"Rd  ")?,
        component(b"Grn ")?,
        component(b"Bl  ")?,
    ])
}

/// Clone a `GrFl`/`GdFl` object, injecting the overlay defaults the shared
/// helper requires: an absent `Angl` becomes `0` and an absent `Type` becomes
/// the `GrdT`/`Lnr ` Linear enum. A present but malformed key is left as-is so
/// the helper still rejects it. This is overlay/stroke-layer only; the strict
/// `GdFl` contract keeps requiring both keys.
pub(crate) fn with_gradient_defaults(obj: &DescValue) -> DescValue {
    let DescValue::Object {
        name,
        class_id,
        items,
    } = obj
    else {
        return obj.clone();
    };
    let mut items = items.clone();
    if crate::composite::desc_item(obj, b"Angl").is_none() {
        items.push((b"Angl".to_vec(), DescValue::Double(0.0)));
    }
    if crate::composite::desc_item(obj, b"Type").is_none() {
        items.push((
            b"Type".to_vec(),
            DescValue::Enum {
                kind: b"GrdT".to_vec(),
                value: b"Lnr ".to_vec(),
            },
        ));
    }
    DescValue::Object {
        name: name.clone(),
        class_id: class_id.clone(),
        items,
    }
}

/// Map an `lfx2` effect blend-mode value (typeID `BlnM`) to a [`BlendMode`],
/// falling back to the effect's `default` for an unknown or empty value.
///
/// The `BlnM` descriptor vocabulary is **capitalized** (`Nrml`/`Mltp`/`Scrn`)
/// and is *not* the layer blend key (`norm`/`mul `/`scrn`), so
/// [`BlendMode::from_psd_key`] must not be used for effect modes. The extended
/// codes below are accepted best-effort (ag-psd / libpsd write them), as are
/// the string ids Photoshop writes for the newer modes (`linearBurn`,
/// `blendSubtraction`, …).
pub(crate) fn effect_blend_mode(value: &[u8], default: BlendMode) -> BlendMode {
    match value {
        b"Nrml" => BlendMode::Normal,
        b"Dslv" => BlendMode::Dissolve,
        b"Drkn" => BlendMode::Darken,
        b"Mltp" => BlendMode::Multiply,
        b"CBrn" => BlendMode::ColorBurn,
        b"Lghn" => BlendMode::Lighten,
        b"Scrn" => BlendMode::Screen,
        b"CDdg" => BlendMode::ColorDodge,
        b"Ovrl" => BlendMode::Overlay,
        b"SftL" => BlendMode::SoftLight,
        b"HrdL" => BlendMode::HardLight,
        b"Dfrn" => BlendMode::Difference,
        b"Xclu" => BlendMode::Exclusion,
        b"H   " => BlendMode::Hue,
        b"Strt" => BlendMode::Saturation,
        b"Clr " => BlendMode::Color,
        b"Lmns" => BlendMode::Luminosity,
        b"Sbtr" => BlendMode::Subtract,
        b"vLit" => BlendMode::VividLight,
        b"lLit" => BlendMode::LinearLight,
        b"pLit" => BlendMode::PinLight,
        b"hMix" => BlendMode::HardMix,
        b"lbrn" => BlendMode::LinearBurn,
        b"lddg" => BlendMode::LinearDodge,
        b"fsub" => BlendMode::Subtract,
        b"fdiv" => BlendMode::Divide,
        b"dkCl" => BlendMode::DarkerColor,
        b"lgCl" => BlendMode::LighterColor,
        b"linearBurn" => BlendMode::LinearBurn,
        b"linearDodge" => BlendMode::LinearDodge,
        b"darkerColor" => BlendMode::DarkerColor,
        b"lighterColor" => BlendMode::LighterColor,
        b"vividLight" => BlendMode::VividLight,
        b"linearLight" => BlendMode::LinearLight,
        b"pinLight" => BlendMode::PinLight,
        b"hardMix" => BlendMode::HardMix,
        b"blendSubtraction" => BlendMode::Subtract,
        b"blendDivide" => BlendMode::Divide,
        _ => default,
    }
}

pub(crate) use resolved::{
    decode_layer_effects, repeat_list_key, LayerEffects, MAX_STYLE_INSTANCES,
};

pub(crate) use materialize::{style_passes, MaterializedPass};

pub(crate) fn effects_reach(layer: &Layer) -> PsdRect {
    let rect = layer.rect;
    let pixels = !layer.channels().is_empty();
    let (l, t, r, b) = match layer
        .vector_mask
        .as_ref()
        .filter(|mask| mask.has_fill() && !mask.explicit_empty)
    {
        Some(mask) if !mask.invert => {
            let points = mask
                .subpaths
                .iter()
                .filter(|s| s.closed)
                .flat_map(|s| s.points.iter());
            let (l, t, r, b) = points.fold(
                (i32::MAX, i32::MAX, i32::MIN, i32::MIN),
                |(l, t, r, b), p| (l.min(p[0]), t.min(p[1]), r.max(p[0]), b.max(p[1])),
            );
            let mask_box = (
                l.div_euclid(256),
                t.div_euclid(256),
                r / 256 + 1,
                b / 256 + 1,
            );
            if pixels {
                (
                    mask_box.0.max(rect.left),
                    mask_box.1.max(rect.top),
                    mask_box.2.min(rect.right),
                    mask_box.3.min(rect.bottom),
                )
            } else {
                mask_box
            }
        }
        _ => (rect.left, rect.top, rect.right, rect.bottom),
    };
    let pad = effects_pad(layer);
    PsdRect {
        top: t - pad,
        left: l - pad,
        bottom: b + pad,
        right: r + pad,
    }
}

/// The padding a layer's effects add around its content, without adding it to
/// a particular base box.
pub fn layer_effects_pad(layer: &Layer) -> i32 {
    effects_pad(layer)
}

/// The padding a layer's effects add around its content, without adding it to
/// a particular base box.
pub(crate) fn effects_pad(layer: &Layer) -> i32 {
    let effects = crate::layer_source::decoded_effects(layer);
    let mut reach = 0.0f32;
    for shadow in effects.drop_shadows() {
        reach = reach.max(
            shadow.distance.abs() + spread_pad(shadow.spread as f64, shadow.size as f64) as f32,
        );
    }
    if let Some(glow) = effects.outer_glow.as_ref() {
        reach = reach.max(spread_pad(glow.spread as f64, glow.size as f64) as f32);
    }
    for stroke in effects.strokes() {
        reach = reach.max(stroke.size as f32);
    }
    if let Some(bevel) = effects.bevel.as_ref() {
        reach = reach.max(bevel::reach(bevel));
    }
    if reach > 0.0 {
        reach.min(1.0e6).ceil() as i32 + 2
    } else {
        0
    }
}

/// The document-space box a Layer Style change on `path` can affect, or `None`
/// for a missing path or an empty group. A pixel, smart-object, or type layer
/// is its rect unioned with its effect reach; a fill or shape layer carrying a
/// confining mask is that mask's box plus its effect pad; a group is its
/// descendants' union; an adjustment layer is its confining raster mask or the
/// document canvas.
pub fn layer_paint_bounds(doc: &Document, path: &str) -> Option<PsdRect> {
    paint_bounds(crate::resolve_path(doc, path)?, doc)
}

pub(crate) fn paint_bounds(layer: &Layer, doc: &Document) -> Option<PsdRect> {
    if !layer.transparency_shapes && layer.knockout != pictura_core::Knockout::None {
        return Some(canvas_rect(doc));
    }
    if layer.is_group() {
        return layer
            .children()
            .iter()
            .filter_map(|child| paint_bounds(child, doc))
            .reduce(PsdRect::union);
    }
    if !layer.transparency_shapes
        && (block::effects_block(layer).is_some() || layer.extra_block(b"lrFX").is_some())
    {
        return Some(canvas_rect(doc));
    }
    if is_destructive_adjustment(layer) {
        return adjustment_bounds(layer, doc);
    }
    if layer.channels().is_empty()
        && (crate::document_ops::is_fill_content_layer(layer)
            || crate::document_ops::is_shape_layer(layer))
    {
        if let Some(rect) = masked_fill_bounds(layer) {
            return Some(rect);
        }
    }
    let reach = effects_reach(layer);
    let rect = PsdRect {
        left: layer.rect.left.min(reach.left),
        top: layer.rect.top.min(reach.top),
        right: layer.rect.right.max(reach.right),
        bottom: layer.rect.bottom.max(reach.bottom),
    };
    (!rect_empty((rect.left, rect.top, rect.right, rect.bottom))).then_some(rect)
}

fn canvas_rect(doc: &Document) -> PsdRect {
    PsdRect {
        top: 0,
        left: 0,
        bottom: doc.height.min(i32::MAX as u32) as i32,
        right: doc.width.min(i32::MAX as u32) as i32,
    }
}

/// The extra reach a mask feather adds; no feather adds none.
fn feather_pad(feather: f64) -> i32 {
    if feather.is_finite() && feather > 0.0 {
        crate::mask_refine::reach(feather)
    } else {
        0
    }
}

fn vector_mask_box(mask: &pictura_core::VectorMask) -> Option<PsdRect> {
    let points = mask
        .subpaths
        .iter()
        .filter(|s| s.closed)
        .flat_map(|s| s.points.iter());
    let (l, t, r, b) = points.fold(
        (i32::MAX, i32::MAX, i32::MIN, i32::MIN),
        |(l, t, r, b), p| (l.min(p[0]), t.min(p[1]), r.max(p[0]), b.max(p[1])),
    );
    (l != i32::MAX).then_some(PsdRect {
        left: l.div_euclid(256),
        top: t.div_euclid(256),
        right: r / 256 + 1,
        bottom: b / 256 + 1,
    })
}

/// An adjustment layer's reach. A raster mask confines it only when it is
/// enabled, carries data, has a zero default, and has full density: a lower
/// density lifts the outside-mask sample above zero, and feather spreads it.
/// A vector mask does not confine an adjustment here; the spec keeps the full
/// recomposite for it.
fn adjustment_bounds(layer: &Layer, doc: &Document) -> Option<PsdRect> {
    let raster = layer.mask.as_ref().and_then(|mask| {
        (!mask.disabled
            && mask.data.is_some()
            && mask.default_color == 0
            && mask.density == 255
            && mask.rect.width() > 0
            && mask.rect.height() > 0)
            .then(|| mask.rect.grow(feather_pad(mask.feather())))
    });
    match raster {
        Some(rect) => Some(rect),
        None => Some(canvas_rect(doc)),
    }
}

/// The box outside which a fill or shape layer's own content is zero: its
/// rect narrowed to the mask that confines it ([`confined_fill_box`]). `None`
/// for a layer with pixels or another kind, or a mask that confines nothing;
/// an empty box when the mask misses the rect.
pub(crate) fn fill_content_box(layer: &Layer) -> Option<PsdRect> {
    #[cfg(test)]
    if WHOLE_FILL_RECT.load(std::sync::atomic::Ordering::Relaxed) {
        return None;
    }
    // The block key names a fill without decoding it: a composite asks for
    // this box once per effect and must still decode the fill once.
    let fill = layer
        .adjustment()
        .is_some_and(|a| matches!(&a.key, b"SoCo" | b"GdFl" | b"PtFl"));
    if !layer.channels().is_empty() || !fill {
        return None;
    }
    let confined = confined_fill_box(layer, 0)?;
    Some(layer.rect.intersect(confined).unwrap_or_default())
}

/// Test-only: read a fill or shape layer's whole rect, as before the content
/// box, so a test can compare the two composites.
#[cfg(test)]
pub(crate) static WHOLE_FILL_RECT: std::sync::atomic::AtomicBool =
    std::sync::atomic::AtomicBool::new(false);

/// The bounds of a fill/shape layer whose content is confined by its mask.
/// These layers carry no pixel channels and their `rect` is the canvas, so the
/// mask is what makes the reach reportable. A vector mask bounds only at full
/// density and without inversion; a raster mask follows the same rules as an
/// adjustment mask.
fn masked_fill_bounds(layer: &Layer) -> Option<PsdRect> {
    confined_fill_box(layer, effects_pad(layer))
}

/// [`masked_fill_bounds`] grown by `pad` instead of the effects' reach.
fn confined_fill_box(layer: &Layer, pad: i32) -> Option<PsdRect> {
    let grow = |rect: PsdRect, feather: f64| rect.grow(pad.saturating_add(feather_pad(feather)));
    let raster = if layer.layer_mask_hides_effects {
        None
    } else {
        layer.mask.as_ref().and_then(|mask| {
            (!mask.disabled
                && mask.data.is_some()
                && mask.default_color == 0
                && mask.density == 255
                && mask.rect.width() > 0
                && mask.rect.height() > 0)
                .then(|| grow(mask.rect, mask.feather()))
        })
    };
    let vector = if layer.vector_mask_hides_effects {
        None
    } else {
        layer
            .vector_mask
            .as_ref()
            .filter(|mask| mask.has_fill() && !mask.invert && mask.density == 255)
            .and_then(|mask| vector_mask_box(mask).map(|rect| grow(rect, mask.feather())))
    };
    match (raster, vector) {
        // The product of the two masks is within either one.
        (Some(rect), _) => Some(rect),
        (None, Some(rect)) => Some(rect),
        (None, None) => None,
    }
}

/// Replay the already-built below-content pass group.
pub(crate) fn composite_layer_effects(
    canvas: &mut Canvas,
    passes: Option<&crate::layer_source::LayerPasses>,
) {
    if let Some(passes) = passes {
        planes::apply(canvas, &passes.below);
    }
}

/// Replay the already-built above-content pass group.
pub(crate) fn composite_layer_effects_above(
    canvas: &mut Canvas,
    passes: Option<&crate::layer_source::LayerPasses>,
) {
    if let Some(passes) = passes {
        planes::apply(canvas, &passes.above);
    }
}

/// Replay the already-built interior pass group that `infx` folds into the
/// layer colour.
pub(crate) fn composite_layer_effects_fold(
    canvas: &mut Canvas,
    passes: Option<&crate::layer_source::LayerPasses>,
) {
    if let Some(passes) = passes {
        planes::apply(canvas, &passes.fold);
    }
}

/// The region an effect pass is built for, plus the one mask clip shared by
/// every enabled family. `region = None` keeps the whole-layer build.
#[derive(Clone, Copy)]
pub(super) struct BuildRegion {
    pub(super) region: Option<PsdRect>,
    pub(super) mask_clip: PsdRect,
}

impl BuildRegion {
    /// `padded` clipped to the requested region grown by `reach`; `None` when
    /// they miss.
    pub(super) fn buffer(
        self,
        padded: (i32, i32, i32, i32),
        reach: i64,
    ) -> Option<(i32, i32, i32, i32)> {
        let b = match self.region {
            None => padded,
            Some(r) => intersect(padded, grow_tuple(r, reach)),
        };
        (!rect_empty(b)).then_some(b)
    }

    /// `rect` clipped to the requested region; `None` when they miss.
    pub(super) fn output(self, rect: PsdRect) -> Option<PsdRect> {
        let r = match self.region {
            None => rect,
            Some(r) => PsdRect {
                top: rect.top.max(r.top),
                left: rect.left.max(r.left),
                bottom: rect.bottom.min(r.bottom),
                right: rect.right.min(r.right),
            },
        };
        (r.right > r.left && r.bottom > r.top).then_some(r)
    }

    /// A tuple rect clipped to the requested region; `None` when they miss.
    pub(super) fn output_tuple(self, rect: (i32, i32, i32, i32)) -> Option<(i32, i32, i32, i32)> {
        let r = match self.region {
            None => rect,
            Some(r) => (
                rect.0.max(r.left),
                rect.1.max(r.top),
                rect.2.min(r.right),
                rect.3.min(r.bottom),
            ),
        };
        (!rect_empty(r)).then_some(r)
    }
}

fn grow_tuple(r: PsdRect, pad: i64) -> (i32, i32, i32, i32) {
    let pad = pad as i32;
    (
        r.left.saturating_sub(pad),
        r.top.saturating_sub(pad),
        r.right.saturating_add(pad),
        r.bottom.saturating_add(pad),
    )
}

fn intersect(a: (i32, i32, i32, i32), b: (i32, i32, i32, i32)) -> (i32, i32, i32, i32) {
    (a.0.max(b.0), a.1.max(b.1), a.2.min(b.2), a.3.min(b.3))
}

fn angle_offset(distance: f32, angle_deg: f32) -> (i32, i32) {
    let theta = f64::from(angle_deg).to_radians();
    let dx = -(f64::from(distance)) * theta.cos();
    let dy = f64::from(distance) * theta.sin();
    (dx.round().abs() as i32, dy.round().abs() as i32)
}

/// How far an enabled effect can move a changed pixel, including inner effects
/// and sample offsets. Unlike `effects_pad` (the outer paint bounds), this
/// bounds the paint refresh and the shared mask clip.
fn effect_change_reach(effects: &LayerEffects) -> i32 {
    let on = |enabled: bool, present: bool| enabled && present;
    let mut reach = 0i32;
    for s in effects.drop_shadows().filter(|e| on(e.enabled, e.present)) {
        let (ox, oy) = if s.use_global_angle {
            global_offset_pad(s.distance)
        } else {
            angle_offset(s.distance, s.angle_deg)
        };
        reach = reach.max(
            ((ox + oy) as f32 + spread_pad(s.spread as f64, s.size as f64) as f32).ceil() as i32,
        );
    }
    if let Some(g) = effects
        .outer_glow
        .as_ref()
        .filter(|e| on(e.enabled, e.present))
    {
        reach = reach.max(spread_pad(g.spread as f64, g.size as f64) as i32);
    }
    for s in effects.strokes().filter(|e| on(e.enabled, e.present)) {
        reach = reach.max(s.size as i32);
    }
    if let Some(b) = effects.bevel.as_ref().filter(|e| on(e.enabled, e.present)) {
        reach = reach.max(bevel::reach(b).ceil() as i32);
    }
    for s in effects.inner_shadows().filter(|e| on(e.enabled, e.present)) {
        let (ox, oy) = if s.use_global_angle {
            global_offset_pad(s.distance)
        } else {
            angle_offset(s.distance, s.angle_deg)
        };
        let erode = (f64::from(s.choke) / 100.0 * f64::from(s.size)).round() as i32;
        reach = reach.max(ox + oy + erode + blur_support(s.size as f64) as i32);
    }
    if let Some(g) = effects
        .inner_glow
        .as_ref()
        .filter(|e| on(e.enabled, e.present))
    {
        let erode = (f64::from(g.choke) / 100.0 * f64::from(g.size)).round() as i32;
        reach = reach.max(erode + blur_support(g.size as f64) as i32);
    }
    if let Some(s) = effects.satin.as_ref().filter(|e| on(e.enabled, e.present)) {
        let (ox, oy) = angle_offset(s.distance, s.angle_deg);
        reach = reach.max(ox + oy + blur_support(s.size as f64) as i32);
    }
    if reach == 0 {
        0
    } else {
        reach.saturating_add(2)
    }
}

/// The worst-case offset pad of a globally-lit shadow. This doc-free path does
/// not know the angle, so it uses the 45-degree diagonal.
fn global_offset_pad(distance: f32) -> (i32, i32) {
    (
        (f64::from(distance) * std::f64::consts::SQRT_2).ceil() as i32,
        0,
    )
}

/// The paint-change reach: how far a dab's effect halo can move outside the
/// dab, including inner effects and sample offsets.
pub fn paint_reach(layer: &Layer) -> i32 {
    effect_change_reach(&crate::layer_source::decoded_effects(layer))
}

/// How far [`build_layer_passes`] grows a region to read the content its
/// passes depend on: a pixel outside the region grown by this cannot change
/// the region's passes.
pub(crate) fn build_reach(effects: &LayerEffects, doc: &Document) -> i32 {
    effect_change_reach(&light::effective(effects, doc))
}

fn build_mask_clip(region: Option<PsdRect>, effects: &LayerEffects, doc: &Document) -> PsdRect {
    match region {
        None => canvas_rect(doc),
        Some(r) => r.grow(effect_change_reach(effects)),
    }
}

/// Build every enabled pass group in draw order. Called once per layer per
/// composite by the source cache.
#[derive(Clone, Copy)]
enum EffectTask<'a> {
    DropShadow(&'a DropShadow),
    OuterGlow(&'a OuterGlow),
    PatternOverlay(&'a PatternOverlay),
    GradientOverlay(&'a GradientOverlay),
    ColorOverlay(&'a ColorOverlay),
    Satin(&'a Satin),
    InnerGlow(&'a InnerGlow),
    InnerShadow(&'a InnerShadow),
    Stroke(&'a Stroke),
    Bevel(&'a BevelEmboss),
}

impl EffectTask<'_> {
    fn group(self) -> u8 {
        match self {
            Self::DropShadow(_) | Self::OuterGlow(_) => 0,
            Self::PatternOverlay(_)
            | Self::GradientOverlay(_)
            | Self::ColorOverlay(_)
            | Self::Satin(_)
            | Self::InnerGlow(_) => 1,
            Self::InnerShadow(_) | Self::Stroke(_) | Self::Bevel(_) => 2,
        }
    }
}

fn build_task(
    task: EffectTask<'_>,
    layer: &Layer,
    doc: &Document,
    build: BuildRegion,
    fill: Option<&pictura_core::FillContent>,
) -> Vec<EffectPass> {
    match task {
        EffectTask::DropShadow(shadow) => {
            shadows::build_drop_shadow(layer, doc, shadow, build, fill)
        }
        EffectTask::OuterGlow(glow) => glows::build_outer_glow(layer, doc, glow, build, fill),
        EffectTask::PatternOverlay(overlay) => {
            overlays::build_pattern_overlay(layer, doc, overlay, build, fill)
        }
        EffectTask::GradientOverlay(overlay) => {
            overlays::build_gradient_overlay(layer, doc, overlay, build, fill)
        }
        EffectTask::ColorOverlay(overlay) => {
            overlays::build_color_overlay(layer, doc, overlay, build, fill)
        }
        EffectTask::Satin(satin) => satin::build_satin(layer, doc, satin, build, None),
        EffectTask::InnerGlow(glow) => glows::build_inner_glow(layer, doc, glow, build, fill),
        EffectTask::InnerShadow(shadow) => {
            shadows::build_inner_shadow(layer, doc, shadow, build, fill)
        }
        EffectTask::Stroke(stroke) => strokes::build_stroke(layer, doc, stroke, build, fill),
        EffectTask::Bevel(bevel) => bevel::build_bevel_emboss(layer, doc, bevel, build, None),
    }
}

/// Build every enabled pass group in draw order. Called once per layer per
/// composite by the source cache.
pub(crate) fn build_layer_passes(
    layer: &Layer,
    doc: &Document,
    effects: &LayerEffects,
    region: Option<PsdRect>,
    fill: Option<&pictura_core::FillContent>,
) -> crate::layer_source::LayerPasses {
    let job = pictura_core::job::current();
    macro_rules! stop_if_cancelled {
        () => {
            if job.as_ref().is_some_and(|job| job.cancelled()) {
                return crate::layer_source::LayerPasses::default();
            }
        };
    }
    stop_if_cancelled!();
    let _span = crate::metrics::phase("effect_build", true);
    #[cfg(test)]
    crate::layer_source::note_pass_build(layer, doc);
    let effects = &light::effective(effects, doc);
    let build = BuildRegion {
        region,
        mask_clip: build_mask_clip(region, effects, doc),
    };
    let on = |enabled: bool, present: bool| enabled && present;
    let edge = |enabled: bool, present: bool| layer.transparency_shapes && on(enabled, present);
    let mut tasks: Vec<EffectTask<'_>> = Vec::new();
    for shadow in effects
        .drop_shadows()
        .filter(|effect| layer.transparency_shapes && effect.enabled && effect.present)
    {
        tasks.push(EffectTask::DropShadow(shadow));
    }
    if let Some(glow) = effects
        .outer_glow
        .as_ref()
        .filter(|effect| layer.transparency_shapes && effect.enabled && effect.present)
    {
        tasks.push(EffectTask::OuterGlow(glow));
    }
    if let Some(overlay) = effects
        .pattern_overlay
        .as_ref()
        .filter(|effect| on(effect.enabled, effect.present))
    {
        tasks.push(EffectTask::PatternOverlay(overlay));
    }
    for overlay in effects
        .gradient_overlays()
        .filter(|effect| on(effect.enabled, effect.present))
    {
        tasks.push(EffectTask::GradientOverlay(overlay));
    }
    for overlay in effects
        .color_overlays()
        .filter(|effect| on(effect.enabled, effect.present))
    {
        tasks.push(EffectTask::ColorOverlay(overlay));
    }
    if let Some(satin) = effects
        .satin
        .as_ref()
        .filter(|effect| edge(effect.enabled, effect.present))
    {
        tasks.push(EffectTask::Satin(satin));
    }
    if let Some(glow) = effects
        .inner_glow
        .as_ref()
        .filter(|effect| edge(effect.enabled, effect.present))
    {
        tasks.push(EffectTask::InnerGlow(glow));
    }
    for shadow in effects
        .inner_shadows()
        .filter(|effect| edge(effect.enabled, effect.present))
    {
        tasks.push(EffectTask::InnerShadow(shadow));
    }
    for stroke in effects
        .strokes()
        .filter(|effect| edge(effect.enabled, effect.present))
    {
        tasks.push(EffectTask::Stroke(stroke));
    }
    if let Some(bevel) = effects
        .bevel
        .as_ref()
        .filter(|effect| edge(effect.enabled, effect.present))
    {
        tasks.push(EffectTask::Bevel(bevel));
    }
    let extent = layer
        .rect
        .grow(effect_change_reach(effects))
        .intersect(build.mask_clip);
    let area = extent.map_or(0, |r| r.width() as u64 * r.height() as u64);
    let mut out = crate::layer_source::LayerPasses::default();
    let job = pictura_core::job::current();
    for (task, passes) in parallel::build_tasks(tasks, area, |task| match &job {
        Some(job) if job.cancelled() => Vec::new(),
        Some(job) => pictura_core::job::scope(job, || build_task(task, layer, doc, build, fill)),
        None => build_task(task, layer, doc, build, fill),
    }) {
        match task.group() {
            0 => out.below.extend(passes),
            1 => out.fold.extend(passes),
            _ => out.above.extend(passes),
        }
    }
    stop_if_cancelled!();
    planes::apply_output_masks(&mut out, layer, build.mask_clip);
    stop_if_cancelled!();
    out
}

/// Whether the layer has no drawable pass group, so the cache can skip it.
pub(crate) fn no_passes(layer: &Layer, effects: &LayerEffects, destructive: bool) -> bool {
    if layer.is_group() || destructive {
        return true;
    }
    let on = |enabled: bool, present: bool| enabled && present;
    let shadow = effects
        .drop_shadows()
        .any(|effect| on(effect.enabled, effect.present));
    let outer = effects
        .outer_glow
        .as_ref()
        .is_some_and(|effect| on(effect.enabled, effect.present));
    let inner_shadow = effects
        .inner_shadows()
        .any(|effect| on(effect.enabled, effect.present));
    let inner_glow = effects
        .inner_glow
        .as_ref()
        .is_some_and(|effect| on(effect.enabled, effect.present));
    let bevel = effects
        .bevel
        .as_ref()
        .is_some_and(|effect| on(effect.enabled, effect.present));
    let satin = effects
        .satin
        .as_ref()
        .is_some_and(|effect| on(effect.enabled, effect.present));
    let stroke = effects
        .strokes()
        .any(|effect| on(effect.enabled, effect.present));
    let color = effects
        .color_overlays()
        .any(|effect| on(effect.enabled, effect.present));
    let gradient = effects
        .gradient_overlays()
        .any(|effect| on(effect.enabled, effect.present));
    let pattern = effects
        .pattern_overlay
        .as_ref()
        .is_some_and(|effect| on(effect.enabled, effect.present));
    !(shadow
        || outer
        || inner_shadow
        || inner_glow
        || bevel
        || satin
        || stroke
        || color
        || gradient
        || pattern)
}

/// Whether a pass build reads the document's pattern library, which this
/// change does not key.
pub(crate) fn reads_pattern(layer: &Layer, effects: &LayerEffects) -> bool {
    if crate::fill::is_pattern_fill(layer) {
        return true;
    }
    let on = |enabled: bool, present: bool| enabled && present;
    if effects
        .pattern_overlay
        .as_ref()
        .is_some_and(|effect| on(effect.enabled, effect.present))
    {
        return true;
    }
    effects.strokes().any(|stroke| {
        on(stroke.enabled, stroke.present)
            && matches!(&stroke.fill, strokes::StrokeFill::Pattern { .. })
    })
}

/// Test-only: run a hand-built satin (bypassing decode) over a fresh canvas so
/// the composite's own non-finite clamps are exercised.
#[cfg(test)]
pub(crate) fn composite_satin_for_test(
    layer: &Layer,
    doc: &Document,
    satin: &Satin,
) -> PixelBuffer {
    let mut canvas = Canvas::new(doc.width as usize, doc.height as usize);
    let build = BuildRegion {
        region: None,
        mask_clip: canvas_rect(doc),
    };
    let passes = satin::build_satin(layer, doc, satin, build, None);
    planes::apply(&mut canvas, &passes);
    canvas.into_pixel_buffer()
}

/// Test-only: run a hand-built bevel (bypassing decode) over a fresh canvas so
/// the composite's own non-finite clamps are exercised.
#[cfg(test)]
pub(crate) fn composite_bevel_emboss_for_test(
    layer: &Layer,
    doc: &Document,
    bevel: &BevelEmboss,
) -> PixelBuffer {
    let mut canvas = Canvas::new(doc.width as usize, doc.height as usize);
    let build = BuildRegion {
        region: None,
        mask_clip: canvas_rect(doc),
    };
    let passes = bevel::build_bevel_emboss(layer, doc, bevel, build, None);
    planes::apply(&mut canvas, &passes);
    canvas.into_pixel_buffer()
}

/// A layer whose content is a destructive adjustment (not fill content) has no
/// matte; its effect is deferred.
pub(crate) fn is_destructive_adjustment(layer: &Layer) -> bool {
    layer.adjustment_parameters().is_some()
}

/// The effect `Noise` grain at canvas `(x, y)`: a factor on the effect's alpha
/// that is 1 at 0 % and breaks the effect into a fixed speckle as it rises.
///
/// ponytail: Adobe's noise model is unpublished; this is a seeded per-pixel
/// dither, `clamp(1 + 2·n·(2r − 1), 0, 1)` for `r` uniform in `[0, 1)`.
fn noise_factor(noise: f32, x: i32, y: i32) -> f32 {
    let n = clamp_finite(noise, 100.0) / 100.0;
    if n <= 0.0 || x < 0 || y < 0 {
        return 1.0;
    }
    let r = crate::composite_rows::dissolve_noise(x as usize, y as usize);
    (1.0 + 2.0 * n * (2.0 * r - 1.0)).clamp(0.0, 1.0)
}

/// A non-negative, finite value no greater than `max` (`0.0` when non-finite).
fn clamp_finite(value: f32, max: f32) -> f32 {
    if value.is_finite() {
        value.clamp(0.0, max)
    } else {
        0.0
    }
}

/// The rect an effect reads the layer's content from, clamped to the canvas,
/// as `(x0, y0, x1, y1)`; empty when it does not intersect the canvas. A fill
/// or shape layer's `rect` is the canvas, so where its mask confines it the
/// content box is the mask's (see [`fill_content_box`]).
fn clip_rect(layer: &Layer, w: i32, h: i32) -> (i32, i32, i32, i32) {
    let rect = fill_content_box(layer).unwrap_or(layer.rect);
    (
        rect.left.max(0),
        rect.top.max(0),
        rect.right.min(w),
        rect.bottom.min(h),
    )
}

/// The rect an effect reads its source from. With transparency shapes off the
/// whole canvas is the source, whatever the layer's pixel alpha.
fn effect_source_rect(layer: &Layer, w: i32, h: i32) -> (i32, i32, i32, i32) {
    if layer.transparency_shapes {
        clip_rect(layer, w, h)
    } else {
        (0, 0, w, h)
    }
}

fn rect_empty(r: (i32, i32, i32, i32)) -> bool {
    r.2 <= r.0 || r.3 <= r.1
}

/// Pad a rect by `pad` on every side and clamp it to the canvas.
fn pad_rect(r: (i32, i32, i32, i32), pad: i64, w: i32, h: i32) -> (i32, i32, i32, i32) {
    let pad = pad as i32;
    (
        (r.0 - pad).max(0),
        (r.1 - pad).max(0),
        (r.2 + pad).min(w),
        (r.3 + pad).min(h),
    )
}

/// The Spread dilation a drop shadow or glow applies before its blur.
pub(super) fn spread_dilate(spread: f64, size: f64) -> i64 {
    (spread / 100.0 * size).round() as i64
}

/// The pixels a Gaussian blur of `size` can spread past its source.
pub(super) fn blur_support(size: f64) -> i64 {
    if size > 0.0 {
        (3.0 * pictura_filters::kernel::sigma_from_radius(size)).ceil() as i64
    } else {
        0
    }
}

/// The full padding a spread-and-blur matte needs beyond its source.
pub(super) fn spread_pad(spread: f64, size: f64) -> i64 {
    spread_dilate(spread, size) + blur_support(size)
}

fn job_cancelled() -> bool {
    pictura_core::job::current().is_some_and(|job| job.cancelled())
}

fn matte_empty(matte: &[f32]) -> bool {
    for chunk in matte.chunks(4096) {
        if job_cancelled() {
            return true;
        }
        if !chunk.iter().all(|&value| value <= 0.0) {
            return false;
        }
    }
    true
}

fn invert_matte(matte: &[f32]) -> Vec<f32> {
    let mut out = Vec::with_capacity(matte.len());
    for chunk in matte.chunks(4096) {
        if job_cancelled() {
            return Vec::new();
        }
        out.extend(chunk.iter().map(|&value| 1.0 - value));
    }
    out
}

/// Grayscale dilation (max filter) of radius `r`, clamp-to-edge.
/// Spread expands the matte before the blur, up to a hard edge at 100 %.
fn dilate_matte(src: &[f32], w: usize, h: usize, r: i64) -> Vec<f32> {
    match pictura_core::job::current() {
        Some(job) => mask_ops::morph_cancellable(
            src,
            w,
            h,
            r.max(0) as usize,
            Border::Clamp,
            true,
            false,
            &|_| job.cancelled(),
        )
        .unwrap_or_default(),
        None => mask_ops::dilate(src, w, h, r.max(0) as usize, Border::Clamp),
    }
}

/// Grayscale erosion (min filter) of radius `r`, clamp-to-edge.
/// Choke shrinks the inverted matte before the blur, narrowing the shadow.
fn erode_matte(src: &[f32], w: usize, h: usize, r: i64) -> Vec<f32> {
    match pictura_core::job::current() {
        Some(job) => mask_ops::morph_cancellable(
            src,
            w,
            h,
            r.max(0) as usize,
            Border::Clamp,
            false,
            false,
            &|_| job.cancelled(),
        )
        .unwrap_or_default(),
        None => mask_ops::erode(src, w, h, r.max(0) as usize, Border::Clamp),
    }
}

/// Gaussian-blur the matte with the crate blur, quantized to 8 bits. The matte
/// is one plane, so the blur does one plane of work. `size <= 0` is a no-op.
fn blur_matte(src: &[f32], w: usize, h: usize, size: f64) -> Vec<f32> {
    let job = pictura_core::job::current();
    if job.as_ref().is_some_and(|job| job.cancelled()) {
        return Vec::new();
    }
    if !size.is_finite() || size <= 0.0 {
        return src.to_vec();
    }
    let mut buf = PixelBuffer::new(w as u32, h as u32, 1);
    buf.data
        .as_mut_slice()
        .par_chunks_mut(1024)
        .zip(src.par_chunks(1024))
        .for_each(|(out, src)| {
            if job.as_ref().is_some_and(|job| job.cancelled()) {
                return;
            }
            for (out, &v) in out.iter_mut().zip(src) {
                *out = (v.clamp(0.0, 1.0) * 255.0).round() as u8;
            }
        });
    if job.as_ref().is_some_and(|job| job.cancelled()) {
        return Vec::new();
    }
    pictura_filters::kernel::gaussian_blur_planes(
        &mut buf,
        pictura_filters::kernel::sigma_from_radius(size),
    );
    if job.as_ref().is_some_and(|job| job.cancelled()) {
        return Vec::new();
    }
    let mut result = vec![0f32; src.len()];
    result
        .par_chunks_mut(1024)
        .zip(buf.data.par_chunks(1024))
        .for_each(|(out, src)| {
            if job.as_ref().is_some_and(|job| job.cancelled()) {
                return;
            }
            for (out, &v) in out.iter_mut().zip(src) {
                *out = v as f32 / 255.0;
            }
        });
    result
}

/// Multiply `matte`, a `w`-wide region whose first sample is document
/// `(x0, y0)`, by the layer's mask coverage. Rows are independent, so they run
/// in parallel unless the test switch forces the serial branch.
pub(super) fn apply_mask(
    matte: &mut [f32],
    w: usize,
    x0: i32,
    y0: i32,
    layer: &Layer,
    clip: PsdRect,
) {
    let job = pictura_core::job::current();
    #[cfg(test)]
    let completed = std::sync::atomic::AtomicU64::new(0);
    if w == 0 || matte.is_empty() || job.as_ref().is_some_and(|job| job.cancelled()) {
        return;
    }
    let raster = (!layer.layer_mask_hides_effects)
        .then(|| crate::mask_refine::resolve_raster(layer.mask.as_ref(), clip));
    let vector = (!layer.vector_mask_hides_effects)
        .then(|| crate::mask_refine::resolve_vector(layer.vector_mask.as_ref(), clip));
    let no_raster = raster
        .as_ref()
        .is_none_or(|gate| matches!(gate, crate::mask_refine::RasterGate::None));
    let no_vector = vector
        .as_ref()
        .is_none_or(|gate| matches!(gate, crate::mask_refine::VectorGate::None));
    if no_raster && no_vector {
        return;
    }
    let run = |row: usize, row_matte: &mut [f32]| {
        #[cfg(test)]
        if let Some(job) = &job {
            let done = completed.load(std::sync::atomic::Ordering::Relaxed);
            if done > 0 && crate::filter::cancel_test_support::checkpoint(job, "effect-mask", done)
            {
                return;
            }
        }
        if job.as_ref().is_some_and(|job| job.cancelled()) {
            return;
        }
        let y = y0 + row as i32;
        for (i, v) in row_matte.iter_mut().enumerate() {
            if i.is_multiple_of(256) && job.as_ref().is_some_and(|job| job.cancelled()) {
                return;
            }
            if *v == 0.0 {
                continue;
            }
            let x = x0 + i as i32;
            let r = raster.as_ref().map_or(255, |gate| gate.u8_at(x, y));
            let vmask = vector.as_ref().map_or(255, |gate| gate.u8_at(x, y));
            let mask = ((r as u16 * vmask as u16 + 127) / 255) as u8;
            *v *= mask as f32 / 255.0;
        }
        #[cfg(test)]
        completed.fetch_add(1, std::sync::atomic::Ordering::Relaxed);
    };
    if serial() {
        for (row, row_matte) in matte.chunks_mut(w).enumerate() {
            run(row, row_matte);
        }
        return;
    }
    matte
        .par_chunks_mut(w)
        .enumerate()
        .for_each(|(row, row_matte)| run(row, row_matte));
}

#[cfg(test)]
mod matte_tests;

#[cfg(test)]
mod prepared_matte_tests;
