# Proposal

## Why

`View > Snap` and `View > Snap To` are catalogue stubs (#305, parity gap UI-7, PARITY P-SHELL-04). Guides, the grid, slices and Smart Guides all ship, but no tool snaps to them except a Distort corner, which snaps to guides whenever they show (a `ponytail:`). The crop tool snaps on its own to the canvas, composite and active-layer edges, with no way to turn it off. The ruler-origin spec defers its snapping to this issue.

## What Changes

- View > Snap (`Shift+Ctrl+;`) and Snap To (Guides, Grid, Layers, Slices, Document Bounds, All, None) become working commands. Everything is on by default, the state is application-wide, and it persists in the session store. Smart Guides give up `Shift+Ctrl+;`, as in CS6.
- One snap engine (`snap.h`) collects the shown targets once per press and snaps points, moving boxes and grip-dragged boxes within 8 screen pixels per axis.
- The Marquee, Crop, Slice, Slice Select, shape, Pen, Path/Direct Selection, Move tool, selection move, Free Transform, guide drags, new ruler guides and the ruler origin all snap through it. The crop tool's private snap is removed.
- With Snap off, Smart Guides stop pulling. With Snap on, they compete per axis with the Snap To targets.

## Capabilities

### New Capabilities

- `ui/view-snap`: The Snap and Snap To commands, the snap targets and their precedence, the tools that snap, and how Smart Guides follow Snap.

### Modified Capabilities

- `ui/rulers-and-guides`: Ruler guides, moved guides and the ruler origin snap while Snap applies.
- `document/free-transform`: The Distort corner's guide snap follows View > Snap and Snap To > Guides.

## Impact

New `snap.h/.cpp` in the Qt shell. Changes to ToolController, the tool handlers listed above, CanvasScrollBars/CanvasRuler, the View menu handlers and the session store. In the Rust catalogue the Snap entries become implemented, and the Smart Guides shortcut is dropped. No new dependencies.
