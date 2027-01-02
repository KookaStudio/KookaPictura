# Proposal

## Why

In #473 Basic Auto clears edits, several Detail and Effects controls store values without changing pixels, and some adjustments give misleading preview feedback. The classic Camera Raw interface needs controls that show the effect the user will apply.

## What Changes

- Derive Auto tone from image content and keep Default independent. Support reversible panel comparison.
- Render fractional sharpening, noise reduction refinements, grain size and roughness, vignette shape, style and highlight protection.
- Plot the parametric response, switch the active color mix, and preview split hues temporarily with Alt.
- Move and resize Lens hue intervals while retaining untouched legacy settings.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `ui/pictura-raw-dialog` covers panel interactions, control dependencies and temporary previews.
- `codec/pictura-raw` covers deterministic Detail and Effects rendering.

## Impact

Qt Raw adjustment panels, shared controls, dialog integration, CPU adjustment stages, Qt and Rust tests. Existing image settings retain their keys. Processing changes can affect previously inert settings on reopening.

## Confirmed extension

Include late-CC Texture, treatment, profiles, source-aware WB, chromatic aberration, lens profile amounts, image-derived Upright, Guided corrections and process-sensitive rendering. Keep the reference layout for existing controls. The new profile format is a Pictura approximation.
