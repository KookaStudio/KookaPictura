# Tasks

## 1. Tests first

- [x] 1.1 Add `tst_canvas_context_menus::backgroundEraserPickerRoutes`, `backgroundEraserPickerGeometry`, and `backgroundEraserPickerScope`, including opt-in exact-build screenshot capture of the real bar, picker and canvas.
- [x] 1.2 Add `tst_options_bars_parity::backgroundEraserSamplingButtons`, `backgroundEraserSamplingSync`, `backgroundEraserPressureRestore`, and `backgroundEraserPressureSync` covering buttons, synchronization and independent state.
- [x] 1.3 Extend the seeded `tst_tool_options_persistence` fixture for both dynamics fields and retain `roundTripTableIsComplete` and `everyToolOptionsKeySurvivesARestart` coverage.
- [x] 1.4 Add `tst_brush_outline::backgroundEraserHotspotPosition` and `backgroundEraserHotspotScope` to exercise geometry and cursor lifecycle.

## 2. UI implementation

- [x] 2.1 Route canvas context requests to the shared picker and add Background Eraser tip geometry fields.
- [x] 2.2 Implement exclusive accessible tinted sampling buttons and synchronized pressure override with independent Tolerance and preserved shared Brush setting.
- [x] 2.3 Draw a scoped, transformed hotspot at the sampled point.

## 3. Integration

- [x] 3.1 Review ROADMAP.md and PARITY.md for the changed feature coverage; update if their assertions change.
- [ ] 3.2 When authorized, build and run the planned Qt suites, test-plan and OpenSpec checks; capture the opt-in screenshot from the exact-head build and archive the change.
