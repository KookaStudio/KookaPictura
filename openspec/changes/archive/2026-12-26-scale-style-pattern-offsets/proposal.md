## Why

Scaling a positioned pattern changes its alignment because the style scaler skips the phase point (#606, PR #2026).

## What Changes

Scale both pattern axes and the corresponding tile scale for Pattern Overlay and Bevel Texture.

## Capabilities

### Modified Capabilities

- `compositing/layer-style-authoring` keeps pattern placement proportional when scaling effects.

## Impact

Shared style scaling in pictura-render, including reduced move previews and Image Size.
