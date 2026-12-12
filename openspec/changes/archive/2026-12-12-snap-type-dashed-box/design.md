# Design: snap-type-dashed-box

## The two boxes

- **Ink box**: `typeInkBox` of the preview at the press, as today.
- **Dashed box**: the bounding rect of the polygon the overlay draws dashed.
  That is `TypeFrame::polygon()`, or `pathPolygon` for type inside a closed
  path. It is empty for type on an open path and for point type before its
  layout box is known. An empty box takes no part.

The tool records both boxes and the frame origin at the start of the drag.
Each pointer move translates both boxes by the same offset.

## Choosing per axis

`snapTypeBoxes` (snap.cpp) snaps each box the way the Move tool snaps its
content box:

1. `smartGuideSnap(box, …)` when Smart Guides are shown.
2. Merge with the Snap To targets using `mergeSnap(…)`.

A box "found" an axis when it has a Smart Guide line on that axis, or when
the Snap To targets reach one of its edges on that axis. For each axis, the
found box with the smaller `|delta|` wins, and the ink box wins a tie. The
result keeps the winning box's delta, lines and gaps for that axis. It is pure,
so `tst_view_snap` tests it without a canvas.

`SnapQuery.excludeLayers` holds the edited layer, so the text never snaps to
its own committed pixels. When View > Snap is off, the targets are empty and
the Smart Guide pull is zero, as for the Move tool.

## File size

`tool_type.cpp` sits near the 1200-line cap. The selection logic therefore
lives in `snap.cpp`, and the tool change adds only a few lines.
