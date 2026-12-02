# Tasks: awa-auto-smart-filter

## Tests

- [x] Rust: every `pictura-filters`, `pictura-codec`, `pictura-render`, `pictura-app` test in `test-plan.md`
- [x] Qt: the new `tst_adaptive_wide_angle` cases in `test-plan.md`; arity and committed-size checks move from 7 to 14

## Engine

- [x] `pictura-codec`: `FilterStep::resources` under `Rsrc`
- [x] `pictura-filters`: `AwaParams::distortion` through `Lens`; constraint records and file text; the row's 14 slots, build, `smart_capable`
- [x] `pictura-render`: `StepResources` in `decode_smart_filter`; `smart_chain_input`

## App

- [x] Session: profile match and Auto, 14 slots, `awa_rotate`, constraint text save/load, Smart Object source
- [x] `smart_apply`: AWA step resources; `layers_smart_filters`: register stored constraints for re-edit
- [x] C++: Auto item and hidden rows, rotation handles and S-snap, the Save/Load fly-out, the Detail view's constraints (`awa_detail.{h,cpp}` split out of `awa_canvas`)

## Close-out

- [x] Panorama follow-up issue; `ROADMAP.md`, `PARITY.md`, `docs/dev/doc-code-parity-gaps.md`, `docs/dev/STATE.md`
- [x] `openspec validate --all --strict`, `scripts/check-test-plan.py`, then archive the change
