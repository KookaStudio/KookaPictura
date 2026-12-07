# Design: paths-fill-stroke-dialogs

## Fill

`FillDialog` gains an optional Rendering group (Feather Radius, Anti-alias),
shown only when it is built for a path. History is enabled in its Contents
list. Both Edit > Fill and Fill Path share the one dialog.

The bridge call `paths_fill_with` takes the content kind (colour, pattern
preset, history), Mode, Opacity, Preserve Transparency, Feather, Anti-alias
and a subpath list (empty means the whole path). It builds the coverage in
this order:

1. Take the path's nonzero coverage, or that of only the listed subpaths.
2. With Anti-alias off, threshold it at 50 %.
3. With a feather radius, run it through the same Gaussian feather that Make
   Selection uses.
4. Fill through the existing `bucket::fill` engine.

The History source reads `History::brush_source_surface(layer)`. That surface
is document-sized, so it is sampled as a `BucketPaint::PatternOffset` and no
engine change is needed. A layer mask target refuses History, because the
brush source holds layer pixels only.

## Stroke

`ToolController::strokeAlongPath(tool, runs, simulatePressure)` presses,
moves and releases the chosen tool's own handler along each run, so the
stroke uses the tool's current options exactly as a drag would. While it
runs, the controller reports the run's pressure. It refuses during a live
drag, and a run whose press does not start a drag counts as refused (for
example, a Clone Stamp with no source).

Rust supplies the runs. `paths_stroke_runs(view, subpaths, simulate)`
flattens the path (or the listed subpaths) and resamples each run every
2 px, so a long straight segment carries a smooth pressure ramp. Each sample
is `[x, y, pressure]`. With Simulate Pressure, pressure is `sin(π·s/L)`
along the run's arc length; without it, pressure is 1.

## One history state

Each tool's release records its own state. `DocumentSession` gains a history
group: while one is open, `capture_with` keeps its bookkeeping but defers the
capture, and it unions the hint rectangles. Closing the group captures once
under the group's label when anything changed. Fade is cleared, because it
would otherwise fade only the last run.

## Subpaths

The path selection tools already expose `PathSelectionSession`. The panel
reads it from the controller while Path Selection or Direct Selection is
active. A subpath counts as selected when its whole component is selected or
when any of its anchors is. The selection is used only while the tool edits
the panel's targeted path, not a shape layer's outline.
