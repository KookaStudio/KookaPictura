# Tasks

## 1. Tests first

- [x] 1.1 Add `tst_eyedropper::pickerStaysActiveWhileSamplingCanvas`.

## 2. Implementation

- [x] 2.1 Raise and activate the dialog when allowed canvas input reaches the frame in `DialogInputBlocker`.

## 3. Verify

- [x] 3.1 Run `openspec validate --all --strict` and `python3 scripts/check-test-plan.py`.
- [x] 3.2 Build and run `tst_eyedropper` and `tst_swatches_panel`.
- [x] 3.3 Archive the change with `openspec archive color-picker-stays-above-frame`.
