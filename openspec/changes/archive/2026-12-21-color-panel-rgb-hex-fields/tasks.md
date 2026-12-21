# Tasks

## 1. Tests first

- [x] 1.1 Add `tst_color_picker::colorPanelRgbFieldsEditActiveSwatch`, `colorPanelHexFieldEditsActiveSwatch`, and `colorPanelFieldsFollowState`.

## 2. Implementation

- [x] 2.1 Add the hex and RGB fields below the Color panel's colour field and ramp and wire them to the active ColorState colour.

## 3. Verify

- [x] 3.1 Run `openspec validate --all --strict` and `python3 scripts/check-test-plan.py`.
- [x] 3.2 Build and run `tst_color_picker`.
- [x] 3.3 Archive the change with `openspec archive color-panel-rgb-hex-fields`.
