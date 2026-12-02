# Test plan

| Scenario | Steps | Expected result | Coverage |
|---|---|---|---|
| bg_popup_routes | Open the picker by bar and canvas right-click, including outside dismissal. | Both routes show one shared picker and current values. | `tst_canvas_context_menus::backgroundEraserPickerRoutes` |
| bg_popup_geometry | Change each of five tip fields in picker and through model; draw with changed geometry. | Shared options reflect both directions and the stroke uses the changes. | `tst_canvas_context_menus::backgroundEraserPickerGeometry` |
| bg_popup_scope | Switch between Background Eraser, Brush and another context-menu tool. | Eraser-only controls disappear and existing menus still work. | `tst_canvas_context_menus::backgroundEraserPickerScope` |
| bg_sampling_buttons | Activate each labelled sampling icon using mouse and keyboard and draw on a contrasting fixture. | One button selected; output follows Continuous, Once or Background Swatch. | `tst_options_bars_parity::backgroundEraserSamplingButtons` |
| bg_sampling_sync | Change sampling through shared option group, restore it, and switch tools. | Button selection matches model without writes during refresh. | `tst_options_bars_parity::backgroundEraserSamplingSync` |
| bg_pressure_restore | Start with Off and Stylus Wheel; toggle the pressure icon on and off. | Pen Pressure is forced then the prior size mode returns. | `tst_options_bars_parity::backgroundEraserPressureRestore` |
| bg_pressure_sync | Set Size via picker and externally while Tolerance and Brush pressure override have independent values. | Icon follows Size, Tolerance and other-tool pressure settings remain unchanged. | `tst_options_bars_parity::backgroundEraserPressureSync` |
| bg_options_persist | Exercise exhaustive seeded options round-trip and restart. | Both dynamics keys exist and retain distinct values. | `tst_tool_options_persistence::roundTripTableIsComplete`, `tst_tool_options_persistence::everyToolOptionsKeySurvivesARestart` |
| bg_hotspot_position | Move the brush at different zoom, pan, rotation and small size; compare rendered marker and sample position. | Marker remains visible at the sampled image coordinate. | `tst_brush_outline::backgroundEraserHotspotPosition` |
| bg_hotspot_scope | Leave canvas, pan and switch tools with a visible outline. | Marker is removed whenever ownership changes; other cursors stay unchanged. | `tst_brush_outline::backgroundEraserHotspotScope` |
| Native desktop and tablet | At fractional display scaling, use canvas right-click and check the popup, sample hotspot and three toolbar choices. Try Pen Pressure, Stylus Wheel where available, and Tolerance while alternating tablet and mouse. | Picker and marker stay aligned at native scaling. Size follows the selected input and Tolerance stays independent. | manual: native display scaling and physical tablet input |

For later visual review, run the opt-in Qt screenshot capture from the exact-head build with `PICTURA_BG_ERASER_SCREENSHOT` naming the output PNG. Compare the actual picker, bar and hotspot with the separately supplied visual reference. No screenshot is produced from the older `build/run-pictura` binary.

For native visual review, repeat the hotspot check with fractional and high display scaling. The existing rendered Qt suite is configured for DPR 1 so its one-pixel ring tests retain their established assumptions.
