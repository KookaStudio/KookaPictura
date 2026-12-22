## Context

`runDialog` shows a non-modal dialog and blocks the frame with
`DialogInputBlocker`. It lets left-button canvas sampling through so the Color
Picker's eyedropper can sample the image, but that click activates the frame,
which can raise it above the dialog on macOS and some window managers.

## Decisions

- In `DialogInputBlocker`, when an allowed canvas navigation, sampling, or brush
  mouse press is passed through to the frame, raise and activate the dialog as
  the blocked-click path already does.
- Add `tst_eyedropper::pickerStaysActiveWhileSamplingCanvas` to reproduce the
  frame activation, send the sampling click, and assert the picker remains the
  active window while receiving the sample.
