## Why

On macOS the Color Picker is the key window while the canvas under it is not.
Cocoa only applies hover cursor rects in the key window, so hovering the canvas
outside the picker briefly shows the eyedropper cursor and then drops it back
to the arrow. Linux does not have this restriction.

## What Changes

- Force the canvas sampler's eyedropper cursor as AppKit's current cursor while
  the canvas's window is not key, and release it when the pointer leaves the
  canvas.
- Add a regression test covering the hover cursor and native override on Cocoa.

## Capabilities

### Modified Capabilities

- `ui/color-picker-drag`
