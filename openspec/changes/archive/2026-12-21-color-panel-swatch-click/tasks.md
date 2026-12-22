# Tasks

## 1. Tests first

- [x] 1.1 Add `tst_color_picker::colorPanelSwatchClickSelectsActive` and update `colorPanelSwatchDoubleClickOpensPicker` plus the picker-opening fixtures.

## 2. Implementation

- [x] 2.1 Make a single swatch click select the active swatch and a double-click open the picker.

## 3. Verify

- [x] 3.1 Run `openspec validate --all --strict` and `python3 scripts/check-test-plan.py`.
- [x] 3.2 Build and run `tst_color_picker`, `tst_eyedropper`, and `tst_hdr_preview`.
- [x] 3.3 Archive the change with `openspec archive color-panel-swatch-click`.
