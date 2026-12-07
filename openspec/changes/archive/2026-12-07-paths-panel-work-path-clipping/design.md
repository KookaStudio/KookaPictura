# Design: paths-panel-work-path-clipping

## Make Work Path

`pictura_select::trace_path(selection, tolerance) -> VectorPath`:

1. `contour_within(selection, 128, bounds)` gives closed lattice loops with the
   inside on a fixed side, so holes wind opposite to outer boundaries and the
   panel's nonzero fill and selection keep them open.
2. Each loop becomes fit points: the midpoint of every lattice edge, plus every
   vertex whose two edges are both at least 2 px long. A 1-px staircase becomes
   a straight run of midpoints, and a rectangle keeps its exact corners.
3. `pictura_core::path::fit_closed(points, tolerance)` runs a closed
   Douglas-Peucker pass at `tolerance`. A kept vertex that turns by more than
   75° is a corner. Each run between corners is fitted with Schneider's
   least-squares cubic fit (Graphics Gems I), split at the worst point until
   every point is within `tolerance`. A run that already lies within
   `tolerance` of its chord stays a straight segment with no handles. A loop
   with no corner is fitted as one closed run whose seam tangent is centred.
4. Points between two fitted cubics are smooth; corner points keep independent
   handles (or none).

`ponytail:` the corner threshold and the midpoint pre-pass are Kooka's own;
CS6's fitter is closed. A feathered selection is traced at its 50 % edge, as
the spec says feather is discarded.

The bridge `paths_make_work_path(view, tolerance)` traces the live selection,
replaces `doc.work_path`, sets the Work row active, moves the selection into
the "last deselected" slot, and records one `Edit::Meta` state, which snapshots
both the document and the selection.

## Clipping path

`Document.clipping_path: Option<ClippingPath { name, flatness: Option<f64> }>`
rides history like `guides` (snapshots are document clones). It names a saved
path, as resource 2999 does. Rename rewrites the name; delete clears it when no
remaining saved path has the name.

Resource 2999 layout (GIMP's reader and writer, the only public description):
Pascal name, then flatness as 16.16 fixed (signed int16 integer part, uint16
fraction), then a 2-byte fill rule written as 1. A flatness of 0, or a
resource that ends after the name, reads as blank. On save, 2999 is replaced
only when the designation differs from the stored resource, so an unedited
file keeps its bytes.

EPS: a designated flatness emits `<f> setflat` before the clip.

## Panel menu and options

The transcribed `pathsPanel` rows stay in `panel_group_menu.cpp`; their wiring
is a panel hook (`setPanelMenuHook`) that enables and binds the rows by label
on each show, as the Navigator does, so Close / Close Tab Group stay.
Thumbnail heights by index are 0 / 16 / 32 / 48 px. The index is stored as
`SessionState::pathsThumbSize`.
