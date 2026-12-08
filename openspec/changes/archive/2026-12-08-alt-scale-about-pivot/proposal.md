# Proposal: alt-scale-about-pivot

## Why

Issue #1723: holding Alt while dragging a Free Transform scale handle does
nothing. In CS6, Alt scales about the reference point instead of the opposite
handle, so the side opposite the dragged handle moves too. Only the
opposite-handle scale is implemented. Alt already reaches the scale gesture on
every pointer move, but the gesture ignores it. A modifier change with the
pointer still is dropped during a transform drag, so pressing or releasing Alt
does nothing until the pointer moves.

## What Changes

- With Alt held, a corner-handle scale keeps the reference point's document
  position fixed on both axes. A side-handle scale keeps it fixed on that
  handle's axis only, and the other axis is unchanged. Shift still locks a
  corner's aspect ratio.
- This applies to every handle scale: `Free` (similarity and projective-base
  box) and `Edit > Transform > Scale`.
- Pressing or releasing a modifier during a transform drag re-runs the drag at
  the last pointer position, so the anchor switches at once and nothing
  commits.
- The Ctrl gestures (distort, Ctrl+Shift skew, Ctrl+Alt+Shift perspective) are
  unchanged. CS6's Ctrl+Alt symmetric distort stays out of scope.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `document/transform-reference-point`: "Pivot-anchored gestures and numeric
  setters" gains the Alt exception to the opposite-handle anchor.

## Impact

- `crates/pictura-app/src/cxxqt_object/impl_transform`: `gesture_scale` and
  `gesture_scale_base` take Alt; the new `scale_about_pivot.rs` holds the
  anchor choice and its tests; `dispatch.rs` passes Alt through.
- `crates/pictura-app/cpp`: `tool_transform.cpp` gains `dragTransform`, used
  by `handleMoved` and `handleModifiers`.
- New Qt suite `tst_transform_alt_scale`.
- No new dependencies.
