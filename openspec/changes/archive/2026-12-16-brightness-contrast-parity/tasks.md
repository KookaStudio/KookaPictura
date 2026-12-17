# Tasks: brightness-contrast-parity

## Tests

- [x] Rust: every `pictura-adjust`, `pictura-codec`, and `pictura-render` test named in `test-plan.md`
- [x] Qt Test: the new cases in `tst_image_adjustments` and `tst_properties_panel`

## Engine

- [x] `pictura-adjust`: `bc_curve` (legacy exact, normal fit), 8-bit LUT, native path, `adjustment_lut`
- [x] `pictura-codec`: `CgEd` decode/encode, legacy encoder, reader fold, writer split, key lists
- [x] `pictura-render`: editor page with useLegacy and per-mode ranges, toggle rebuild, GPU LUT route, shader cleanup

## App

- [x] `SliderDialog`: Use Legacy check, range reload, label alignment, Auto for both modes
- [x] `AdjustmentControls`: slider ranges follow the page

## Close-out

- [x] `PARITY.md` (and `ROADMAP.md` review)
- [x] `openspec validate --all --strict`, `scripts/check-test-plan.py`, then archive the change
