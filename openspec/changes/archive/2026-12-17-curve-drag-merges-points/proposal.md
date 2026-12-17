# Proposal

## Why

Issue #1883: dragging a curve point onto or past its neighbour leaves two
points one level apart instead of merging them into one. In the Curves dialog
and Properties panel the drag clamps the point strictly between its
neighbours, and in the Contour and Merge to HDR Pro editors a drag that lands on
a neighbour's input is refused. Either way the user cannot fold two points into
one by dragging, and must delete the extra point by hand.

## What Changes

- Dragging a point so the cursor overlaps another non-endpoint point's square
  removes that point; the dragged point stays selected at the drag position.
  A drag that only passes a neighbour's input, above or below it, removes
  nothing and clamps as before. Endpoints are never removed.
- This applies to every `CurveWidget` editor: the Curves dialog, Curves
  Properties, the layer-style Contour editor and Merge to HDR Pro.
- Numeric Input entry, arrow-key nudges and on-image targeted drags keep the
  strict clamp, so no point is removed without a direct drag.

## Capabilities

### Modified Capabilities

- `ui/shared-widgets`: the curve widget merges points under a drag.

## Impact

`crates/pictura-app/cpp/panels/curve_widget.{h,cpp}` only; new cases in
`tst_shared_widgets`. No engine, codec or document format change.
