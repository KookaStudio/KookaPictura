# Proposal: gpu-light-adjustment

## Why

Issue #1724: the Light adjustment layer (#1517) has no GPU route. Its catalogue
row says `GpuRoute::None`, so any document holding a Light layer composites
entirely on the CPU, even when a GPU is available.

## What Changes

- The shader gains an inline Light branch that ports `LightKernel`:
  linear-light Exposure gain, the Hermite Contrast curve about mid-grey, and the
  Highlights / Shadows / Whites / Blacks bands, each skipped when its control is
  0, with the result rounded to 8 bits like the CPU's 8-bit path.
- The inline payload carries six `f32` controls next to the three integer
  params, and the blend uniform grows by six floats.
- The Light catalogue row routes inline (kind id 8).
- The CPU stays the oracle (AGENTS.md rule 6). `LightKernel` and Pictura Raw's
  Basic stage are not touched.

The GPU compositor is 8-bit only: a 16-bit document declines and a 32-bit
document composites on the CPU. A Light layer in such a document stays on the
CPU, like every other GPU adjustment. The issue's 16- and 32-bit acceptance
criteria are narrowed to that, agreed with the owner.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `imaging/light-adjustment`: "Light adjustment layer" is replaced by "Light
  adjustment layer and its GPU route", which drops the CPU-only
  sentence and the decline scenario for the GPU route.
- `compositing/gpu-compositing`: adds the Light parity requirement.

## Impact

- `crates/pictura-render`: `adjustment_catalogue.rs` (Light row),
  `gpu/mod.rs` (`InlineAdjust`, `inline_params`), `gpu/plan.rs`,
  `gpu/backend.rs` (uniform packing and size), `gpu/shader.rs` (Light branch),
  `gpu/eligibility_tests.rs`, `gpu/route_tests.rs`,
  `tests/gpu_parity/layers.rs`.
- No new dependencies.
