# Tasks

## 1. Tests first

- [x] 1.1 Replace `gpu_declines_light_layer` with `gpu_plans_light_layer_inline`
  and add `gpu_declines_high_bit_light_document` in `gpu/eligibility_tests.rs`.
- [x] 1.2 Add `light_layers_match_cpu` to `tests/gpu_parity/layers.rs`.
- [x] 1.3 `route_tests`: eight shader ids.

## 2. Engine

- [x] 2.1 `InlineAdjust` through `inline_params`, the plan, and `dispatch` (D1).
- [x] 2.2 Light's `inline_params` arm (D2) and the catalogue row `inline(8)`.
- [x] 2.3 Uniform fields `f0`…`f5`, buffer 96 bytes, the shader's kind 8
  branch (D3).

## 3. Trackers and verification

- [x] 3.1 Review `PARITY.md` / `ROADMAP.md` rows.
- [x] 3.2 Build, run the affected suites, `verify-fast.sh`, then archive.
