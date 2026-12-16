# Tasks: smart-filter-variations

## Tests

- [x] Rust: every `pictura-core`, `pictura-render`, and `pictura-app` test named in `test-plan.md`
- [x] Qt Test: the new cases in `tst_smart_filter_apply` and `tst_variations`

## Engine

- [x] `pictura-core`: `VariationsParams::{to_slots, from_slots, is_valid}`
- [x] `pictura-render`: `adjustment_step` maps `variations`; mode-aware chain render; `smart_filter_record` names it "Variations"

## App

- [x] `smart_apply`: `smart_adjustment_kind` accepts `variations`; `adjustment_step` maps `Adjustment::Variations`
- [x] `image_variations`: preview and commit route to the Smart Filter on a Smart Object
- [x] C++: `menu_adjust.cpp` Smart Object gate, `menu_filter.cpp` variations re-edit, `VariationsDialog` initial values and preview

## Close-out

- [x] `docs/04-image-ops/adjustments/variations.md`, `docs/05-layers/smart-filters.md`, `docs/dev/doc-code-parity-gaps.md` (separate `TASK-ALLOWS-DOCS` commit)
- [x] `ROADMAP.md`, `PARITY.md`
- [x] `openspec validate --all --strict`, `scripts/check-test-plan.py`, then archive the change
