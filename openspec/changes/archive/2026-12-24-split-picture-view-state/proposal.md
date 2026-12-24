## Why

PictureViewRust shares unrelated state across bridge modules. The replacement path already misses GIF settings when clearing save options (#1848).

## What Changes

- Give bridge domains private state and methods for document replacement.
- Reset all pending format choices together and isolate test injection.
- Preserve view preferences, asynchronous job lifetimes and Qt signatures.

## Capabilities

### New Capabilities

- `document/picture-view-state` defines ownership and document reset behavior.

### Modified Capabilities

None.

## Impact

Rust bridge internals and replacement tests in pictura-app. No dependencies or save schema changes.
