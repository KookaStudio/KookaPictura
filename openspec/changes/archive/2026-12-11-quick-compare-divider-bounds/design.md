# Design

## Context

`QuickCompare` stores the divider as a fraction of the canvas widget and maps it
to widget pixels with `divider_ * width` (Left/Right) or `divider_ * height`
(Top/Bottom). The canvas paints the document at any zoom and pan, so the
document usually occupies only part of the widget; the widget fraction therefore
maps outside the image. `paintBefore` clips the before image to a widget-space
band, `paintChrome` draws the line across the full widget, and `nearDivider`
grabs the whole widget strip.

The document rect already exists inside `paintEvent` as `docDevice`, in the
unrotated view frame. `ImageView::documentWidgetRect()` exposes the same rect in
widget space: the crop canvas when a crop box is active, turned by Rotate View.

## Goals / Non-Goals

**Goals:**

- The divider, its line, handle, Before clip and grab zone never leave the
  document while the document is visible.
- The divider still stays put on screen while zooming and panning when the
  document covers that position.

**Non-Goals:**

- Re-anchoring the divider to the document under zoom/pan.
- Changing the split or Single View behavior.

## Decisions

### D1. Clamp the effective position, keep the widget fraction

`dividerWidgetPos()` maps the stored fraction to widget pixels and clamps the
result into `documentWidgetRect()` along the mode's axis. The stored fraction
stays a widget fraction, so zoom and pan keep the divider put while the document
covers it; when the document moves or shrinks away, the divider pins to the
nearest document edge. Dragging still stores the cursor's widget fraction, so a
drag past the edge pins the divider without changing the drag math.

### D2. One clamped position for every consumer

`beforeRegion`, `paintChrome` and `nearDivider` all call `dividerWidgetPos()`, so
the clip, line, handle and grab zone share the clamped position. `paintChrome`
spans the intersection of the document rect with the widget, so a zoomed-in
document keeps the full-canvas line while a zoomed-out one stops at the image.
`nearDivider` requires the perpendicular coordinate to be inside the document
rect, matching the drawn line.

### D3. Rotate View and crop use the same rect

`documentWidgetRect()` maps the unrotated document rect through
`viewRotation()`, so a rotated document clamps along its widget-space bounding
box. A crop box makes `cropCanvasImageRect()` the source, matching what
`paintEvent` already clips to.
