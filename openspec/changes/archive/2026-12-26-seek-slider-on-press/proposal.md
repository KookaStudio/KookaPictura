## Why

Match Color and other controls using plain Qt sliders page-step when pressed away from the handle. Users expect immediate positioning and continued dragging in one gesture (#575).

## What Changes

Use the shared seeking slider across standard single-value controls. Preserve native handle drags, direction and deferred tracking.

## Capabilities

### Modified Capabilities

- `ui/shared-widgets` gains a common press and drag contract.

## Impact

Qt shell controls and Qt Test coverage. No new dependencies or engine changes.
