## Why

A large Move or transform can record a history entry after Edit > Purge has cleared the stack (#1269).

## What Changes

Finish pending edits before discarding undo and redo states in each affected document.

## Capabilities

### Modified Capabilities

- `ui/edit-menu-commands` covers the ordering of pending edits and history purge.

## Impact

The Rust purge bridge and the large-document Qt suite change.
