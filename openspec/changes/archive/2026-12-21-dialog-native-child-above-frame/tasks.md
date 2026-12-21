# Tasks

## 1. Tests first

- [x] 1.1 Extend `tst_eyedropper::pickerStaysActiveWhileSamplingCanvas` with the native child-window and level checks.

## 2. Implementation

- [x] 2.1 Attach dialogs to their parent frame as normal-level native child windows on macOS and re-raise after allowed canvas presses.

## 3. Verify

- [x] 3.1 Run `openspec validate --all --strict` and `python3 scripts/check-test-plan.py`.
- [x] 3.2 Build and run `tst_eyedropper` and `tst_swatches_panel` under offscreen and Cocoa.
- [x] 3.3 Archive the change with `openspec archive dialog-native-child-above-frame`.
