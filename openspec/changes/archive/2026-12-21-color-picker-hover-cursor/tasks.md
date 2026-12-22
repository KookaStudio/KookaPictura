# Tasks

## 1. Tests first

- [x] 1.1 Add `tst_eyedropper::pickerHoverCursorStaysVisible`.

## 2. Implementation

- [x] 2.1 Force and release the AppKit cursor for the non-key canvas sampler hover.

## 3. Verify

- [x] 3.1 Run `openspec validate --all --strict` and `python3 scripts/check-test-plan.py`.
- [x] 3.2 Build and run `tst_eyedropper` under offscreen and Cocoa.
- [x] 3.3 Archive the change with `openspec archive color-picker-hover-cursor`.
