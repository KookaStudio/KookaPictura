# Design

## Context

The controller carries a single QColor across strokes; Alt-click reads one composite pixel. The paint engine has a single plain-tip reservoir and per-bristle reservoirs, and Sample All Layers separately supplies a stroke-start pickup snapshot. See proposal.md for scope.

## Goals / Non-Goals

Preserve sampled spatial variation through the tool-to-engine boundary, strokes, and carry, while retaining the existing pickup behavior. Claims of pixel-exact Adobe parity are out of scope.

## Decisions

Represent a sampled load as bounded tip-local colour data with alpha and a representative colour for the swatch; use a uniform load for foreground, Load Brush, Clean Brush and solid-only sampling. Capture the region at Alt-click, not per dab, so painting does not mutate the source. Map tip-local positions to deposit positions and bristle positions; continue the existing wet pickup and depletion rules. An average-only representation cannot preserve spatial variation. Sampling and interpolation are behavioural approximations, as Adobe's algorithm is closed.

Keep the new option in Mixer options and wire its check state in the existing load menu. Solid mode affects subsequent sampling, not an already loaded brush. Preserve the existing Sample All Layers pickup path independently of loading. Bound carried pigment to a 64 × 64 tip-local grid, clip source sampling to the document and preserve alpha at edges; this caps per-dab bristle work at 4096 samples times track count and approximates fine texture. An all-transparent sample leaves the existing load unchanged.

## Risks / Trade-offs

- [Unknown Adobe load resampling and pigment math] → document the approximation and test qualitative variation and deterministic output.
- [Carry, clean and foreground loading can leave stale texture] → exercise replacements and consecutive strokes.
- [Large tips and partial transparency] → bound the captured area and use alpha-aware averaging.

## Migration Plan

Session-only state needs no file migration. Revert the change to restore flat loads.

Route Mixer shortcuts only while the Mixer tool owns canvas keyboard input. Unmodified digits adjust Wet, Shift digits Flow, and Alt+Shift digits Mix. Quick unmodified 00 resets Wet and Mix. Reuse existing numeric-entry timing and percentage conventions where available; do not intercept text fields or other tools' shortcuts. The user resolved the conflicting short-form documentation in favour of Adobe's published shortcut table: Shift is Flow and Alt+Shift is Mix.
