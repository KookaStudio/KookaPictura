# Proposal

## Why

On a Retina Mac, the library cursors show at twice their size and are cut off
at their top-left quarter (#1807). Examples are the move cursor over the Tools
panel header and the marquee crosshair. Each cursor is a 64-pixel pixmap at
device pixel ratio 2. Qt's Cocoa backend sizes the image correctly at 32
points, but AppKit draws the image's only 2× representation at one pixel per
point, clipped to 32 points.

## What Changes

- On macOS, library cursors are rendered at pixel ratio 1: a 32×32 pixmap.
  Cocoa reads hotspots in points, so they stay on the action point.
- Other platforms keep rendering at the screen's device pixel ratio.

## Capabilities

### Modified Capabilities

- `ui/svg-cursors`: adds the macOS cursor pixel ratio requirement.

## Impact

- `crates/pictura-app/cpp/icons.cpp` and `cursor_rendering.h`
  (`cursor_detail::cursorPixelRatio`).
- `tst_icon_assets`.
