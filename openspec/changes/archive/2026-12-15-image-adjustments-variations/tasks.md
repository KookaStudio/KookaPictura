# Tasks: image-adjustments-variations

## Tests

- [x] Rust: `pictura-adjust/tests/variations.rs` cases named in `test-plan.md`
- [x] Rust: `pictura-script` enablement case `variations_requires_eight_bit`
- [x] Qt Test: new `tst_variations` suite cases named in `test-plan.md`

## Engine

- [x] `pictura-core`: `VariationsBand`, `VariationsParams`, `Adjustment::Variations`
- [x] `pictura-adjust`: `variations` approximation kernel, validation, 8-bit dispatch, native refusal, exports
- [x] `pictura-render`: re-export types and refuse GPU/native paths explicitly

## App

- [x] `pictura-script`: `image.adjustments.variations` command row, modal id, 8-bit enablement row
- [x] `pictura-app` Rust: `image_variations` bridge (preview, apply, thumbnail), 8-bit permission rule
- [x] `pictura-app` C++: `VariationsDialog`, CMake source registration, menu wiring

## Close-out

- [x] `docs/04-image-ops/adjustments/variations.md`, overview, smart-filter note (separate `TASK-ALLOWS-DOCS` commit)
- [x] `PARITY.md`, `ROADMAP.md`
- [x] `openspec validate --all --strict`, `scripts/check-test-plan.py`, then archive the change
