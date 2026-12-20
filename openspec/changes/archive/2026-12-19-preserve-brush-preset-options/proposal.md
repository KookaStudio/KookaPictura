## Why

New Brush presets can alter the saved tip geometry, reset the brush size against the user's choice, and omit the selected options-bar settings.

## What Changes

- Apply the saved angle and roundness once when stamping a newly authored preset.
- Store the original sample size independently from whether selecting a preset changes the brush diameter.
- Honor Include Tool Settings for opacity, flow, and blend mode through a native library round trip.

## Capabilities

### Modified Capabilities

- `ui/brush-preset-picker`: define how the New Brush dialog's size and tool settings choices affect preset selection.

## Impact

The New Brush dialog, Brushes preset picker, and native preset metadata are affected. Existing native and imported brush rows continue to load.
