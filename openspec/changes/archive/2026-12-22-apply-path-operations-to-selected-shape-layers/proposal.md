## Why

Path Selection shows selected shape-layer outlines but its Path Operations
menu only edits selected components in a single path.

## What Changes

Apply the four area operations to compatible selected shape layers when there
is no explicit path target or selected component. Keep the topmost selected
layer's appearance and record the result as one undoable edit.

## Capabilities

- `tools/path-selection-tool` covers the selected-layer workflow.

## Impact

Path Selection options, vector geometry and layer history.
