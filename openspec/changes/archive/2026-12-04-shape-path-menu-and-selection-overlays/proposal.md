## Why

The Path Operations menus are hard to scan, and the canvas makes a selection of several shape layers look like a single selection.

## What Changes

- Give the operation rows distinct icons and consistent labels and ordering.
- Show the outlines and anchors of selected eligible shapes in the Shape tools, Path Selection, and Direct Selection. Keep the existing focused path as the editing target for Path Selection and Direct Selection.

## Capabilities

### Modified Capabilities

- `tools/shape-path-operations`
- `tools/path-selection-tool`

## Impact

Qt Options bar menus and path overlay, Rust path bridge, and Qt regression tests.
