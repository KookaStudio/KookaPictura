## Why

The Shape tool currently discards an empty Boolean result, leaving the original shape or path visible after the user applies an operation that removes its entire area.

## What Changes

- Commit an explicit-empty outline when a supported Shape-mode operation removes all area from the active editable shape.
- Clear only the targeted geometry when an operation removes all area from the Work Path or a saved path.
- Keep the existing target routing and no-target behavior.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `tools/shape-path-operations`: Define how Shape and Path modes commit Boolean results that enclose no area.

## Impact

The Rectangle and other Shape tools use the existing shape and path bridges. Qt tests cover the original geometry, the empty result, and history.
