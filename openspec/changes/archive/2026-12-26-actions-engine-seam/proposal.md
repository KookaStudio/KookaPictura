## Why

The Actions panel currently requires Qt to exercise its library edits, recording and playback state, and row mapping. Issue #954 asks for deterministic checks at the Rust API boundary.

## What Changes

Move those operations into pictura-script and delegate to them from the existing ActionsEngine invokables. Keep the Qt interface, panel behavior and persistence format intact.

## Capabilities

### Modified Capabilities

- `document/action-engine` gains a Qt-free entry point for panel operations.

## Impact

Only pictura-script and the Actions bridge change. No new dependencies, feature coverage changes, batch or scripting host changes.
