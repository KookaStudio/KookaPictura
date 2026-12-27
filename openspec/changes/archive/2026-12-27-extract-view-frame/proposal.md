# Proposal

## Why

#783 needs a headless way to verify the display after a partial refresh or a document restore.

## What Changes

Extract the existing tiled display, damage accounting and rebuild outcomes into the Rust renderer. Keep worker scheduling and Qt conversion in the application.

## Capabilities

### New Capabilities

- `compositing/view-frame` provides a Qt-free frame for the canvas.

### Modified Capabilities

None.

## Impact

Affects pictura-render and the PictureView adapter. No new dependencies, user features or changes to golden images.
