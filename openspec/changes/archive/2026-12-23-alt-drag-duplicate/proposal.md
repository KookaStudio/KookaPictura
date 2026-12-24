## Why

CS6 duplicates a layer when it is dragged with Alt (Option) held, on the canvas
with the Move tool and by its row in the Layers panel
(`docs/03-tools/move-and-transform.md`). Issue #312 asks for both. A single
layer already duplicates on the canvas, but a multi-selection moves its
originals, a linked original can move with the copy, and the Layers panel
ignores Alt on a layer row.

## What Changes

- Alt-dropping a Layers panel row inserts a copy of that layer or group at the
  drop position and leaves the original in place.
- Alt-dragging several selected layers with the Move tool duplicates all of
  them and moves the copies.
- An Alt-drag on the canvas remaps the link sets past the inserted copies, so
  the copy never takes a linked layer along.

## Capabilities

### New Capabilities

- `tools/alt-drag-duplicate`: Alt-drag duplication of whole layers on the
  canvas and in the Layers panel.

### Modified Capabilities

None.
