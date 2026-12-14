# Proposal: fill-inside-special-modes

## Why

Issue #1835 (point 2) reports that a fill layer in Hard Mix at Opacity 100 %
and Fill 50 % looks rough and posterised. Photoshop renders the same layer as a
smooth, high-contrast image. Linear Light, Color Dodge, Vivid Light and
Difference also differ from Photoshop at reduced Fill. Pictura applies Fill as
plain coverage, the same way as Opacity. For eight modes, Photoshop applies Fill
inside the blend instead.

## What Changes

- For Color Burn, Linear Burn, Color Dodge, Linear Dodge, Vivid Light, Linear
  Light, Hard Mix and Difference, the layer's Fill enters the blend function
  instead of scaling the source alpha. Fill pulls the source toward the mode's
  neutral colour. Hard Mix softens its threshold into a ramp, so at Fill 50 % it
  is `clamp(2·Cb + Cs − 1)`.
- Over a transparent backdrop the layer's coverage still scales by Fill.
- Fill 100 % and every other mode are unchanged.
- The CPU compositor and the GPU shader both change, so the canvas, exports and
  flattening agree.
- The formulas are community reverse-engineered approximations, marked as
  approximate in code and docs.
- `docs/05-layers/blend-modes.md` records the fill-inside rule (TASK-ALLOWS-DOCS).

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `compositing/blend-modes`: adds "Fill acts inside the blend for eight modes".

## Impact

- `crates/pictura-core/src/blend.rs`: `BlendMode::fill_inside` and `blend_fill`.
- `crates/pictura-render/src/composite_rows.rs` and `composite_blend.rs`: the
  general CPU kernel passes Fill into the blend for these modes.
- `crates/pictura-render/src/gpu/shader.rs`: the same rule in WGSL.
- Tests in `pictura-core`, `pictura-render` and the GPU parity suite.
- No new dependencies.
