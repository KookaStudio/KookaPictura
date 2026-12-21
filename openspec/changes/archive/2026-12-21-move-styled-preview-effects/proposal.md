# Proposal

## Why

The GUI walkthrough for #1934 showed that a small styled layer's live Move
preview drops its layer effects while dragging and restores them on release.
The full-resolution moving image was cropped to the layer's pixel content rect,
clipping an outside stroke or shadow out of the preview.

## What Changes

- The Move preview's content crop grows by the layer's effect pad for a styled
  pixel layer, clipped to the canvas, so the live preview carries its effects.

## Capabilities

### Modified Capabilities

- `tools/canvas-tools`: a styled layer's live Move preview includes its layer
  effects around the content.
