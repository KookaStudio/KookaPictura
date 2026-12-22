## Why

When the Color Picker's eyedropper samples the canvas, the click activates the
main frame and the picker can fall behind it. The picker must stay above the
frame while the user samples from the image.

## What Changes

- Keep a dialog run through the shell dialog runner raised and active when
  allowed canvas input (eyedropper sampling, canvas brush, or navigation)
  reaches the frame behind it.
- Cover the color picker canvas-sampling click with a regression test.

## Capabilities

### Modified Capabilities

- `ui/application-shell`
