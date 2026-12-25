# Proposal

## Why

Issue #1854 identifies six save paths that independently decide whether retained source planes still represent the working pixels. CMYK layer writes can accept a stale identity hint or discard an exact encoding solely because the working storage changed.

## What Changes

- Give composite and layer writers one codec interface for choosing retained bytes or encoding the current pixels.
- Validate source geometry, depth, channel layout and conversion context before relying on cached matches.
- Preserve the existing mode-specific fallbacks, source precision and PSD/PSB layout.

## Capabilities

### New Capabilities

- `codec/retained-source-planes` defines the conditions under which cached evidence can safely replace a forward comparison during save.

### Modified Capabilities

None. The output rules in `codec/psd-color-modes` and `codec/psd-bit-depth` remain in force.

## Impact

The change affects pictura-codec save paths, pictura-core source storage access and their Rust tests. Image resources (#1347), UI, dependencies and file formats are outside scope.
