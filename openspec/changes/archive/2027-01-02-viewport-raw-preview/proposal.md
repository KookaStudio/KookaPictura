## Why

Zooming into a high-resolution source currently develops an entire level even though only a small portion is visible. An edit also replaces a sharp view with a stretched thumbnail while new detail develops.

## What Changes

- Schedule preview work from the physical viewport with source-space origins, sampling margins and reusable tiles.
- Retain sharp coverage across edits and pan. Restrict provisional thumbnail display to uncovered pixels.
- Cover work bounds, tile seams, sampling and comparison isolation with deterministic checks.

## Capabilities

### New Capabilities

### Modified Capabilities

- `ui/pictura-raw-dialog` adds viewport-first delivery for Raw and layer previews.

## Impact

Issue #473 affects the dialog, preview workers and their rendering paths. A reusable application-wide engine belongs to #2101.
