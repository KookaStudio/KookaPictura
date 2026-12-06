# Design

## Page structure

`PropertiesPanel` keeps one layer page. The layer page now owns a
`QStackedWidget` with two entries:

- `contentPage_`: `PropertiesPixelLayer` for pixel/background layers, or the
  existing `info_` summary plus `DynamicTextSection` for every other
  non-adjustment layer.
- `maskPage_`: `PropertiesMaskPage`, holding the layer-mask and vector-mask
  sections moved out of `properties_panel.cpp`.

The panel header becomes a row: a checkable picture tab, a checkable Mask tab
(hidden without a mask), and the bold title label. `setLayerTab(index)` swaps
the body stack and keeps the two tab buttons in step without re-emitting.

`showLayer` picks the title and icon from the row kind, shows the picture tab
for pixel layers or any masked layer, shows the Mask tab only for a masked
layer, and calls `setTarget` on the pixel page and the mask page. A selected
Mask tab is preserved across refreshes while the new layer still has a mask.

## Transform section

`PropertiesPixelLayer` builds a grid: an aspect-lock button spanning the W/H
rows, W and X on the first row, H and Y on the second, and the Angle field with
the Mirror H / Mirror V buttons on the third. W/H/X/Y are integer pixel fields;
Angle is one-decimal degrees.

The page does not edit the layer directly. On the first live field change it
opens the existing Free Transform session through
`ToolController::beginFreeTransform(path)`, records the layer rect as the
session's source size, and moves the reference point to the top-left
(`setTransformPivotPreset(0)`) so X/Y mean the layer's left/top and W/H scale
from that corner. It then calls the existing `setTransformWidth` /
`setTransformHeight` / `setTransformPosition` / `setTransformAngle` setters.
A committed field sets the history label "Transform" and calls
`commitFreeTransform`; Mirror H/V use `applyTransformOp` with the CS6 labels.

While the session belongs to the page, the fields read the live readouts
(`transform_width_pct`, `transform_pivot_x`, ...) so linked W/H stay in step.
After the commit they read `transform_api::layerRect` again. A session opened by
another tool disables the fields; a session opened by the page is cancelled if
the target changes or the page is cleared. A layer that
`layer_can_free_transform` refuses (locked, group, adjustment, smart object
without transformable content) disables the fields.

## Align and distribute section

The section mirrors the Move tool's options bar: the same edge order, icons,
labels, and `Align To` values. The buttons emit the panel's new
`alignRequested` / `distributeRequested` signals, which `frame_build.cpp`
routes to the same `MenuRegistrar` handlers as the options bar. Enablement is
computed in the page from `selected_layer_paths`, `align_can`, and
`distribute_can`, and the Align To menu reads and writes
`MoveOptions::alignTo` through the Move tool's `MoveGroup`, so the options bar
menu and the page never disagree.

## Collapsible sections

A local helper builds a checkable bold `QToolButton` header with a chevron icon
and the section's content widget; toggling hides or shows the content. Both
sections start expanded.

## Size split

`properties_panel.cpp` was already at the 1200-line code cap. Moving the mask
sections into `PropertiesMaskPage` and the new pixel content into
`PropertiesPixelLayer` keeps the panel under the cap and isolates the new
behaviour.
