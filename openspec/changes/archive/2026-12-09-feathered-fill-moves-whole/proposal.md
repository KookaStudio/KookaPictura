# Proposal: feathered-fill-moves-whole

## Why

Issue #1778 (reported during review): fill a feathered selection, keep the
selection, and drag with the Move tool. Pictura cuts the selected pixels, so
the part of the fill outside the selection's full coverage (its feathered
fringe) stays behind, and each drag leaves another faint ring. A screen
recording of Photoshop CS6 doing the same steps (Auto-Select off) shows the
whole fill moving, fringe included, with the selection following it and
nothing left behind; the Show Transform Controls box hugs the layer, not the
selection.

## What Changes

- When the selection reaches every pixel the target layer shows on the canvas
  and covers at least one of them only in part, a Move drag moves the whole layer (live preview) and translates the selection
  by the same offset, in one `Move Layer` history state.
- A selection-tool Ctrl drag of such a layer moves it whole the same way.
- A selection that misses any shown pixel keeps the selected-pixel cut, and so
  does one covering every shown pixel fully (the cut takes the same pixels).

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `tools/selection-content-move`: "Move selected pixels" gains the exception
  for a selection that reaches every shown pixel.

## Impact

- `pictura-render`: `selection_reaches_layer`.
- `pictura-app`: `move_carries_selection` bridge, `commit_move`,
  `move_selection_content`, `tool_move.cpp`.
- `docs/08-selection/selection-tools-overview.md` still states the plain rule;
  it is left for a docs task.
- No new dependencies.
