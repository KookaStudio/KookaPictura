# Design

## Context

- `transform_move` already receives Alt (`tools.cpp`, from
  `queryKeyboardModifiers`). `gesture_scale` (`geometry.rs`) and
  `gesture_scale_base` (`perspective.rs`) anchor on `opposite_handle(h)` and
  recompute everything from the press-time state, so an anchor switch needs no
  extra drag state.
- In `Free`, `Scale`, and `Rotate` the reference point `session.pivot` is a
  source-frame point and stays constant during a scale drag. A projective-base
  drag already captures `start_pivot` (document) at press.
- `ToolController::handleModifiers` returns early while a transform session is
  active, so a modifier change during a drag has no effect until the next move.

## Decisions

### D1 The anchor

`scale_anchor(handles, h, pivot)` returns the source-frame point the scale keeps
fixed:

- no Alt: the opposite handle (today's behaviour);
- Alt, corner: the reference point;
- Alt, top or bottom handle: `(handle.x, pivot.y)`; left or right handle:
  `(pivot.x, handle.y)`.

The side-handle projection keeps the dragged handle and the anchor on one line
along the scaled axis, which is what made the opposite-midpoint anchor leave
the other axis alone. Every point on that line, including the reference point,
stays fixed under a one-axis scale. When the reference point is level with the
dragged handle on an axis, that axis keeps its press-time scale (the existing
zero-length guard).

`gesture_scale` uses the reference point `session.pivot` directly.
`gesture_scale_base` pulls `start_pivot` back through the press-time inverse
homography to the source frame. Its reference-point carry then returns
`start_pivot` unchanged, so no special case is needed.

### D2 Modifier changes mid-drag

`ToolController::dragTransform(v, imagePos, mods)` holds the body of the
transform branch of `handleMoved` (snap, `transform_move`, overlay, readout).
It records `transformDragPos_`. `handleModifiers` calls it with the new
modifiers at `transformDragPos_` when a transform handle drag is live. The
press sets `transformDragPos_`, so a modifier change before any move is a
no-op re-drag. This also fixes Shift and the skew's Alt mid-drag; both were
already recomputed from press state on the next move.

## Inferred

The CS6 behaviour comes from the issue and the CS6 manual's description of
Alt-dragging a handle. No Adobe pixel oracle exists, so the tests check the
geometry only.
