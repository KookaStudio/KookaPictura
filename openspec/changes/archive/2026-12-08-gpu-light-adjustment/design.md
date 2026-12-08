# Design

## Context

- `inline_params` returns `(kind, p0, p1, p2)` as integers, written straight
  into the blend uniform. Light has six real-valued controls (Exposure in
  fractional EV), which do not fit.
- Light's tone bands read the pixel's RGB mean, so the per-channel lookup-table
  route that Exposure uses cannot express it.
- The CPU composites an 8-bit Light layer through `pictura_adjust::light`:
  `v / 255` as `f32`, `LightKernel::pixel` (gain and Hermite in `f64`, bands in
  `f32`), then `(v * 255).round()`.

## Decisions

### D1 A typed inline payload

`InlineAdjust { kind: u32, ints: [i32; 3], floats: [f32; 6] }` replaces the
tuple through `inline_params`, `AdjustmentPlan::Inline`, and `dispatch`. The
uniform appends `f0`…`f5` after `text_on`: 24 scalar fields, 96 bytes, a
multiple of 16 so no padding is needed. Integer kinds leave the floats at 0.

### D2 Light carries its raw controls

The floats are `exposure`, `contrast / 100`, then the four bands `/ 100`, the
same values `LightKernel::new` derives. The shader computes `exp2(exposure)` and
skips a stage when its values are exactly 0, as `LightKernel` does, so a neutral
Light layer is an exact identity on the GPU too.

### D3 Same rounding as the 8-bit CPU path

The branch starts from the quantized canvas byte (`to_f(quant(v))`, like the
other inline kinds) and ends with `to_f(quant(out))`, so the blend sees the
same 8-bit value the CPU blends. The remaining differences are `f32` against
`f64` in the gain and Hermite stages and WGSL's half-to-even `round`, both
under one LSB at 8 bits.

### D4 Kind id 8

Ids 1–5 are the integer inline kinds and 6–7 the two lookup-table shapes, so
Light takes 8. `route_tests` counts eight shader ids.
