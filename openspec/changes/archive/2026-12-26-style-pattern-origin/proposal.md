## Why

Pattern Overlay can display a saved offset but cannot reset it. Bevel Texture lacks positioning in the dialog (#606).

## What Changes

Add canvas positioning and Snap To Origin to Pattern Overlay and Bevel Texture.

## Capabilities

### Modified Capabilities

- `ui/layer-style-dialog` gains pattern positioning.

## Impact

Qt Layer Style dialog, style descriptors and CPU bevel relief.
