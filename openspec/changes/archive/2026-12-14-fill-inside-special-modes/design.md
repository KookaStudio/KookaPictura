# Design: fill-inside-special-modes

## Blend function

`pictura_core::blend::blend_fill(mode, cb, cs, fill)` is `blend` with Fill
applied inside the blend. For a mode outside the eight, or for `fill >= 1`, it
returns `blend` unchanged. Otherwise the source is remapped toward the mode's
neutral colour before the plain formula runs:

| Modes | Remapped source |
|---|---|
| Color Burn, Linear Burn | `1 − f·(1 − cs)` (toward white) |
| Color Dodge, Linear Dodge, Difference | `f·cs` (toward black) |
| Vivid Light, Linear Light | `0.5 + f·(cs − 0.5)` (toward grey) |

Hard Mix has no neutral colour, so it uses `clamp((cb − f·(1 − cs)) / (1 − f))`
instead. This is Linear Burn at Fill `f`, divided by `1 − f`. It equals `cb` at
`f = 0`, `clamp(2cb + cs − 1)` at `f = ½`, and `clamp(3cb − 2(1 − cs))` at `f = ⅔`.
The ⅔ form is the one Krita ships as "Hard Mix Softer (Photoshop)". The formula
tends to the binary threshold as `f → 1`. Every form returns `cb` at Fill 0, so
a fill-inside layer at Fill 0 leaves the backdrop alone.

## Compositing

The general kernel (`blend_into_row_ctx`, and its legacy test oracle) leaves
Fill out of the content weight for these modes. It passes Fill to
`blend_parts_row_fill`. With `as` the weight without Fill and `af = as·f`, the
pixel is:

```
ao = af + ab·(1 − af)
co = ((1 − ab)·af·cs + as·ab·B_f + (1 − as)·ab·cb) / ao
```

Over an opaque backdrop the result is `lerp(cb, B_f, as)`. Over transparency,
the layer covers `af`, as it does in any other mode. At `f = 1` the expression
is the existing one, term for term. The Normal-mode row kernels never see these
modes, so they are untouched. Effects keep `blend_parts_row` (Fill 1).

The WGSL `cs_main` mirrors this in both its pixel branch and its adjustment
branch. For other modes `af == as`, so the GPU arithmetic is unchanged.

## Oracle

Adobe's formulas are closed, so parity is approximate and marked `ponytail:`.
The automated checks pin the formulas, the Fill 0 and Fill 1 identities, the
difference between Fill and Opacity, transparency coverage, and GPU/CPU parity.
A side-by-side check against Photoshop CS6 is a manual row.
