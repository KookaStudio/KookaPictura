# Tasks

## 1. Engine
- [x] 1.1 `NewLayerOptions`, `apply_new_layer_options`, `add_adjustment_with` in `impl_filters/adjustment.rs`
- [x] 1.2 `add_adjustment_layer` free function in the `adjustment_edit` bridge; verb manifest row
- [x] 1.3 Rust test for the options

## 2. Shell
- [x] 2.1 `adjustment_layer_create.{h,cpp}` helper; CMake fragment
- [x] 2.2 Layer > New Adjustment Layer opens the dialog
- [x] 2.3 `LayersPanel::createAdjustment`; `AdjustmentsPanel` Alt state on icon clicks; menu rows always ask
- [x] 2.4 Panel-menu adjustment rows dispatch through the panel

## 3. Tests
- [x] 3.1 Qt tests in `tst_adjustments_panel`; existing Layer-menu callers accept the dialog
