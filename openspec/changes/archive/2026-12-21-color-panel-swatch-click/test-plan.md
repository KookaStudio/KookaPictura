# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `cp_swatch_click_selects` | Single-click the background swatch, check no picker is open, then single-click the foreground swatch. | The background becomes active on the first click, no picker opens, and the foreground becomes active on the second click. | `tst_color_picker::colorPanelSwatchClickSelectsActive` |
| Color panel swatch opens the picker | Double-click the foreground swatch and accept a new colour in the picker. | The picker opens for the foreground and the shared foreground becomes the accepted colour. | `tst_color_picker::colorPanelSwatchDoubleClickOpensPicker` |
