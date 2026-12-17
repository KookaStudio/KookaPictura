# Design

## Decisions

- `CurveWidget::plot()` already maps every coordinate through separate width
  and height. A `stretch_` flag, set by `useStretchLayout()`, returns the full
  inset rectangle instead of its largest square, so no paint or hit-test code
  changes.
- The dialog drops `setFixedSize` for `setMinimumSize` at the old size, and
  the graph and the Curves controls take layout stretch 1. The rest of the
  dialog keeps its natural height.

## Risks and trade-offs

CS6's dialog keeps a square graph; a non-square plot is a deliberate
divergence requested on #1883 for better use of a resized window.
