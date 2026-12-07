# Design: live-path-mirror

## The axis

`PenOptions` and `ShapeOptions` each gain `mirrorAxis` (0 Off, 1 Vertical,
2 Horizontal) and `mirrorPosition` (0–1, default 0.5). The position is a
fraction of the document's width (vertical axis) or height (horizontal axis).
The axis therefore starts at the centre of any document and keeps its relative
place across document switches. The two groups keep separate axes, like every
other option on their bars. Sharing one axis would need an object handed to
both groups for a single pair of numbers.

A small helper, `path_mirror.{h,cpp}`, holds what both handlers share:

- the axis in image coordinates for a document size;
- the reflection `QTransform`;
- hit-testing the axis (8 screen pixels, the Pen's own anchor radius);
- snapping a point onto the axis within that radius.

`ImageView::PathOverlay` gains `QLineF mirrorAxis`. The canvas paints it as a
dash-dot line in the path colour, with a square grip at each end, when it is
not null. The grips sit on the document's edge. Pressing within the hit radius
of a grip starts an axis drag. Moving the pointer updates `mirrorPosition`
through the options group. The press draws nothing and records no history
state, since the axis is a tool option.

The grips, not the whole line, take the press, because the Pen must be able to
place anchors on the axis: a half outline that should close on its mirror
starts and ends there. A press near the axis but away from its grips draws,
and the anchor snaps onto the axis.

## Pen and Freeform Pen

The live preview is built in C++ only. `refreshOverlay` reflects the curve of
the subpath being drawn, the rubber band, and the Freeform or Magnetic trail
with the axis transform, and adds them to `overlay.preview`. The Work Path
itself holds only the drawn half until the subpath ends. Undoing an anchor
mid-drawing therefore works exactly as before.

The geometry lives in `pictura_core::path`:

- `MirrorAxis { Vertical(x), Horizontal(y) }`;
- `Subpath::mirrored(axis)`: reflect every anchor and handle, then reverse
  the point order, swapping in and out handles, so the copy keeps the
  original's direction (a reflection flips the winding; reversing restores
  it).
- `VectorPath::mirror_subpath(sp, axis, tolerance) -> bool`, applied to the
  subpath that just ended:
  - closed: append the mirrored copy as a new closed subpath;
  - open, first and last anchor within `tolerance` of the axis: move both
    ends onto the axis and replace the subpath by one closed subpath, the
    drawn points followed by the mirrored interior points. At each joined end
    the point keeps its drawn handle on the inner side and takes the reflection
    of that handle on the other side.
  - open, one end on the axis: join at that end into one open subpath;
  - open, neither end on the axis: append the mirrored copy as a new open
    subpath.
  - a subpath with fewer than two anchors is left alone (returns false).

The bridge stores the mirror on `PictureViewRust` (`path_mirror:
Option<(MirrorAxis, f64)>`), set by a new `path_set_mirror(view, axis, at,
tolerance)`. The Pen handler calls it on every press, so the stored axis is
always the current one. Every Rust function that ends a subpath applies it
before it commits, so the mirror lands in that same history step:

- `path_close`, `path_close_and_save` ("Close Path");
- `path_add_freeform`, `path_add_freeform_and_save` ("Freeform Pen");
- `path_add_magnetic`;
- `path_finish`, `path_finish_and_save`.

`path_finish` records no state today, because each anchor was its own step.
With a mirror it records "Mirror Path", so undo removes the mirror and leaves
the drawn half. The Pen reaches it on a tool switch in Path mode; Enter in Path
mode goes through `path_finish_and_save`, whose "Save Path" state holds the
mirror. In Shape mode the finish is followed at once by
`shape_add_work_path_layer`. Its single "Pen Tool" state captures the mirrored
Work Path, and undo restores the unmirrored Work Path from before.

`path_mirror_owed(view)` reports whether the subpath being drawn will be
mirrored, so the canvas previews a reflection only when one will land.

Only a subpath begun while Mirror was on is mirrored. The bridge remembers the
subpath index that `begin_drawing` / `append_corner` started under the mirror.
`path_resume` clears it, so extending an existing open subpath never doubles
an earlier mirror.

A new Pen anchor snaps onto the axis when it lands within the hit radius. The
snap is applied after the smart-guide snap and before Shift's 45° constraint.
This is what makes the join usable: the ends land exactly on the axis.

## Shape tools

`ShapeSpec` gains `mirror_axis: i32`, `mirror_at: f64` (image coordinates),
and `outline: Vec<f64>`, an outline override in the `shape_coords` form.
`outlines(spec)` behaves as follows:

1. With a non-empty `outline`, decode it and use it as the shape's geometry.
2. Otherwise build the drawn outline. With `mirror_axis != 0`, append
   `Subpath::mirrored` of every subpath.

Every Shape mode (layer, Path, Pixels), the preview (`shape_outline`) and the
path operations already read `outlines`, so all of them pick up the mirror.
`live_shape` returns `None` when the spec is mirrored: two components are not
one live rectangle or ellipse.

Shape layers and pixel shapes fill with the even-odd rule. A shape that
overlaps its mirror would get a hole cut where the halves overlap. The Shape
handler therefore checks, in C++, whether the drawn `QPainterPath` intersects
its reflection. When it does, the handler passes `drawn.united(reflected)` as
the `outline` override. This uses the same Qt path booleans as Combine, and it
flattens curves exactly as Combine does today. The union runs once, when the
shape lands; the drag preview outlines the drawn shape and its plain
reflection, so a drag does not run path booleans on every move.

ponytail: an overlapping mirrored shape is united through Qt's path booleans,
which return polygons. The ceiling is curve fidelity for overlapping mirrored
shapes, the same as the existing path operations.

## Out of scope

- Diagonal and custom-angle axes, and several axes at once.
- Mirroring Direct Selection or anchor-tool edits.
- Storing the mirror link in the document or the PSD.

These become follow-up issues if wanted.
