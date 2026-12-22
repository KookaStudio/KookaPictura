# Tasks

## 1. Tests

- [x] 1.1 Add the tests in `test-plan.md`

## 2. Shared planes

- [x] 2.1 Make `EffectPass` planes `Arc`-shared and `Clone`

## 3. Blocks

- [x] 3.1 Add the footprint content key in `layer_source::key`
- [x] 3.2 Add block lookup, build and stitching in `layer_source::blocks`; route large layers there from `effect_passes_with`

## 4. Review fixes

- [x] 4.1 Grow a feathered mask's footprint by the feather's reach
- [x] 4.2 Merge block passes per slot for GPU region replay; count every unmerged pass
- [x] 4.3 Generate only the sampled part of a gradient stroke's gradient
- [x] 4.4 Serve Transparency Shapes Layer off from canvas-wide blocks
- [x] 4.5 Give pass blocks half the cache budget and cap one request's retention to it

## 5. Evidence

- [x] 5.1 Time region composites of a large styled document cold and warm, and after a one-tile edit (recorded in `proposal.md`)
