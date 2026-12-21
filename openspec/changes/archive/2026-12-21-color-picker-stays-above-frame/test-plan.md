# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `blocked_click_raises_dialog` | Open Preset Manager, let the frame take activation, and click the frame. | Preset Manager becomes the active window again. | `tst_swatches_panel::blockedFrameClickRaisesPresetManager` |
| `canvas_sampling_keeps_dialog_above` | Open the Color Picker from a color swatch, let the frame take activation, and click the canvas with the sampler armed. | The canvas sample reaches the picker and the picker is the active window after the click. | `tst_eyedropper::pickerStaysActiveWhileSamplingCanvas` |
