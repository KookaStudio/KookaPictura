## Why

Mask edits can reset Properties to the adjustment page. Rasterizing a vector mask can leave the raster editor visible without targeting its coverage. Section headers can capture Space after a mouse click.

## What Changes

Track layer identity through edits and reorders. Route fallback selections through Layers. Allow rasterization into an existing raster mask and preserve canvas shortcuts.

## Capabilities

### Modified Capabilities

- `ui/adjustment-properties-targets` specifies editor continuity and fallback selection.

## Impact

In-memory layer identity, edit and duplicate handling, layer rows, Properties and Qt coverage. No new dependencies or PSD format changes.
