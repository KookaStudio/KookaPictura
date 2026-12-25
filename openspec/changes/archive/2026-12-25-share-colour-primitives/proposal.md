# Proposal

## Why

Adjustment, filter, selection and paint code maintain separate colour conversions. Issue #1852 calls for one engine API that makes white point, sample scale and rounding explicit so sharing a formula does not change pixel values.

## What Changes

- Expose HSL, HSV, selectable D50/D65 Lab and Rec.601 luma primitives in `pictura-color`.
- Replace private conversion code and matching luma coefficients across engine operations, including photorust filters.
- Preserve D50 readouts, D65 Match Color statistics and output, operation-specific weights, and existing public entry points.

## Capabilities

### New Capabilities

### Modified Capabilities

- `color/color-model-conversions` gains scalar conversion interfaces for engine operations alongside the existing D50 and CMYK readout contract.

## Impact

Adjust and filters already consume color. Select, paint and render gain workspace dependencies on color. Color re-exports the shared Rec.601 definitions from core. Codec uses the same coefficients for palette sorting and BT.601 matrices. No new third-party packages, UI changes, document changes or golden updates are planned.
