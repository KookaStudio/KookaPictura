# Tasks: smart-filter-shadow-highlight

## Tests

- [x] Rust: every `pictura-core`, `pictura-render`, and `pictura-app` test named in `test-plan.md`
- [x] Qt Test: the new cases in `tst_smart_filter_apply`

## Engine

- [x] `pictura-core`: `ShadowsHighlightsParams::{to_slots, from_slots}`
- [x] `pictura-render`: `SmartFilterOp::Adjustment`, decode and render; `smart_filter_record` names an adjustment step

## App

- [x] `smart_apply`: `adjustment_step`, `smart_refusal` accepts it, edit kind 5
- [x] `image_adjust`: preview and commit route to the Smart Filter on a Smart Object; `adjustment_smart_capable`, `image_adjustment_from_slots`
- [x] C++: `menu_adjust.cpp` gate, `panel_host_build.cpp` code 5, `editSmartFilter` adjustment branch, `runAdjustmentDialog` initial block

## Close-out

- [x] `docs/05-layers/smart-filters.md`, `docs/dev/doc-code-parity-gaps.md` (separate `TASK-ALLOWS-DOCS` commit)
- [x] `ROADMAP.md`, `PARITY.md`
- [x] `openspec validate --all --strict`, `scripts/check-test-plan.py`, then archive the change
