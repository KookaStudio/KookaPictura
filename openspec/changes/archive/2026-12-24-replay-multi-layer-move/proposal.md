# Proposal: replay-multi-layer-move

## Why

Issue #1991: an action records a Move drag as a `tool.move` step that names one
layer, the anchor of the press. Playing the step makes that layer the only
target, so a drag that moved or Alt-duplicated several selected layers replays
on one of them.

## What Changes

- A recorded Move drag carries every layer that was selected at the press, next
  to the anchor it already carries.
- Playing the step selects those layers again before it moves or duplicates.
- A step that names a layer the document does not have fails and moves nothing.
- A step saved with the anchor alone replays as before.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `document/action-engine`: Move steps cover a multi-layer selection.

## Impact

`pictura-app` only: `tool_move.cpp`, `menu_edit.cpp`, and `tst_actions_tools`.
No engine, codec, or docs change.
