# Design

## Context

The D50 model in `pictura-color` implements the ICC connection space. Match Color computes statistics over normalized RGB using an independent D65 matrix. Adjust and HDR toning use double precision HSL. Color Range and brush dynamics use single precision HSL and HSV respectively.

## Goals / Non-Goals

Keep sample values, thresholds, alpha handling and stored statistics stable. Exclude UI work, profile changes, new Adobe parity claims and changes to operation-specific weighting.

## Decisions

- Add a white-point parameter to shared unit RGB ↔ Lab conversions. Keep the existing public Lab functions as documented D50 wrappers. Route Match Color statistics and both directions of transfer through D65. Preserve each matrix, transfer curve, breakpoint and clamp order. Switching Match Color to D50 would change the meaning of existing statistics.
- Expose scalar HSL and HSV functions using degrees and unit components. Preserve the existing precision, grey thresholds, hue wrap order and byte rounding for each path. Keep buffer traversal, brush alpha, band membership and jitter in callers. Separate precision-specific entry points avoid rounding differences near selection thresholds.
- Define Rec.601 coefficients and byte arithmetic in core and re-export them through color. Derive single precision coefficients from the same values. Evaluate samples at caller precision in their input scale. Keep normalization and operation-specific quantization at their existing stage. Core keeps its rounded byte API without depending on Little CMS. Select, paint, render and codec consume color directly. Mode conversion retains exact integer rounding and Blend If keeps green-anchored threshold arithmetic.
- Keep the W3C nonseparable blend weights (0.30, 0.59, 0.11) in core. They differ from Rec.601. Retain distinct formulas such as linear-light luminance.

## Risks / Trade-offs

- Rounding drift → pin boundary results and Match Color output using pre-migration examples. Keep existing goldens unchanged.
- Dependency direction → color depends on core so the byte helper packages with core. Render already uses color transitively and names it directly for the scalar APIs.

## Migration Plan

Add regression cases, expose the shared functions and migrate callers by conversion family. Keep public wrappers throughout. Reverting the migration and new interfaces together restores local implementations without any document conversion.
