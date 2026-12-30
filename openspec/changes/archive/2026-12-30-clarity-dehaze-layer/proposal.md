# Clarity and Dehaze layer

## Why

P-FLT-40 (#1516) tracks the missing ability to edit midtone contrast and haze together without changing source pixels.

## What Changes

Add one layer-only catalogue entry, two Properties controls, CPU rendering and editable PSD/PSB persistence. Update the panel and menu counts and the differential oracle classification.

## Capabilities

### New Capabilities

- `imaging/clarity-dehaze-layer` covers controls, rendering and persistence.

### Modified Capabilities

- `imaging/adjustment-catalogue` adds a layer-only row.
- `imaging/adjustment-layers` expands layer creation.
- `ui/adjustments-panel` appends the tile and menu entry.
- `imaging/image-adjustments` classifies the new engine variant.

## Impact

Core, codec, adjustment, render, script and app tests change. Existing files are unaffected. No new dependencies.
