use super::legacy::{decode_legacy_effects, LegacyEffects};
use super::*;
use crate::composite::desc_item;

pub(crate) const MAX_STYLE_INSTANCES: usize = 10;

pub(crate) fn repeat_list_key(family: &[u8]) -> Option<&'static [u8]> {
    Some(match family {
        b"DrSh" => b"picturaDropShadowInstances",
        b"IrSh" => b"picturaInnerShadowInstances",
        b"FrFX" => b"picturaStrokeInstances",
        b"SoFi" => b"picturaColorOverlayInstances",
        b"GrFl" => b"picturaGradientOverlayInstances",
        _ => return None,
    })
}

fn extras<T>(
    top: Option<&DescValue>,
    family: &[u8],
    decode: impl FnMut(&DescValue) -> Option<T>,
) -> Vec<T> {
    let Some(DescValue::List(items)) =
        top.and_then(|t| repeat_list_key(family).and_then(|key| desc_item(t, key)))
    else {
        return Vec::new();
    };
    items
        .iter()
        .take(MAX_STYLE_INSTANCES - 1)
        .filter_map(decode)
        .collect()
}

/// The effect families for one layer, in authored order within each repeatable family.
#[derive(Debug, Default, Clone, PartialEq)]
pub(crate) struct LayerEffects {
    pub drop_shadow: Option<DropShadow>,
    pub drop_shadow_extra: Vec<DropShadow>,
    pub outer_glow: Option<OuterGlow>,
    pub inner_shadow: Option<InnerShadow>,
    pub inner_shadow_extra: Vec<InnerShadow>,
    pub inner_glow: Option<InnerGlow>,
    pub bevel: Option<BevelEmboss>,
    pub satin: Option<Satin>,
    pub stroke: Option<Stroke>,
    pub stroke_extra: Vec<Stroke>,
    pub color_overlay: Option<ColorOverlay>,
    pub color_overlay_extra: Vec<ColorOverlay>,
    pub gradient_overlay: Option<GradientOverlay>,
    pub gradient_overlay_extra: Vec<GradientOverlay>,
    pub pattern_overlay: Option<PatternOverlay>,
}

impl LayerEffects {
    /// The shipped `lfx2` decoders, one per effect.
    fn from_lfx2(layer: &Layer, top: Option<&DescValue>) -> Self {
        Self {
            drop_shadow: decode_drop_shadow(layer),
            drop_shadow_extra: extras(top, b"DrSh", shadows::decode_drop_shadow_object),
            outer_glow: decode_outer_glow(layer),
            inner_shadow: decode_inner_shadow(layer),
            inner_shadow_extra: extras(top, b"IrSh", shadows::decode_inner_shadow_object),
            inner_glow: decode_inner_glow(layer),
            bevel: decode_bevel_emboss(layer),
            satin: decode_satin(layer),
            stroke: decode_stroke(layer),
            stroke_extra: extras(top, b"FrFX", strokes::decode_stroke_object),
            color_overlay: decode_color_overlay(layer),
            color_overlay_extra: extras(top, b"SoFi", overlays::decode_color_overlay_object),
            gradient_overlay: decode_gradient_overlay(layer),
            gradient_overlay_extra: extras(top, b"GrFl", overlays::decode_gradient_overlay_object),
            pattern_overlay: decode_pattern_overlay(layer),
        }
    }

    /// The legacy `lrFX` mapping; the effects with no legacy record stay absent.
    fn from_legacy(legacy: LegacyEffects) -> Self {
        Self {
            drop_shadow: legacy.drop_shadow,
            drop_shadow_extra: Vec::new(),
            outer_glow: legacy.outer_glow,
            inner_shadow: legacy.inner_shadow,
            inner_shadow_extra: Vec::new(),
            inner_glow: legacy.inner_glow,
            bevel: legacy.bevel,
            satin: None,
            stroke: None,
            stroke_extra: Vec::new(),
            color_overlay: legacy.color_overlay,
            color_overlay_extra: Vec::new(),
            gradient_overlay: None,
            gradient_overlay_extra: Vec::new(),
            pattern_overlay: None,
        }
    }
}

/// Resolve a layer's effects once. A present `lfx2` block is authoritative and
/// ignores the legacy block entirely; otherwise the mapped legacy `lrFX` set is
/// used. Both are never combined. An `lfx2` whose `masterFXSwitch` is off
/// (Hide All Effects) draws nothing.
pub(crate) fn decode_layer_effects(layer: &Layer) -> LayerEffects {
    if let Some(block) = layer.extra_block(b"lfx2") {
        let top = block
            .data
            .get(4..)
            .and_then(|body| pictura_codec::read_descriptor(body).ok());
        if matches!(
            top.as_ref()
                .and_then(|object| desc_item(object, b"masterFXSwitch")),
            Some(DescValue::Bool(false))
        ) {
            return LayerEffects::default();
        }
        LayerEffects::from_lfx2(layer, top.as_ref())
    } else {
        decode_legacy_effects(layer)
            .map(LayerEffects::from_legacy)
            .unwrap_or_default()
    }
}

impl LayerEffects {
    pub(crate) fn drop_shadows(&self) -> impl Iterator<Item = &DropShadow> {
        self.drop_shadow.iter().chain(&self.drop_shadow_extra)
    }

    pub(crate) fn inner_shadows(&self) -> impl Iterator<Item = &InnerShadow> {
        self.inner_shadow.iter().chain(&self.inner_shadow_extra)
    }

    pub(crate) fn strokes(&self) -> impl Iterator<Item = &Stroke> {
        self.stroke.iter().chain(&self.stroke_extra)
    }

    pub(crate) fn color_overlays(&self) -> impl Iterator<Item = &ColorOverlay> {
        self.color_overlay.iter().chain(&self.color_overlay_extra)
    }

    pub(crate) fn gradient_overlays(&self) -> impl Iterator<Item = &GradientOverlay> {
        self.gradient_overlay
            .iter()
            .chain(&self.gradient_overlay_extra)
    }
}
