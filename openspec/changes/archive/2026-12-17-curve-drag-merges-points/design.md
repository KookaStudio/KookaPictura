# Design

## Context

`CurveWidget` has two drag paths. With `enableCurvesControls()` (Curves dialog
and Properties) a drag calls `moveSelected`, which clamps the input to
`(previous + 1) .. (next - 1)`. Without it (Contour, Merge to HDR Pro) the
drag works in unit floats and refuses an input equal to another point's.

## Decisions

- A new private `absorbUnder(cursor)` runs at the start of each drag move on
  both paths. It removes the dragged point's neighbour while the cursor is
  within 6 px of it on both axes (the drawn squares then overlap), repeating so
  a stack of overlapping neighbours goes in one move, and re-selects the
  dragged point under its new index. Only neighbours qualify: the clamp stops a
  drag at the next point, so a point in between shields those beyond it.
  Earlier revisions removed every point whose input the drag crossed, then any
  overlapped point; review found both deleted points the dragged point could
  not reach.
- The existing clamp then runs unchanged against the new neighbours. A drag
  onto an endpoint therefore stops one level short of it (Curves) or keeps its
  last input (legacy path), as it did before.
- `moveSelected` itself is unchanged, so the numeric Input field, arrow-key
  nudges and the on-image tool keep the strict clamp.
- When the absorb removed points but the clamp left the dragged point where it
  was, the move still re-interpolates and emits `curveChanged` once.

## Risks and trade-offs

The merge rule follows the CS6 behaviour as described in issue #1883 and
observed in Photoshop; it is not in Adobe's published help, so it is
behavioural rather than oracle-verified.
