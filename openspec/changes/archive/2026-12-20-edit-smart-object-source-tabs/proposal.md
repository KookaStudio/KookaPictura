## Why

A Smart Object thumbnail currently opens Layer Style. Embedded sources already have an editor workflow through the menu, but Edit Contents cannot open a linked source in a document tab.

## What Changes

Route a Smart Object thumbnail double-click through Edit Contents. Open embedded raster document contents temporarily and supported local linked raster documents at their original path after authorization. Apply a successful in-place linked save to the parent previews.

## Capabilities

### Modified Capabilities

- `compositing/smart-object-layer-actions`
- `interop/linked-smart-object-refresh`
- `ui/layers-panel`

## Impact

The Layers gesture and existing commands use the same source eligibility. The document coordinator tracks linked editor tabs and refreshes the authorized parent source after the existing saver succeeds.
