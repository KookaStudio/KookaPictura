# Proposal: live-path-mirror

## Why

Drawing a symmetric outline with the Pen or a shape tool today means drawing
one half, then duplicating and flipping it (Edit ▸ Transform Path ▸ Flip). No
Photoshop version mirrors a path while it is drawn. Paint Symmetry (CC 2018+)
mirrors brush pixels, not paths. Issue #691 asks for a live mirror as a
deliberate Kooka Pictura extension, marked non-parity.

## What Changes

- The Pen and Shape options bars gain a Mirror control: Off, Vertical, or
  Horizontal, one axis at a time. Its position is stored as a fraction of the
  document's width or height and starts at the centre. It persists with the
  other tool options.
- While Mirror is on, the canvas draws the axis across the document. Pressing
  on the axis drags it instead of drawing.
- Pen and Freeform Pen (Magnetic included): the canvas previews the mirrored
  counterpart of the subpath being drawn. When the subpath ends, the mirror is
  added in the same history step. An open subpath whose ends lie on the axis
  joins its mirror into one path, closed when both ends touch. A Pen anchor
  placed near the axis snaps onto it.
- Shape tools: the drag preview and the landed result include the mirrored
  outline in the same layer, Work Path, or pixel fill, sharing the fill and the
  stroke. A shape that overlaps its mirror is united with it. A mirrored shape
  layer is not a live shape.
- Direct Selection and the anchor tools are unchanged. The mirror is applied
  only while drawing.

Owner decisions (2026-12-07): vertical or horizontal axis, one at a time;
options-bar control plus an axis dragged on the canvas, starting at the centre;
an open Pen path joins its mirror at the axis; drawing only, no mirrored
Direct Selection edits.

## Capabilities

- ADDED `tools/live-path-mirror` — live mirror while drawing paths and shapes.

## Impact

`crates/pictura-core/src/path.rs` (mirror and join),
`crates/pictura-app/src/cxxqt_object/{paths.rs,paths/imp.rs,shapes.rs,shapes/imp.rs}`,
`crates/pictura-app/cpp/{tool_pen.cpp,tool_shape.cpp,tool_options.h,options_bar_pen.cpp,options_bar_shape.cpp,image_view.h,image_view_paths.cpp,tool_options_json.cpp}`,
a new `crates/pictura-app/cpp/path_mirror.{h,cpp}`, and their tests. `ROADMAP.md` gains a
ticked Kooka-extension line. `PARITY.md` gets a note on the Pen row only; the
feature is in no Photoshop baseline, so it adds no coverage row.
