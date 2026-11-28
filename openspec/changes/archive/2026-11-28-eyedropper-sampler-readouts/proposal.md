# Proposal

## Why

The paint outline remains visible while the temporary Eyedropper owns the pointer, and the Info panel combines saved sampler values into one text label with no independent readout controls.

## What Changes

- Hide the brush outline during eligible temporary Eyedropper hover and gestures, restore or clear it at ownership transitions, cancel sampling on focus loss, retain captured drags through pointer leave and re-entry, and retain other tools' Alt behavior.
- Present one compact, independently configurable Info readout cell for each saved sampler in canvas numbering order, with independent menus, live marker-drag updates, two columns when space permits and a one-column fallback.
- Reuse existing supported colour conversions and depth formatting; do not present aliased Proof Color or active-layer Opacity as sampled results.
- Add Qt interaction coverage for gesture ownership, lifecycle, layout, data refresh, mode independence and supported-depth behavior.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `tools/eyedropper-modifiers`: brush outline follows temporary Eyedropper ownership.
- `ui/info-histogram-panel`: independent saved-sampler cells and their readout behavior.

## Impact

The canvas tool router and brush outline, Info panel widgets and colour formatting, and their Qt Test suites. No new dependencies or document-format changes.
