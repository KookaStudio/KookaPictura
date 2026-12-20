# Test plan

The options-bar picker, drawing with a selected style, and tool-option
persistence are covered by Qt Test suites that drive a real main window
offscreen. The carried-pattern apply path is covered by the existing Rust
style-preset test because the shape bridge calls the same `StylePreset::apply`
helper.

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `sty_pick_surface` | Activate a Shape tool and the Pen in Shape mode; inspect `optionsShapeStyle` / `optionsPenStyle` and their popup grids; pick a preset row. | Picker visible; grid has No Style first then every Styles preset in order with thumbnails and names; choosing stores the native bytes and updates icon/tooltip. | `tst_shape_tools::stylePicker`, `tst_pen_tools::penStylePicker` |
| `sty_pick_mode` | Switch Shape/Path/Pixels on Shape and Pen bars. | Picker hidden in Path and Pixels, visible in Shape. | `tst_shape_tools::stylePicker`, `tst_pen_tools::penStylePicker` |
| `sty_pick_persist` | Set Shape and Pen style presets to different values, save the session, restore it. | Each group restores its own preset and the bar shows it. | `tst_tool_options_persistence::everyToolOptionsKeyRoundTrips`, `tst_tool_options_persistence::everyToolOptionsKeySurvivesARestart` |
| `sty_pick_shape_draw` | Select Soft Shadow, draw a Rectangle in Shape mode, then undo. | New layer has Drop Shadow on; one new "Rectangle Tool" state; undo removes layer and style. | `tst_shape_tools::stylePicker` |
| `sty_pick_pen_draw` | Select Soft Shadow, draw a closed Pen square in Shape mode. | New layer has Drop Shadow on; one new "Pen Tool" state. | `tst_pen_tools::penStylePicker` |
| `sty_pick_no_style` | Select No Style, draw with a Shape tool and the Pen. | New layers have no effects. | `tst_shape_tools::stylePicker`, `tst_pen_tools::penStylePicker` |
| `sty_pick_pattern` | Apply a preset whose Pattern Overlay references a carried pattern. | Pattern embedded in the document and referenced by the layer. | `pictura-app::style_apply_embeds_carried_patterns` |
