# Design

- **Drag start.** `LayersTreeView::mouseMoveEvent` starts the drag when the
  press landed on an `/@fx` row and the pointer moved `startDragDistance()`;
  every other row keeps Qt's own drag start. Qt's start never fires for these
  rows because it only drags selected, drag-enabled indexes, and a press on a
  synthetic row selects its owning layer instead.
- **Banner.** The `QDrag` pixmap is a rounded label (`effectDragBanner`) with
  the text `Move %1` / `Copy %1`, where `%1` is the row's display name. It is
  placed below and right of the pointer with a negative hot spot.
  ponytail: the text is fixed when the drag starts; pressing or releasing `Alt`
  mid-drag changes the drop action but not the banner, since a QDrag pixmap
  cannot change during `exec()`.
- **Hover.** The tree viewport sets `WA_Hover`; the delegate fills an effect
  row with the next contrast shade under `State_MouseOver` (the selected-row
  shade stays distinct). Layer rows are unchanged.
- **Test seam.** `setDragRunnerForTest` replaces the blocking `QDrag::exec`,
  so a Qt test can drive a real press and move and then deliver the drop.
