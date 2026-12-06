# Design

## Engine

`snap.h` declares `SnapSettings` (the master switch plus five target flags) and
`SnapTargets`. `SnapTargets` is a value holding candidate x and y lines, each
tagged with its kind, plus an optional grid step per axis and a document-pixel
tolerance per axis (8 screen pixels / zoom, with the horizontal zoom carrying
the pixel aspect ratio). It answers three questions:

- `snapPoint(p)`: each axis independently moves to the nearest target in reach.
- `snapOffset(start, delta)`: the box `start` moved by `delta`. On each axis the
  edge (low or high) nearest a target decides the adjustment, and the adjusted
  delta is returned. A zero-size box is a point.
- `snapBox(box, grip)`: the edges a `BoxGrip` drags snap, and `Move` uses
  `snapOffset`.

Ties prefer the lower `SnapKind`: Guide, Grid, Slice, Layer, Document. The grid
is not a list of lines; the nearest multiple of the subdivision step is the
candidate.

`collectSnapTargets(settings, canvas, view, query)` reads the shown guides,
grid and slices from `ImageView`, through one const member that reads its
private overlay state. It reads the layer content boxes from the document
through `smartGuideReferences`, excluding `query.excludeLayers`, and the
document size. `query.guides = false` leaves guides out (guide drags), and
`query.excludeSlice` drops the edited slice's rectangle.

## State and wiring

`ToolController` owns the `SnapSettings`: `buildTools` seeds them from
`SessionState`, the View menu handlers edit them, and `saveSession` reads them
back. The frame installs a snap provider on each `CanvasScrollBars`, which
reads the current settings and forwards them to both rulers and the origin
corner. Handlers call `ToolServices::snapTargets(query)`.
The controller caches the result for the current press, keyed on the query,
so a pointer move never re-walks the layers. `smartGuidePullPx()` returns 8
with Snap on and 0 with it off: a 0 threshold keeps the exact-alignment lines
and drops the pull.

## Per tool

Point tools (marquee, slice, shape, pen) snap the press and the current point.
Box tools (crop, slice select) use `snapBox` on the grip they drag. Move-like
drags (Move tool, selection move, path components and anchors, Free Transform
move) remember the bounds at press and use `snapOffset` on the raw pointer
delta. Free Transform handles snap the handle's press-time position plus the
delta, with corners as points and sides as their midpoints, and feed the
adjusted pointer to `transform_move`. The Distort guide-line feedback stays,
fed by the snapped lines.

## Smart Guides

The Move tool runs `smartGuideSnap` with `smartGuidePullPx()` and the Snap To
offset, then keeps, on each axis, the one with the smaller adjustment. A
Snap To win drops that axis's Smart Guide lines and gaps.

## Approximation

CS6 does not document the snap distance, the target precedence, or whether a
hidden target attracts. The 8-pixel distance matches the shipped Smart Guides
and the Distort snap.
