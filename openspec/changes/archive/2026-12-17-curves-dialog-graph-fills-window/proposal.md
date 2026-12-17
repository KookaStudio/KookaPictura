# Proposal

## Why

Reported on #1883 while reviewing the point-merge fix: the destructive Curves
dialog can be resized, but its graph keeps a fixed size, so a larger window
only adds empty space beside and below it.

## What Changes

- The Curves dialog's graph fills the free width and height of the dialog as
  it is resized. The plot stretches to the graph's rectangle, so it may be
  wider than it is tall; the grid, histogram, ramps and curve follow it.
- Its minimum size is the previous fixed size, so the dialog opens as before.
- The Properties panel keeps its square plot, and the Contour and Merge to HDR
  Pro editors are unchanged.

## Capabilities

### Modified Capabilities

- `imaging/curves-secondary-controls`: the dialog's graph resizes with the
  window.

## Impact

`CurveWidget` gains `useStretchLayout()`; `CurvesControls` and `CurvesDialog`
give the dialog graph the layout stretch. New `tst_curves_controls` case.
