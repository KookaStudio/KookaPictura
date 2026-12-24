## Context

`MoveToolHandler::onRelease` records `dx`, `dy`, `duplicate`, and `layerPath`.
The `tool.move` executor calls `set_active_layer(layerPath)`, which replaces the
selection with that one layer.

## Goals / Non-Goals

- Goals: replay on every layer the drag had selected; old steps unchanged.
- Non-goals: matching layers by name across documents, recording link sets, or
  recording a drag of an unlinked layer mask.

## Decisions

- **A second parameter, not a changed one.** `layerPaths` holds the selection
  and `layerPath` stays the anchor. Steps saved before this change, which have
  no list, take the old branch. A one-layer drag records no list.
- **The selection is recorded, not the moved group.** Linked layers and locks
  are resolved at playback, as they are for a one-layer step, so the layers
  selected after playback are those the drag left selected.
- **The paths are read at the press.** An Alt-drag retargets the selection to
  the copies, whose paths do not exist when the step plays.
- **A missing layer fails the step.** Moving only the layers that still exist
  would break the arrangement silently; a one-layer step already fails. The
  paths are checked before the selection changes, so a failure leaves it alone.
- **A mask target yields to a multi-layer step.** The Move engine moves a
  targeted unlinked mask instead of the layers, so playback clears that target.
  A drag that moved such a mask records the anchor alone.
- Step parameters are stored as JSON in both the palette file and `.atn`, so
  the list needs no format change.
