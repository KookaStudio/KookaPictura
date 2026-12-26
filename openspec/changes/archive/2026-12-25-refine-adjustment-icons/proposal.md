# Proposal

## Why

Issue #819 calls for reviewing five adjustment icons against CS6. The Sol
migration already replaced four. Gradient Map still displays three discrete
bands, which suggest posterization.

## What Changes

Show a smooth horizontal ramp in a wide frame for Gradient Map. Preserve the
square Gradient fill and the Sol sun, triangle and scales. Keep all five IDs,
bindings and source credits.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `ui/icon-assets` distinguishes Gradient Map from Gradient fill at panel size.

## Impact

The desktop SVG, website mirror, generated icon review and Qt icon tests change.
Panel commands, layout and dependencies stay unchanged.
