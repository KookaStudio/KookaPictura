## Why

Several slider tracks on the Pictura Raw dialog's Basic tab are too muted or low-contrast to show what the control does (#1987, related to #473).

## What Changes

- Darken the blue start of Temperature and make both ends of Tint more vivid.
- Draw Exposure, Shadows and Blacks from black to white, and Highlights and Whites from mid gray to white.
- Draw Contrast and Clarity as plain dark gray up to the middle, then as black and white dashes that strengthen toward the end.
- Draw Vibrance and Saturation as mid gray up to the middle, then as the full hue spectrum.
- Stop tinting these eleven tracks with the accent colour between the neutral value and the pointer.

## Capabilities

### Modified Capabilities

- `ui/pictura-raw-dialog`: adds a requirement for the Basic tab's track colours.

## Impact

`crates/pictura-app/cpp/acr/acr_controls.*`, `acr_basic_panel.cpp` and `tst_acr_controls`. Slider values, stored settings and rendering do not change. Sliders on the other tabs look the same.
