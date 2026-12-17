# Design

## Context

`CurveWidget` has two drag paths. With `enableCurvesControls()` (Curves dialog
and Properties) a drag calls `moveSelected`, which clamps the input to
`(previous + 1) .. (next - 1)`. Without it (Contour, Merge to HDR Pro) the
drag works in unit floats and refuses an input equal to another point's.

## Decisions

- A new private `absorbCrossed(input)` runs at the start of each drag move on
  both paths. It compares whole input levels. It removes every non-endpoint
  point other than the dragged one whose level lies in the half-open span from
  the dragged point's current level (exclusive) to the target level
  (inclusive), so a fast drag past several points removes them all. It then
  re-selects the dragged point under its new index.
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
