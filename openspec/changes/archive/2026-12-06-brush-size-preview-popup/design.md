# Design

## State

`ToolController` already tracks `outlinePointerInside_` and
`outlinePointerWidgetPos_`, but both are cleared when the pointer leaves the
canvas (`tools_input.cpp` `mouseLeft`) and the image position is not retained.
Add:

- `QPointF lastHoverImagePos_` and `bool lastHoverValid_`, written in
  `handleMoved` / `handlePressed` whenever the pointer is inside the canvas and
  reset on unbind.
- `bool brushPickerOpen_`, set through a public
  `setBrushPickerOpen(bool)` called from the picker.

## Refresh path

`refreshBrushOutline()` keeps its existing pointer-inside branch. When the
pointer is outside the canvas and the picker is open, it draws at
`lastHoverImagePos_`, or at `widgetToImage(canvas rect centre)` when no hover
was recorded. Otherwise it clears as before. `updateBrushOutline` keeps its
tool/session guards, so a non-brush tool or a transform session still wins.

`handleMoved` / `handlePressed` update the retained position before any early
return, matching the existing outline-pointer bookkeeping.

## Picker signals

`BrushPresetPicker::showEvent` emits `opened`; `hideEvent` emits `closed`. The
constructor connects them to `ToolController::setBrushPickerOpen`. On open the
controller refreshes (showing the retained/centre ring); on close it clears the
canvas outline.

The canvas `leaveEvent` clears the outline directly before emitting
`mouseLeft`, so `tools_input.cpp` re-refreshes on `mouseLeft` while
`brushPickerOpen_` is true, keeping the pinned ring visible when the pointer
moves from the canvas onto the picker.

## Zoom and size

The outline stays in image space, so `ImageView::setBrushOutline` scales it for
free. `brushTipChanged` joins `brushSizeChanged` in calling
`refreshBrushOutline`, so a hardness change re-asserts the ring (its diameter is
unchanged, as the diameter is the size).
