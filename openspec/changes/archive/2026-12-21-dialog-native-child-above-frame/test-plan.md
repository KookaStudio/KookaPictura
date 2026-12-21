# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `blocked_click_raises_dialog` | Open Preset Manager, let the frame take activation, and click the frame. | Preset Manager becomes the active window again. | `tst_swatches_panel::blockedFrameClickRaisesPresetManager` |
| `canvas_sampling_keeps_dialog_above` | Open the Color Picker from a color swatch, let the frame take activation, and click the canvas with the sampler armed. | The canvas sample reaches the picker and the picker is the active window after the click. | `tst_eyedropper::pickerStaysActiveWhileSamplingCanvas` |
| `dialog_native_child_above_frame` | Open the Color Picker from a color swatch under the Cocoa platform plugin and inspect the dialog's native window relationship. | The picker's native parent is the frame and its window level is normal. | `tst_eyedropper::pickerStaysActiveWhileSamplingCanvas` |
