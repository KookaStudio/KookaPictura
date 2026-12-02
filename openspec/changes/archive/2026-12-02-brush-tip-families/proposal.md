# Proposal

## Why

Imported sampled brushes can already stamp their masks, and bristle brushes ship. Issue #493 covers the remaining tip families and lets users create a reusable sampled brush from an image selection.

## What Changes

- Enable Edit > Define Brush Preset for bounded image selections. Store the sampled coverage in the existing brush preset library.
- Expose Use Sample Size and fixed hardness for sampled brushes.
- Add erodible tips with shape, softness, live wear, and Sharpen Tip controls.
- Add pressure-sensitive spray tips with distortion, granularity, and spatter controls. Keep the existing stationary build-up control independent.

## Capabilities

### New Capabilities

- `tools/brush-tip-families` defines authored samples, erodible tips, and airbrush tips in the brush workflow.

### Modified Capabilities

## Impact

The existing brush preset codec and CPU stroke engine supply the sampled path. The Brush panel and picker gain controls for sample size and the new procedural families. The approximations live in the existing paint crate. Bristle follow-ups, ABR compatibility, and Brush Presets panel work retain their own issues.
