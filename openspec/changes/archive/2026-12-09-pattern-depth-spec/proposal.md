# Proposal

## Why

The `.pat` and `Patt` decoder now supports every documented pattern mode and
precision, but the `imaging/adjustment-layer-rendering` contract still says only
8-bit RGB and grayscale planes decode and that non-8-bit planes are skipped
(`#1790`, PR #1803 review).

## What Changes

- Replace the pattern-library requirement with the new mode and precision
  coverage, indexed palettes and transparency, pixel-depth selection, and
  normalization rules.
- Replace the "Non-8-bit pattern planes are skipped" scenario with scenarios
  for modes, precisions, indexed palettes and mismatched depth fields.

## Impact

`openspec/specs/imaging/adjustment-layer-rendering/spec.md`. No code change; the
decoder and its tests already ship.
