# Proposal

## Why

Filter builders and dialogs duplicate catalogue offsets. Moving a row can silently change which value controls a filter (#1846).

## What Changes

- Give every parameter a stable key, including hidden resources and compound controls.
- Resolve builder inputs, runtime gates, Smart Filter updates and Qt dialog values through catalogue keys.
- Retain the ordered transport, defaults and variable record formats.

## Capabilities

### New Capabilities

### Modified Capabilities

- `imaging/filter-catalogue` gains a named parameter lookup contract shared with the bridge.

## Impact

The Rust catalogue and CXX descriptor mirror gain metadata. The Qt shell and app consume it. Existing files, rendering and dependencies stay unchanged.
