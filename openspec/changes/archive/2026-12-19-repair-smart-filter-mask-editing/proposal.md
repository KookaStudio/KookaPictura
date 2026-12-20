# Repair Smart Filter mask editing

## Why

Editing a Smart Filter mask can discard stored samples beyond the canvas. The Layers panel can also mark the wrong thumbnail active and lacks Photoshop's independent mask bypass gesture.

## What Changes

- Preserve retained mask bounds and samples when writing edits.
- Show the active raster mask and Smart Filter mask on their respective thumbnails.
- Use Shift-click to toggle the filter mask independently and show its disabled state.

## Capabilities

### Modified Capabilities

- `imaging/smart-filter-apply` covers retained mask coverage through edits.
- `ui/smart-filter-context-menus` covers filter mask targeting and bypass.

## Impact

The Smart Filter mask write path, Layers panel controls, and their engine and Qt tests.
