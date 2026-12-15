# Tasks: smart-filter-shadow-highlight

## Tests

- [ ] Rust: every `pictura-core`, `pictura-render`, and `pictura-app` test named in `test-plan.md`
- [ ] Qt Test: the new cases in `tst_smart_filter_apply`

## Engine

- [ ] `pictura-core`: `ShadowsHighlightsParams::{to_slots, from_slots}`
- [ ] `pictura-render`: `SmartFilterOp::Adjustment`, decode and render; `smart_filter_record` names an adjustment step

## App

- [ ] `smart_apply`: `adjustment_step`, `smart_refusal` accepts it, edit kind 5
- [ ] `image_adjust`: preview and commit route to the Smart Filter on a Smart Object; `image_adjust_smart_capable`
- [ ] `layers_smart_filters`: `layer_smart_filter_adjustment_block`
- [ ] C++: `menu_adjust.cpp` gate, `panel_host_build.cpp` code 5, `editSmartFilter` adjustment branch, `runAdjustmentDialog` initial block

## Close-out

- [ ] `docs/05-layers/smart-filters.md`, `docs/dev/doc-code-parity-gaps.md` (separate `TASK-ALLOWS-DOCS` commit)
- [ ] `ROADMAP.md`, `PARITY.md`
- [ ] `openspec validate --all --strict`, `scripts/check-test-plan.py`, then archive the change
