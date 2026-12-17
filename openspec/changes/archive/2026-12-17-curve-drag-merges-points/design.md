# Design

## Context

`CurveWidget` has two drag paths. With `enableCurvesControls()` (Curves dialog
and Properties) a drag calls `moveSelected`, which clamps the input to
`(previous + 1) .. (next - 1)`. Without it (Contour, Merge to HDR Pro) the
drag works in unit floats and refuses an input equal to another point's.

## Decisions

- A new private `absorbUnder(cursor)` runs at the start of each drag move on
  both paths. It removes the first non-endpoint point, other than the dragged
  one, whose widget position is within 6 px of the cursor on both axes (the
  drawn squares then overlap), and re-selects the dragged point under its new
  index. A first version removed every point whose input the drag crossed;
  review found it deleted points the cursor passed far above or below, so the
  rule is spatial.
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
