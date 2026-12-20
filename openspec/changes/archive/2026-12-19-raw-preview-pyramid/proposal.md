# Proposal

## Why

The Raw import dialog enlarges one reduced preview at every zoom. The preview loses source detail and its percentage describes the reduced image instead of the photo.

## What Changes

- Display the developed photo in native pixel coordinates and support the editor's zoom range through 3200%.
- Request finer Raw pyramid detail on a worker and draw visible crops through the display tile cache.
- Keep the reduced preview visible while the requested detail is developing.

## Capabilities

### Modified Capabilities

- `ui/pictura-raw-dialog` specifies native-pixel zoom and asynchronous Raw preview detail.

## Impact

Raw import preview rendering, zoom, panning, before/after comparison, and preview color sampling.
