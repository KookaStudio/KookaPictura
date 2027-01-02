## Why

Rendering a Raw edit or sampling a grayscale target can block the dialog. Redundant work delays feedback while a user drags a control.

## What Changes

- Schedule Raw and filter previews, picker reference renders and histogram computation outside the GUI thread.
- Bound pending work, cancel superseded jobs and refine coarse previews as soon as editing ends.
- Preserve the opening reference, synchronized comparison views and zoom sampling.

## Capabilities

### New Capabilities

### Modified Capabilities

- `ui/pictura-raw-dialog` adds responsive preview delivery and lifetime requirements.

## Impact

Issue #473 affects the Qt dialog, preview bridge and Rust processing. The document format and final render remain unchanged.
