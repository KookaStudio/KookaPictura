## Context

The Layers panel tree resolves a drop to a target path and a mode (above,
below, into a group) and calls `move_layer_to`. The Move tool defers the Alt
clone to the first movement and calls `begin_move_duplicate`, which accepted a
single target only. Link sets are keyed by layer path.

## Goals / Non-Goals

- Goals: copy-on-drop for layer rows; a multi-selection Alt-drag on the canvas;
  originals that never move.
- Non-goals: dragging several panel rows at once (a row drag carries the current
  row only), moving groups on the canvas, copying Smart Filter rows.

## Decisions

- **One engine operation, not duplicate then move.** `duplicate_path_to` clones
  the source and inserts it at the destination, so the drop is one history state
  and the original's locks never matter. It shares the destination resolver with
  `move_path_to`. A copy may land beside its own source, where a move is a no-op.
- **Nesting lock.** Only the destination container's lock can refuse a copy: the
  source does not leave its parent.
- **Alt is read at the drop**, as the effect-row drag already does, so pressing
  or releasing Alt mid-drag switches between copy and move.
- **Links are remapped at the clone.** The canvas inserts the copies outside a
  structural edit, so `begin_move_duplicate` remaps the live link sets itself.
  Copies join no link set.
- The bridge functions live in `layers_surface`, because `cxxqt_object.rs` is at
  its size ceiling.
