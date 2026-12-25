## Why

Issue #1165 identifies two large helper files that hide bridge dependencies and tie planar pixel tests to Qt. Repeated layer path decoding also makes it easy for consumers to diverge.

## What Changes

- Give layer codecs, damage geometry, image views and hit testing named modules and explicit imports.
- Move planar byte operations to the render crate and expose its canonical path parser.
- Preserve bridge behavior, including legacy numeric path handling.

## Capabilities

### New Capabilities

- `meta/bridge-helper-modules` defines the ownership of bridge helpers and their engine boundary.

### Modified Capabilities

None.

## Impact

Only Rust implementation modules and tests in pictura-app and pictura-render change. The Qt bridge declarations and dependency graph remain stable.
