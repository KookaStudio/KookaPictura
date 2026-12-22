//! Whether a layer's effect passes read document position (#1956).

use pictura_core::Layer;

use super::LayerEffects;
use super::StrokeFill;

/// Whether `layer`'s passes depend on the layer only relative to its origin,
/// so passes built at one origin are the passes at another shifted by the
/// offset (away from the canvas edge, which clips every effect's source).
/// False for content other than plain pixels, with Transparency Shapes Layer
/// off (the canvas is then the source), with a filling vector mask (its path
/// stays put when the pixels move), and when an enabled effect reads
/// document coordinates: an unaligned gradient, an unlinked bevel texture, a
/// pattern, or Noise, which dithers by document `x, y`.
pub(crate) fn translation_invariant(layer: &Layer, effects: &LayerEffects) -> bool {
    if !layer.transparency_shapes
        || layer
            .vector_mask
            .as_ref()
            .is_some_and(|mask| mask.has_fill())
        || !crate::layer_source::key::plain_pixels(layer)
        || super::reads_pattern(layer, effects)
    {
        return false;
    }
    let on = |enabled: bool, present: bool| enabled && present;
    let quiet = |noise: f32| noise == 0.0;
    effects
        .drop_shadows()
        .filter(|e| on(e.enabled, e.present))
        .all(|e| quiet(e.noise))
        && effects
            .inner_shadows()
            .filter(|e| on(e.enabled, e.present))
            .all(|e| quiet(e.noise))
        && effects
            .outer_glow
            .as_ref()
            .filter(|e| on(e.enabled, e.present))
            .is_none_or(|e| quiet(e.noise))
        && effects
            .inner_glow
            .as_ref()
            .filter(|e| on(e.enabled, e.present))
            .is_none_or(|e| quiet(e.noise))
        && effects
            .gradient_overlays()
            .filter(|e| on(e.enabled, e.present))
            .all(|e| e.align_with_layer)
        && effects
            .strokes()
            .filter(|e| on(e.enabled, e.present))
            .all(|e| match &e.fill {
                StrokeFill::Gradient {
                    align_with_layer, ..
                } => *align_with_layer,
                StrokeFill::Solid(_) | StrokeFill::Pattern { .. } => true,
            })
        && effects
            .bevel
            .as_ref()
            .filter(|e| on(e.enabled, e.present))
            .and_then(|e| e.texture.as_ref())
            .is_none_or(|texture| texture.linked)
}
