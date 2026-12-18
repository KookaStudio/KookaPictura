//! Apply a smart object's `filterFX` chain to its rendered source.
//!
//! Models the camera-raw smart filter, the Pictura-only Lens Correction smart
//! filter, and the Pictura-only generic record (any smart-capable catalogue
//! filter, a Filter Gallery stack, Shadows/Highlights, or Variations). Unknown
//! ids are skipped, so an unsupported stack leaves the caller on its
//! proxy/source path unchanged.

use pictura_adjust::{render_pictura_raw, Adjustment, ColorBalanceMode};
use pictura_codec::{
    decode_lens_correction_slots, decode_pictura_filter, decode_pictura_raw_settings,
    decode_puppet_warp_filter, PuppetWarpFilter, CAMERA_RAW_FILTER_ID, LENS_CORRECTION_FILTER_ID,
    PICTURA_FILTER_ID, PUPPET_WARP_FILTER_ID,
};
use pictura_core::{
    BlendMode, Channel, Document, Layer, PicturaRawSettings, PixelBuffer, PsdRect, SmartFilter,
    SmartObject,
};
use pictura_filters::catalogue::{self, FilterResources, NullResources};
use pictura_filters::{
    AwaConstraint, DepthMap, DisplaceMap, Filter, LensCorrectionParams, LiquifyMesh, VpEdit,
};

use crate::blend::blend;
use crate::composite::{blend_into_ctx, Canvas};

/// A decoded smart filter ready to render.
#[derive(Debug, Clone)]
pub enum SmartFilterOp {
    CameraRaw(Box<PicturaRawSettings>),
    LensCorrection(Box<LensCorrectionParams>),
    /// A generic record's filters, applied in order.
    Filters(Vec<Filter>),
    /// A non-destructive Puppet Warp over the chain input.
    PuppetWarp(Box<PuppetWarpFilter>),
    /// A generic record's one adjustment step (Shadows/Highlights or
    /// Variations).
    Adjustment(Box<Adjustment>),
}

/// The adjustment a generic record's step names, when its kind is a
/// smart-capable adjustment and its slots are valid.
pub fn adjustment_step(step: &pictura_codec::FilterStep) -> Option<Adjustment> {
    match step.kind.as_str() {
        "shadows-highlights" => Some(Adjustment::ShadowsHighlights(
            pictura_core::ShadowsHighlightsParams::from_slots(&step.slots)?,
        )),
        "variations" => Some(Adjustment::Variations(
            pictura_core::VariationsParams::from_slots(&step.slots)?,
        )),
        _ => None,
    }
}

/// A stored step's own resources: Adaptive Wide Angle's constraints, whatever
/// id the step's slots name (a stored record outlives the session's kept
/// sets); the rest as [`NullResources`].
struct StepResources<'a>(&'a pictura_codec::FilterStep);

impl FilterResources for StepResources<'_> {
    fn depth_map(&self, id: u32) -> Option<std::sync::Arc<DepthMap>> {
        NullResources.depth_map(id)
    }

    fn displace_map(&self, id: u32) -> Option<std::sync::Arc<DisplaceMap>> {
        NullResources.displace_map(id)
    }

    fn liquify_mesh(&self, id: u32) -> Option<std::sync::Arc<LiquifyMesh>> {
        NullResources.liquify_mesh(id)
    }

    fn vanishing_point(&self, id: u32) -> Option<std::sync::Arc<VpEdit>> {
        NullResources.vanishing_point(id)
    }

    fn awa_constraints(&self, _id: u32) -> Option<std::sync::Arc<Vec<AwaConstraint>>> {
        self.0
            .resources
            .iter()
            .map(|r| AwaConstraint::from_record(r))
            .collect::<Option<Vec<_>>>()
            .map(std::sync::Arc::new)
    }
}

/// Decode a [`SmartFilter`]'s options into a renderable op, or `None` for an
/// id this engine does not model, a Lens Correction record whose slots do not
/// map (an unknown profile id), or a generic record naming a kind that is not
/// smart-capable or whose slots do not build.
pub fn decode_smart_filter(filter: &SmartFilter) -> Option<SmartFilterOp> {
    match filter.filter_id {
        CAMERA_RAW_FILTER_ID => Some(SmartFilterOp::CameraRaw(Box::new(
            decode_pictura_raw_settings(&filter.options),
        ))),
        LENS_CORRECTION_FILTER_ID => Some(SmartFilterOp::LensCorrection(Box::new(
            LensCorrectionParams::from_slots(&decode_lens_correction_slots(&filter.options))?,
        ))),
        PICTURA_FILTER_ID => {
            let (steps, gallery) = decode_pictura_filter(&filter.options)?;
            if let [step] = steps.as_slice() {
                if let Some(adjustment) = adjustment_step(step).filter(|_| !gallery) {
                    return Some(SmartFilterOp::Adjustment(Box::new(adjustment)));
                }
            }
            let filters = steps
                .iter()
                .map(|step| {
                    catalogue::smart_capable(&step.kind)
                        .then(|| catalogue::build(&step.kind, &step.slots, &StepResources(step)))
                        .flatten()
                })
                .collect::<Option<Vec<_>>>()?;
            Some(SmartFilterOp::Filters(filters))
        }
        PUPPET_WARP_FILTER_ID => Some(SmartFilterOp::PuppetWarp(Box::new(
            decode_puppet_warp_filter(&filter.options)?,
        ))),
        _ => None,
    }
}

/// Apply the enabled smart filters to `base`, in order, over the colour planes;
/// alpha is preserved.
///
/// When `enabled` is false (the `filterFXStyle.enab` group flag) the chain is
/// bypassed and `base` is returned unchanged.
pub fn apply_smart_filter_chain(
    base: &PixelBuffer,
    filters: &[SmartFilter],
    enabled: bool,
) -> PixelBuffer {
    apply_smart_filter_chain_in_mode(base, filters, enabled, ColorBalanceMode::Rgb)
}

/// As [`apply_smart_filter_chain`], with the document's colour mode for the
/// adjustments whose kernel maps into it (Grayscale Variations ignores colour
/// shifts).
pub fn apply_smart_filter_chain_in_mode(
    base: &PixelBuffer,
    filters: &[SmartFilter],
    enabled: bool,
    mode: ColorBalanceMode,
) -> PixelBuffer {
    if !enabled {
        return base.clone();
    }
    let mut out = base.clone();
    for filter in filters.iter().filter(|f| f.enabled) {
        if let Some(filtered) = decode_smart_filter(filter).and_then(|op| apply_op(&out, op, mode))
        {
            out = blend_filter_output(&out, filtered, filter.blend_mode, filter.opacity);
        }
    }
    out
}

/// Composite a filter's output over its input with the filter's blend mode and
/// opacity, using the same straight-alpha Fade semantics as `Edit > Fade`.
fn blend_filter_output(
    input: &PixelBuffer,
    filtered: PixelBuffer,
    mode: BlendMode,
    opacity: u8,
) -> PixelBuffer {
    let opacity = opacity.min(100);
    if opacity == 0 {
        return input.clone();
    }
    if opacity == 100 && mode == BlendMode::Normal {
        return filtered;
    }
    if input.width != filtered.width
        || input.height != filtered.height
        || input.channels != 4
        || filtered.channels != 4
    {
        return filtered;
    }
    let plane = input.pixel_count();
    if input.data.len() < 4 * plane || filtered.data.len() < 4 * plane {
        return filtered;
    }
    let opacity = f32::from(opacity) / 100.0;
    let mut out = PixelBuffer::new(input.width, input.height, 4);
    for i in 0..plane {
        let cb = [
            f32::from(input.data[i]) / 255.0,
            f32::from(input.data[plane + i]) / 255.0,
            f32::from(input.data[2 * plane + i]) / 255.0,
        ];
        let cs = [
            f32::from(filtered.data[i]) / 255.0,
            f32::from(filtered.data[plane + i]) / 255.0,
            f32::from(filtered.data[2 * plane + i]) / 255.0,
        ];
        let ab = f32::from(input.data[3 * plane + i]) / 255.0;
        let ass = f32::from(filtered.data[3 * plane + i]) / 255.0;
        let source = ass * opacity;
        let out_alpha = source + ab * (1.0 - source);
        let blended = blend(mode, cb, cs);
        for c in 0..3 {
            let value = if out_alpha > 0.0 {
                ((1.0 - source) * ab * cb[c] + source * ((1.0 - ab) * cs[c] + ab * blended[c]))
                    / out_alpha
            } else {
                0.0
            };
            out.data[c * plane + i] = to_u8(value);
        }
        out.data[3 * plane + i] = to_u8(out_alpha);
    }
    out
}

fn to_u8(value: f32) -> u8 {
    (value.clamp(0.0, 1.0) * 255.0).round() as u8
}

fn apply_op(base: &PixelBuffer, op: SmartFilterOp, mode: ColorBalanceMode) -> Option<PixelBuffer> {
    match op {
        SmartFilterOp::CameraRaw(mut settings) => {
            // Geometry is applied to the document when the filter is committed;
            // applying it again while compositing would desynchronize the
            // filter output size from the layer rect.
            settings.tools.clear_geometry();
            render_pictura_raw(base, &settings).ok()
        }
        SmartFilterOp::LensCorrection(params) => {
            let mut out = base.clone();
            pictura_filters::apply(&Filter::LensCorrection { params: *params }, &mut out)
                .map(|()| out)
                .ok()
        }
        SmartFilterOp::Filters(filters) => apply_filters(base, &filters),
        SmartFilterOp::PuppetWarp(filter) => apply_puppet_warp(base, &filter),
        SmartFilterOp::Adjustment(adjustment) => on_scratch(base, |layer| {
            let rect = layer.rect;
            crate::filter::apply_adjustment_region_with_native(
                layer,
                &adjustment,
                None,
                rect,
                None,
                mode,
                false,
            )
            .ok()
        }),
    }
}

/// Warp a Smart Filter chain's RGBA input through the stored pins. The filter
/// sees the source at `filter.source`; pins are scaled to the current buffer so
/// a later placement keeps the deformation in register. The result is the full
/// chain-input size, with transparent pixels outside the warped bounds.
fn apply_puppet_warp(base: &PixelBuffer, filter: &PuppetWarpFilter) -> Option<PixelBuffer> {
    if base.channels != 4 || filter.source[0] == 0 || filter.source[1] == 0 {
        return None;
    }
    let sx = f64::from(base.width) / f64::from(filter.source[0]);
    let sy = f64::from(base.height) / f64::from(filter.source[1]);
    let pins: Vec<pictura_ops::puppet_warp::Pin> = filter
        .pins
        .iter()
        .map(|pin| pictura_ops::puppet_warp::Pin {
            rest: [pin.rest[0] * sx, pin.rest[1] * sy],
            target: [pin.target[0] * sx, pin.target[1] * sy],
            angle: pin.angle,
            ordinal: pin.ordinal,
        })
        .collect();
    let mesh = pictura_ops::puppet_warp::Mesh::solve(
        base.width,
        base.height,
        &pins,
        filter.mode,
        filter.density,
        filter.expansion,
    )?;
    if mesh.is_identity() {
        return Some(base.clone());
    }
    let bounds = mesh.bounds();
    let width = u32::try_from(bounds.width()).ok()?;
    let height = u32::try_from(bounds.height()).ok()?;
    let warped = mesh.raster(
        base,
        None,
        [f64::from(bounds.left), f64::from(bounds.top)],
        1.0,
        width,
        height,
    )?;
    let mut out = PixelBuffer::new(base.width, base.height, 4);
    let plane = base.pixel_count();
    let warped_plane = warped.pixel_count();
    let left = bounds.left.max(0);
    let top = bounds.top.max(0);
    let right = bounds.right.min(base.width as i32);
    let bottom = bounds.bottom.min(base.height as i32);
    if left >= right || top >= bottom {
        return Some(out);
    }
    for channel in 0..4 {
        for y in top..bottom {
            let src_row = (y - bounds.top) as usize * width as usize;
            let dst_row = y as usize * base.width as usize;
            let from = channel * warped_plane + src_row + (left - bounds.left) as usize;
            let to = channel * plane + dst_row + left as usize;
            let len = (right - left) as usize;
            out.data[to..to + len].copy_from_slice(&warped.data[from..from + len]);
        }
    }
    Some(out)
}

/// `filters` applied in order to `base` through the destructive path on a
/// scratch layer, so the alpha handling matches a destructive apply. CPU only:
/// the composite is a golden oracle, and GPU is an accelerator.
fn apply_filters(base: &PixelBuffer, filters: &[Filter]) -> Option<PixelBuffer> {
    on_scratch(base, |layer| {
        for filter in filters {
            crate::filter::apply_filter(layer, filter, None, false).ok()?;
        }
        Some(())
    })
}

/// Run `edit` on an RGBA scratch layer holding `base`, as the destructive path
/// sees a pixel layer; `None` when `edit` refuses.
fn on_scratch(
    base: &PixelBuffer,
    edit: impl FnOnce(&mut Layer) -> Option<()>,
) -> Option<PixelBuffer> {
    let (w, h) = (base.width as usize, base.height as usize);
    let plane = w * h;
    if base.channels != 4 || base.data.len() != 4 * plane {
        return None;
    }
    let mut layer = pictura_codec::layer_from_parts(pictura_core::LayerParts {
        rect: PsdRect {
            top: 0,
            left: 0,
            bottom: h as i32,
            right: w as i32,
        },
        ..Default::default()
    });
    for (c, id) in [0i16, 1, 2, -1].into_iter().enumerate() {
        layer.channels_mut().push(Channel {
            id,
            data: base.data[c * plane..(c + 1) * plane].to_vec().into(),
        });
    }
    edit(&mut layer)?;
    let mut out = base.clone();
    for (c, id) in [0i16, 1, 2, -1].into_iter().enumerate() {
        if let Some(channel) = layer.channels().iter().find(|ch| ch.id == id) {
            if channel.data.len() == plane {
                out.data[c * plane..(c + 1) * plane].copy_from_slice(&channel.data);
            }
        }
    }
    Some(out)
}

/// Bake a fresh source into a portable layer preview. Every active filter
/// must succeed before a caller replaces an existing baked preview.
pub fn bake_smart_source_preview(layer: &Layer, channels: Vec<Channel>) -> Option<Vec<Channel>> {
    let object = layer.smart_object()?;
    if !pictura_codec::can_bake_smart_filter_blending(object) {
        return None;
    }
    let mut filters = object.smart_filters.iter().filter(|filter| filter.enabled);
    if !object.smart_filters_enabled || filters.clone().next().is_none() {
        return Some(channels);
    }
    let width = u32::try_from(layer.rect.width()).ok()?;
    let height = u32::try_from(layer.rect.height()).ok()?;
    let mut base = PixelBuffer::zeroed(width, height, 4);
    let plane = base.pixel_count();
    for (index, id) in [0, 1, 2, -1].into_iter().enumerate() {
        let channel = channels.iter().find(|channel| channel.id == id)?;
        if channel.data.len() != plane {
            return None;
        }
        channel
            .data
            .read_into(0, &mut base.data[index * plane..(index + 1) * plane]);
    }
    let mode = if channels.iter().any(|channel| channel.id == 1) {
        ColorBalanceMode::Rgb
    } else {
        ColorBalanceMode::Grayscale
    };
    let filtered = filters.try_fold(base.clone(), |input, filter| {
        let filtered = apply_op(&input, decode_smart_filter(filter)?, mode)?;
        Some(blend_filter_output(
            &input,
            filtered,
            filter.blend_mode,
            filter.opacity,
        ))
    })?;
    let masked = mix_filter_mask(&base, filtered, object, [layer.rect.left, layer.rect.top]);
    Some(crate::type_channels::type_channels(&masked))
}

/// Apply the chain to `base`, then mix it back through the smart object's
/// filter mask: a fully masked-out pixel keeps `base` (the unfiltered source).
/// `origin` is `base`'s top-left in document coordinates, which the mask rect
/// is expressed in. Without a mask (or with it disabled) the filtered result is
/// returned unchanged.
#[cfg(test)]
pub(crate) fn apply_masked_chain(
    base: &PixelBuffer,
    so: &SmartObject,
    origin: [i32; 2],
) -> PixelBuffer {
    let filtered = apply_smart_filter_chain_in_mode(
        base,
        &so.smart_filters,
        so.smart_filters_enabled,
        ColorBalanceMode::Rgb,
    );
    mix_filter_mask(base, filtered, so, origin)
}

pub(crate) fn mix_filter_mask(
    base: &PixelBuffer,
    mut filtered: PixelBuffer,
    so: &SmartObject,
    origin: [i32; 2],
) -> PixelBuffer {
    if !filter_mask_limits_coverage(so) {
        return filtered;
    }
    let plane = base.width as usize * base.height as usize;
    for by in 0..base.height as usize {
        for bx in 0..base.width as usize {
            let m = mask_value(so, origin[0] + bx as i32, origin[1] + by as i32);
            if m >= 1.0 {
                continue;
            }
            let i = by * base.width as usize + bx;
            for c in 0..4 {
                let b = f32::from(base.data[c * plane + i]);
                let f = f32::from(filtered.data[c * plane + i]);
                filtered.data[c * plane + i] = (b + (f - b) * m).round().clamp(0.0, 255.0) as u8;
            }
        }
    }
    filtered
}

/// Whether the mask can keep any unfiltered source pixels. The one-pixel
/// white mask with white exterior does not require rendering a second source.
pub(crate) fn filter_mask_limits_coverage(so: &SmartObject) -> bool {
    so.filter_mask.as_ref().is_some_and(|mask| {
        so.filter_mask_enabled
            && !(so.filter_mask_extend_with_white
                && mask.rect.width() == 1
                && mask.rect.height() == 1
                && mask.data.sample(0) == Some(255))
    })
}

/// The mask coverage at document pixel `(x, y)`, `1.0` when the filter applies.
/// Outside the mask rect the extend value is used (`filterMaskExtendWithWhite`
/// white, otherwise transparent). `1.0` when there is no enabled mask.
pub(crate) fn mask_value(so: &SmartObject, x: i32, y: i32) -> f32 {
    let Some(mask) = so.filter_mask.as_ref().filter(|_| so.filter_mask_enabled) else {
        return 1.0;
    };
    let (w, h) = (mask.rect.width(), mask.rect.height());
    let (mx, my) = (
        i64::from(x) - i64::from(mask.rect.left),
        i64::from(y) - i64::from(mask.rect.top),
    );
    if mx < 0 || my < 0 || mx >= i64::from(w) || my >= i64::from(h) {
        return if so.filter_mask_extend_with_white {
            1.0
        } else {
            0.0
        };
    }
    f32::from(
        mask.data
            .sample(my as usize * w as usize + mx as usize)
            .unwrap_or(0),
    ) / 255.0
}

/// Composite a smart object's filtered source, rendering the source first so an
/// already-baked raster proxy is never filtered a second time.
///
/// Returns `false` (leaving the layer to the normal proxy/source path) unless
/// there is at least one enabled filter and every enabled filter is understood.
pub(crate) fn composite_smart_filtered_source(
    canvas: &mut Canvas,
    layer: &Layer,
    doc: &Document,
    cached: &crate::layer_source::CachedBuffer,
    source: Option<&PixelBuffer>,
    ctx: &crate::composite_blend::BlendCtx<'_>,
    over: Option<&crate::composite_blend::BlendOverride>,
) -> bool {
    let Some(so) = layer.smart_object() else {
        return false;
    };
    let region = PsdRect {
        top: layer.rect.top.max(canvas.y0()),
        left: layer.rect.left.max(canvas.x0()),
        bottom: layer.rect.bottom.min(canvas.y1()),
        right: layer.rect.right.min(canvas.x1()),
    };
    let Some(region) = region.intersect(cached.rect) else {
        return false;
    };
    let base = source
        .filter(|_| filter_mask_limits_coverage(so))
        .and_then(|source| crate::smart_source::scale_smart_source(source, layer.rect, region));
    let region_width = region.width() as usize;
    let region_pixels = region_width * region.height() as usize;

    let full = &cached.buffer;
    let fw = full.width as usize;
    let plane = fw * full.height as usize;
    let clip = canvas.clip();
    for y in region.top..region.bottom {
        for x in region.left..region.right {
            let i = (y - cached.rect.top) as usize * fw + (x - cached.rect.left) as usize;
            let mut c = [
                full.data[i],
                full.data[plane + i],
                full.data[2 * plane + i],
                full.data[3 * plane + i],
            ];
            if let Some(base) = base.as_ref() {
                let m = mask_value(so, x, y);
                if m < 1.0 {
                    let bi = (y - region.top) as usize * region_width + (x - region.left) as usize;
                    for (k, value) in c.iter_mut().enumerate() {
                        let b = f32::from(base.data[k * region_pixels + bi]);
                        let f = f32::from(full.data[k * plane + i]);
                        *value = (b + (f - b) * m).round().clamp(0.0, 255.0) as u8;
                    }
                }
            }
            blend_into_ctx(
                canvas,
                ctx,
                layer,
                doc,
                clip,
                over,
                x as usize,
                y as usize,
                [
                    c[0] as f32 / 255.0,
                    c[1] as f32 / 255.0,
                    c[2] as f32 / 255.0,
                ],
                c[3] as f32 / 255.0,
            );
        }
    }
    true
}

#[cfg(test)]
mod tests {
    use super::*;
    use pictura_codec::LENS_CORRECTION_FILTER_NAME;
    use pictura_core::{BitDepth, ColorMode, FilterMask, LayerStack, SmartObject, SmartObjectKind};

    /// The profile slots after the dialog's 16: no sub-profile, no coefficients.
    const NO_PROFILE: [f64; 20] = [
        0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 1.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0,
        0.0, 0.0,
    ];

    /// A Lens Correction smart filter carrying `slots`, built through the codec
    /// so the options bytes are the ones a commit would write.
    fn lens_filter(slots: &[f64]) -> SmartFilter {
        let mut layer = pictura_codec::layer_from_parts(pictura_core::LayerParts {
            smart_object: Some({
                let mut so = SmartObject::default();
                so.kind = SmartObjectKind::Embedded;
                so.with_payload(b"8BPS\x00\x01x".to_vec())
            }),
            ..Default::default()
        });
        pictura_codec::attach_lens_correction_filter(&mut layer, slots, None).expect("attaches");
        layer.smart_object().expect("smart object").smart_filters[0].clone()
    }

    #[test]
    fn lens_correction_renders_the_chain() {
        let mut slots = vec![
            1.0, 0.0, 0.0, 1.0, 1.0, 0.0, 25.0, 0.0, 0.0, 0.0, 0.0, 50.0, 0.0, 0.0, 0.0, 100.0,
        ];
        slots.extend(NO_PROFILE);
        let filter = lens_filter(&slots);
        let base = PixelBuffer {
            width: 8,
            height: 8,
            channels: 4,
            data: (0..8 * 8 * 4)
                .map(|i| (i * 7) as u8)
                .collect::<Vec<u8>>()
                .into(),
        };
        let chained = apply_smart_filter_chain(&base, std::slice::from_ref(&filter), true);

        let params = LensCorrectionParams::from_slots(&slots).expect("maps");
        let mut expected = base.clone();
        pictura_filters::apply(&Filter::LensCorrection { params }, &mut expected).expect("applies");
        assert_eq!(chained.data.as_ref(), expected.data.as_ref());
        assert_ne!(chained.data.as_ref(), base.data.as_ref());
    }

    #[test]
    fn camera_raw_geometry_filter_keeps_the_layer_buffer_size() {
        let mut layer = pictura_codec::layer_from_parts(pictura_core::LayerParts {
            smart_object: Some({
                let mut so = SmartObject::default();
                so.kind = SmartObjectKind::Embedded;
                so.with_payload(b"8BPS\x00\x01x".to_vec())
            }),
            ..Default::default()
        });
        let settings = PicturaRawSettings {
            tools: pictura_core::RawTools {
                rotation: Some(1),
                ..Default::default()
            },
            ..Default::default()
        };
        pictura_codec::attach_pictura_raw_filter(&mut layer, &settings).expect("attaches");
        let filter = layer.smart_object().expect("smart object").smart_filters[0].clone();
        let base = translucent();
        let out = apply_smart_filter_chain(&base, std::slice::from_ref(&filter), true);
        assert_eq!((out.width, out.height), (base.width, base.height));
    }

    #[test]
    fn unmappable_slots_are_refused() {
        // A profile id past the bundled set makes the filter undecodable.
        let options = pictura_codec::write_descriptor(&pictura_codec::DescValue::Object {
            name: String::new(),
            class_id: b"x".to_vec(),
            items: vec![(b"Prof".to_vec(), pictura_codec::DescValue::Long(999))],
        });
        let filter = SmartFilter {
            filter_id: LENS_CORRECTION_FILTER_ID,
            name: LENS_CORRECTION_FILTER_NAME.to_string(),
            enabled: true,
            options: options.into(),
            ..Default::default()
        };
        assert!(decode_smart_filter(&filter).is_none());

        // A wrong slot count never reaches the mapping through the codec (decode
        // always returns 36), so check the mapping directly.
        assert!(LensCorrectionParams::from_slots(&[0.0; 15]).is_none());
    }

    fn base_buffer() -> PixelBuffer {
        PixelBuffer {
            width: 4,
            height: 4,
            channels: 4,
            data: (0..64).map(|i| (i * 7) as u8).collect::<Vec<u8>>().into(),
        }
    }

    fn distortion_filter() -> SmartFilter {
        let mut slots = vec![
            1.0, 0.0, 0.0, 1.0, 1.0, 0.0, 40.0, 0.0, 0.0, 0.0, 0.0, 50.0, 0.0, 0.0, 0.0, 100.0,
        ];
        slots.extend(NO_PROFILE);
        lens_filter(&slots)
    }

    #[test]
    fn the_chain_renders_through_the_mask() {
        let filter = distortion_filter();
        // The left column is masked out, the rest applies.
        let mut coverage = vec![255u8; 16];
        for y in 0..4 {
            coverage[y * 4] = 0;
        }
        let so = {
            let mut so = SmartObject::default();
            so.smart_filters = vec![filter.clone()];
            so.smart_filters_enabled = true;
            so.filter_mask_enabled = true;
            so.filter_mask_extend_with_white = true;
            so.filter_mask = Some(FilterMask {
                rect: PsdRect {
                    top: 0,
                    left: 0,
                    bottom: 4,
                    right: 4,
                },
                data: coverage.into(),
            });
            so
        };
        let base = base_buffer();
        let out = apply_masked_chain(&base, &so, [0, 0]);
        let filtered = apply_smart_filter_chain(&base, std::slice::from_ref(&filter), true);
        assert_ne!(
            filtered.data.as_ref(),
            base.data.as_ref(),
            "the filter changes pixels"
        );
        for y in 0..4usize {
            let i = y * 4;
            assert_eq!(
                out.data[i], base.data[i],
                "masked-out pixel keeps the source"
            );
            assert_eq!(
                out.data[i + 1],
                filtered.data[i + 1],
                "unmasked pixel is filtered"
            );
        }
    }

    #[test]
    fn a_layer_without_a_mask_is_unchanged() {
        let filter = distortion_filter();
        let so = {
            let mut so = SmartObject::default();
            so.smart_filters = vec![filter.clone()];
            so.smart_filters_enabled = true;
            so.filter_mask = None;
            so
        };
        let base = base_buffer();
        let out = apply_masked_chain(&base, &so, [0, 0]);
        let filtered = apply_smart_filter_chain(&base, std::slice::from_ref(&filter), true);
        assert_eq!(out.data.as_ref(), filtered.data.as_ref());
    }

    fn source_payload() -> Vec<u8> {
        let mut d = Document::new(4, 4, ColorMode::Rgb, BitDepth::Eight);
        let n = 4 * 4;
        for y in 0..4 {
            for x in 0..4 {
                let i = y * 4 + x;
                d.composite
                    .edit_data(|data| {
                        data[i] = (x * 60) as u8;
                    })
                    .expect("pixel edit preserves geometry");
                d.composite
                    .edit_data(|data| {
                        data[n + i] = (y * 60) as u8;
                    })
                    .expect("pixel edit preserves geometry");
                d.composite
                    .edit_data(|data| {
                        data[2 * n + i] = ((x + y) * 30) as u8;
                    })
                    .expect("pixel edit preserves geometry");
            }
        }
        pictura_codec::write_psd(&d).expect("source writes")
    }

    #[test]
    fn the_production_composite_honours_the_filter_mask() {
        let mut coverage = vec![255u8; 16];
        for y in 0..4 {
            coverage[y * 4] = 0;
        }
        let mut so = SmartObject::default();
        so.kind = SmartObjectKind::Embedded;
        so.set_payload(source_payload());
        so.smart_filters = vec![distortion_filter()];
        so.smart_filters_enabled = true;
        so.filter_mask_enabled = true;
        so.filter_mask = Some(FilterMask {
            rect: PsdRect {
                top: 0,
                left: 0,
                bottom: 4,
                right: 4,
            },
            data: coverage.into(),
        });
        let masked = pictura_codec::layer_from_parts(pictura_core::LayerParts {
            rect: PsdRect {
                top: 0,
                left: 0,
                bottom: 4,
                right: 4,
            },
            smart_object: Some(so.clone()),
            ..Default::default()
        });
        let mut plain_so = so.clone();
        plain_so.smart_filters.clear();
        plain_so.filter_mask = None;
        let plain = pictura_codec::layer_from_parts(pictura_core::LayerParts {
            rect: masked.rect,
            smart_object: Some(plain_so),
            ..Default::default()
        });
        let mut unmasked_so = so;
        unmasked_so.filter_mask = None;
        let unmasked = pictura_codec::layer_from_parts(pictura_core::LayerParts {
            rect: masked.rect,
            smart_object: Some(unmasked_so),
            ..Default::default()
        });
        let render = |layer: Layer| {
            let mut d = Document::new(4, 4, ColorMode::Rgb, BitDepth::Eight);
            d.layers = LayerStack::from_layers(vec![layer]);
            crate::composite_rgba(&d)
        };
        let masked_out = render(masked);
        let unmasked_out = render(unmasked);
        let plain_out = render(plain);
        assert_ne!(
            masked_out.data, unmasked_out.data,
            "the filter mask changes the composite"
        );
        for y in 0..4 {
            let i = y * 4;
            assert_eq!(
                masked_out.data[i], plain_out.data[i],
                "masked-out pixel keeps the unfiltered source"
            );
        }
    }

    fn generic_record(kinds: &[&str], gallery: bool) -> SmartFilter {
        let steps: Vec<_> = kinds
            .iter()
            .map(|kind| pictura_codec::FilterStep {
                kind: kind.to_string(),
                slots: catalogue::descriptor(kind).expect("kind").defaults(),
                ..Default::default()
            })
            .collect();
        SmartFilter {
            filter_id: PICTURA_FILTER_ID,
            name: "x".into(),
            enabled: true,
            options: pictura_codec::encode_pictura_filter(&steps, gallery).into(),
            ..Default::default()
        }
    }

    /// An 8x8 gradient whose right half is partly transparent.
    fn translucent() -> PixelBuffer {
        let mut data: Vec<u8> = (0..8 * 8 * 4).map(|i| (i * 11 % 251) as u8).collect();
        for y in 0..8 {
            for x in 0..8 {
                data[3 * 64 + y * 8 + x] = if x < 4 { 255 } else { 90 };
            }
        }
        PixelBuffer {
            width: 8,
            height: 8,
            channels: 4,
            data: data.into(),
        }
    }

    /// `base` filtered destructively, as a raster layer.
    fn destructive(base: &PixelBuffer, kinds: &[&str]) -> Vec<u8> {
        let plane = 64;
        let mut layer = pictura_codec::layer_from_parts(pictura_core::LayerParts {
            rect: PsdRect {
                top: 0,
                left: 0,
                bottom: 8,
                right: 8,
            },
            ..Default::default()
        });
        for (c, id) in [0i16, 1, 2, -1].into_iter().enumerate() {
            layer.channels_mut().push(Channel {
                id,
                data: base.data[c * plane..(c + 1) * plane].to_vec().into(),
            });
        }
        for kind in kinds {
            let filter = pictura_filters::catalogue::default_filter(
                catalogue::descriptor(kind).unwrap().kind,
            )
            .unwrap();
            crate::apply_filter(&mut layer, &filter, None, false).expect("applies");
        }
        let mut out = Vec::new();
        for id in [0i16, 1, 2, -1] {
            out.extend_from_slice(&layer.channels().iter().find(|c| c.id == id).unwrap().data);
        }
        out
    }

    #[test]
    fn generic_record_matches_destructive_apply() {
        let base = translucent();
        let record = generic_record(&["gaussian-blur"], false);
        assert!(matches!(
            decode_smart_filter(&record),
            Some(SmartFilterOp::Filters(_))
        ));
        let out = apply_smart_filter_chain(&base, std::slice::from_ref(&record), true);
        assert_ne!(
            out.data.as_ref(),
            base.data.as_ref(),
            "the blur changes pixels"
        );
        assert_eq!(out.data.to_vec(), destructive(&base, &["gaussian-blur"]));
    }

    #[test]
    fn gallery_steps_apply_in_order() {
        let base = translucent();
        let kinds = ["gaussian-blur", "emboss"];
        let record = generic_record(&kinds, true);
        let out = apply_smart_filter_chain(&base, std::slice::from_ref(&record), true);
        assert_eq!(out.data.to_vec(), destructive(&base, &kinds));
        assert_ne!(
            out.data.to_vec(),
            destructive(&base, &["emboss", "gaussian-blur"]),
            "the order matters"
        );
    }

    #[test]
    fn excluded_kind_is_undecodable() {
        let record = SmartFilter {
            filter_id: PICTURA_FILTER_ID,
            name: "Liquify".into(),
            enabled: true,
            options: pictura_codec::encode_pictura_filter(
                &[pictura_codec::FilterStep {
                    kind: "liquify".into(),
                    slots: Vec::new(),
                    ..Default::default()
                }],
                false,
            )
            .into(),
            ..Default::default()
        };
        assert!(decode_smart_filter(&record).is_none());
        let unknown = SmartFilter {
            options: pictura_codec::encode_pictura_filter(
                &[pictura_codec::FilterStep {
                    kind: "no-such-filter".into(),
                    slots: Vec::new(),
                    ..Default::default()
                }],
                false,
            )
            .into(),
            ..record
        };
        assert!(decode_smart_filter(&unknown).is_none());
    }

    fn as_layer(buffer: &PixelBuffer) -> Layer {
        let plane = buffer.pixel_count();
        let mut layer = pictura_codec::layer_from_parts(pictura_core::LayerParts {
            rect: PsdRect {
                top: 0,
                left: 0,
                bottom: buffer.height as i32,
                right: buffer.width as i32,
            },
            ..Default::default()
        });
        for (c, id) in [0i16, 1, 2, -1].into_iter().enumerate() {
            layer.channels_mut().push(Channel {
                id,
                data: buffer.data[c * plane..(c + 1) * plane].to_vec().into(),
            });
        }
        layer
    }

    fn fade_reference(
        input: &PixelBuffer,
        output: &PixelBuffer,
        mode: BlendMode,
        opacity: u8,
    ) -> PixelBuffer {
        let faded = pictura_filters::fade_layer(
            &as_layer(input),
            &as_layer(output),
            &pictura_filters::Fade { opacity, mode },
        );
        let plane = input.pixel_count();
        let mut data = vec![0u8; 4 * plane];
        for (c, id) in [0i16, 1, 2, -1].into_iter().enumerate() {
            let channel = faded
                .channels()
                .iter()
                .find(|channel| channel.id == id)
                .expect("channel");
            data[c * plane..(c + 1) * plane].copy_from_slice(&channel.data.as_slice()[..plane]);
        }
        PixelBuffer {
            width: input.width,
            height: input.height,
            channels: 4,
            data: data.into(),
        }
    }

    #[test]
    fn blend_mode_and_opacity_shape_the_chain() {
        let base = translucent();
        let mut record = generic_record(&["gaussian-blur"], false);
        let filtered = apply_smart_filter_chain(&base, std::slice::from_ref(&record), true);
        assert_eq!(
            filtered.data.to_vec(),
            destructive(&base, &["gaussian-blur"])
        );

        record.opacity = 0;
        let none = apply_smart_filter_chain(&base, std::slice::from_ref(&record), true);
        assert_eq!(none.data, base.data, "opacity 0 is the exact input");

        record.blend_mode = BlendMode::Multiply;
        record.opacity = 50;
        let blended = apply_smart_filter_chain(&base, std::slice::from_ref(&record), true);
        assert_eq!(
            blended.data,
            fade_reference(&base, &filtered, BlendMode::Multiply, 50).data,
            "Multiply at 50% matches Fade semantics"
        );

        record.blend_mode = BlendMode::Normal;
        let faded = apply_smart_filter_chain(&base, std::slice::from_ref(&record), true);
        assert_eq!(
            faded.data,
            fade_reference(&base, &filtered, BlendMode::Normal, 50).data,
            "Normal at 50% matches Fade semantics"
        );
    }

    #[test]
    fn bake_applies_blend_options() {
        let base = translucent();
        let mut record = generic_record(&["gaussian-blur"], false);
        record.blend_mode = BlendMode::Multiply;
        record.opacity = 50;
        let mut so = SmartObject::default();
        so.smart_filters = vec![record.clone()];
        so.smart_filters_enabled = true;
        let layer = pictura_codec::layer_from_parts(pictura_core::LayerParts {
            rect: PsdRect {
                top: 0,
                left: 0,
                bottom: 8,
                right: 8,
            },
            smart_object: Some(so),
            ..Default::default()
        });
        let plane = base.pixel_count();
        let channels: Vec<Channel> = [0i16, 1, 2, -1]
            .into_iter()
            .enumerate()
            .map(|(c, id)| Channel {
                id,
                data: base.data[c * plane..(c + 1) * plane].to_vec().into(),
            })
            .collect();
        let baked = bake_smart_source_preview(&layer, channels).expect("bakes");
        let expected = apply_smart_filter_chain(&base, &[record], true);
        for (c, id) in [0i16, 1, 2, -1].into_iter().enumerate() {
            let channel = baked
                .iter()
                .find(|channel| channel.id == id)
                .expect("baked channel");
            assert_eq!(
                channel.data.as_slice(),
                &expected.data[c * plane..(c + 1) * plane]
            );
        }
    }

    #[test]
    fn bake_refuses_malformed_preserved_blend_options() {
        use pictura_codec::DescValue;
        let desc = DescValue::Object {
            name: String::new(),
            class_id: b"null".to_vec(),
            items: vec![(
                b"filterFX".to_vec(),
                DescValue::Object {
                    name: String::new(),
                    class_id: b"null".to_vec(),
                    items: vec![(
                        b"filterFXList".to_vec(),
                        DescValue::List(vec![DescValue::Object {
                            name: String::new(),
                            class_id: b"null".to_vec(),
                            items: vec![
                                (b"filterID".to_vec(), DescValue::Long(4242)),
                                (
                                    b"blendOptions".to_vec(),
                                    DescValue::Object {
                                        name: String::new(),
                                        class_id: b"null".to_vec(),
                                        items: vec![(
                                            b"Md  ".to_vec(),
                                            DescValue::Enum {
                                                kind: b"BlnM".to_vec(),
                                                value: b"Zzzz".to_vec(),
                                            },
                                        )],
                                    },
                                ),
                            ],
                        }]),
                    )],
                },
            )],
        };
        let mut data = b"soLD".to_vec();
        data.extend_from_slice(&4u32.to_be_bytes());
        data.extend_from_slice(&pictura_codec::write_descriptor(&desc));
        while !data.len().is_multiple_of(4) {
            data.push(0);
        }
        let mut so = SmartObject::default();
        so.config_descriptor = data.into();
        let layer = pictura_codec::layer_from_parts(pictura_core::LayerParts {
            rect: PsdRect {
                top: 0,
                left: 0,
                bottom: 8,
                right: 8,
            },
            smart_object: Some(so),
            ..Default::default()
        });
        let base = translucent();
        let plane = base.pixel_count();
        let channels: Vec<Channel> = [0i16, 1, 2, -1]
            .into_iter()
            .enumerate()
            .map(|(c, id)| Channel {
                id,
                data: base.data[c * plane..(c + 1) * plane].to_vec().into(),
            })
            .collect();
        assert!(
            bake_smart_source_preview(&layer, channels).is_none(),
            "a malformed preserved blendOptions refuses to bake"
        );
    }

    #[test]
    fn typed_blend_change_invalidates_chain_cache() {
        let mut so = SmartObject::default();
        so.kind = SmartObjectKind::Embedded;
        so.set_payload(source_payload());
        so.smart_filters = vec![distortion_filter()];
        so.smart_filters_enabled = true;
        let layer = |object: SmartObject| {
            pictura_codec::layer_from_parts(pictura_core::LayerParts {
                rect: PsdRect {
                    top: 0,
                    left: 0,
                    bottom: 4,
                    right: 4,
                },
                smart_object: Some(object),
                ..Default::default()
            })
        };
        let render = |object: SmartObject| {
            let mut doc = Document::new(4, 4, ColorMode::Rgb, BitDepth::Eight);
            doc.layers = LayerStack::from_layers(vec![layer(object)]);
            crate::composite_rgba(&doc)
        };
        let mut plain = so.clone();
        plain.smart_filters.clear();
        let plain_out = render(plain);
        let full = render(so.clone());
        let mut faded = so;
        faded.smart_filters[0].opacity = 0;
        let faded_out = render(faded);
        assert_ne!(
            full.data, plain_out.data,
            "the filter changes the composite"
        );
        assert_eq!(
            faded_out.data, plain_out.data,
            "the typed opacity edit invalidates the chain cache"
        );
    }
}
