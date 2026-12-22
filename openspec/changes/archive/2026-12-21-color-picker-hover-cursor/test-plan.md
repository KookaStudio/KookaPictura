# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `cpe_arm` | Open the picker from a colour swatch and hover the document. | The canvas shows the eyedropper cursor and the canvas sampler is armed. | `tst_eyedropper::pickerSwatchEyedropperSamplesTheCanvas` |
| `cpe_click` | Left-click a pixel of the image while the picker is open. | The picker's colour becomes that pixel's composite colour, no history state is recorded, and the active tool does not run. | `tst_eyedropper::pickerSwatchEyedropperSamplesTheCanvas` |
| `cpe_drag` | Press on one pixel and drag with the left button held across other pixels. | The picker's colour becomes the composite colour under the pointer after each move. | `tst_eyedropper::pickerSwatchEyedropperSamplesTheCanvas` |
| `cpe_release` | Close the picker. | The canvas sampler is disarmed and a later click reaches the active tool again. | `tst_eyedropper::pickerSwatchEyedropperSamplesTheCanvas` |
| `cpe_hover_cursor` | Open the picker from a colour swatch, hover the canvas, then leave the canvas. | The canvas shows the eyedropper cursor, Cocoa has a forced cursor while the frame is not key, and leaving releases it. | `tst_eyedropper::pickerHoverCursorStaysVisible` |
