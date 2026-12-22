# Tasks

## 1. Tests

- [x] 1.1 Add the tests in `test-plan.md`

## 2. Stroke backdrop

- [x] 2.1 Add `StrokeBackdrop` (block cache, digest invalidation, budget) in `pictura-render`
- [x] 2.2 Arm it at a layer stroke's begin, serve CPU region refreshes, disarm after commit/cancel

## 3. Budgets

- [x] 3.1 Add `Governor::render_cache_budget`
- [x] 3.2 Add `set_source_cache_budget` with immediate eviction; apply both budgets from Memory Usage

## 4. Evidence

- [x] 4.1 Time the per-frame tile job on a 13583×5417 styled document with and without the backdrop (recorded in `proposal.md`)
