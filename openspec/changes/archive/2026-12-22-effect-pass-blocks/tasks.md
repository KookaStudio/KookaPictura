# Tasks

## 1. Tests

- [x] 1.1 Add the tests in `test-plan.md`

## 2. Shared planes

- [x] 2.1 Make `EffectPass` planes `Arc`-shared and `Clone`; add `LayerPasses::depth`; use it in the GPU estimate

## 3. Blocks

- [x] 3.1 Add the footprint content key in `layer_source::key`
- [x] 3.2 Add block lookup, build and stitching in `layer_source::blocks`; route large layers there from `effect_passes_with`

## 4. Evidence

- [x] 4.1 Time region composites of a large styled document cold and warm, and after a one-tile edit (recorded in `proposal.md`)
