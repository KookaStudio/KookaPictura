## Why

Both Print Size commands assume 96 widget pixels per inch. On other displays a document inch appears at the wrong size (#803).

## What Changes

Use the active canvas screen's reported physical density each time Print Size runs. Retain the existing zoom limits and centre anchor.

## Capabilities

### Modified Capabilities

- `ui/view-menu` uses screen density and document resolution.
- `tools/canvas-tools` applies the same rule from the Zoom tool menu.

## Impact

Qt canvas zoom and existing menu tests. No new dependencies or stored settings.
