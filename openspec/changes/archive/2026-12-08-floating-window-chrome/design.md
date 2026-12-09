# Design

## Context

`DocumentFloatWindow` is a frameless `Qt::Tool` top-level (or an in-frame child
overlay in tests) with a custom header: a `DocumentWindowTitle` and a
`TabCloseButton`. Its label already carries the zoom and the mode/bit depth
(`fullLabel`), but the window has no window buttons and no status bar of its
own. The application's single `QStatusBar` shows the active window's zoom and
readout, so a floated document's numbers live away from the window.

The float owns its drag and grip geometry; the registry owns the document area
and knows each window's canvas and `PictureView`. `DocumentRegistry::
updateTabTitle` already runs on every zoom and document change and calls
`DocumentFloatWindow::setLabel` for each float.

## Goals / Non-Goals

**Goals:**

- Give a floating window the CS6 window buttons (minimize, maximize) and a
  bottom status bar with an editable zoom field and a document-sizes readout.
- Keep the tab strip, tile panes, and application status bar as they are.
- Keep the collapse/maximize/restore state local to the window.

**Non-Goals:**

- Per-window status bars on tabs or tile panes.
- The other CS6 status readouts (Document Dimensions, Scratch Sizes, Efficiency,
  Timing, Current Tool, Exposure) in the floating status bar.
- Persisting collapse or maximize state across sessions; the layout is not
  persisted.

## Decisions

### D1. Buttons are header children, drawn from icons

The minimize and maximize controls are `QToolButton`s built like
`TabCloseButton`, with the new `window.minimize`, `window.maximize`, and
`window.restore` icons. They sit before the close control in the header layout.
The minimize control shows `window.restore` while collapsed; the maximize
control shows `window.restore` while maximized. Both keep the same hover rule as
the close control.

### D2. The float owns collapse and maximize geometry

`DocumentFloatWindow` stores `collapsed_`, `maximized_`, and the pre-collapse or
pre-maximize `restoreGeometry_`. Minimize lowers the minimum height to the
header strip, hides the body and status bar, hides the grip, and resizes to the
header height at the same top-left; restoring reverses each step. Maximize asks
a bounds provider for the document area (wired by the registry to
`documentAreaGlobalRect()`), fills it, and hides the grip; restoring returns to
the saved geometry. Minimizing a maximized window first restores it, and
maximizing a collapsed window first expands it, so the saved geometry is always
the normal one.

A header drag is ignored while the window is maximized, so a maximized window
does not slide out of the area while its button still offers restore. A
collapsed window can still be dragged by its header.

### D3. The status bar reads and writes the window's canvas

The float builds a `documentFloatStatusBar` below the body with a `NumericField`
(`1`–`3200`, suffix `%`) and a `QLabel`. `DocumentRegistry::updateTabTitle`
already runs for every float on each zoom and document change; it calls
`DocumentFloatWindow::setStatusReadouts(zoomPercent, documentSizesText(view))`.
The field emits `onZoomCommitted`, which the registry routes to that window's
`ImageView::setZoom` about the canvas centre, the same call the application
status bar uses. `NumericField::setValue` emits nothing, so the programmatic
sync cannot feed back into the canvas.

### D4. The Doc sizes readout is one shared helper

`documentSizesText(PictureView*)` moves into `status_readouts.{h,cpp}` and
formats `document_size_bytes()` as `Doc: <used>/<limit>` with the existing
kilobyte/megabyte rule. `InfoPanel` calls the same helper, so the Info panel and
the floating status bar cannot drift apart.

## Risks / Trade-offs

- A maximized window does not re-fit if the document area resizes while it is
  maximized. Re-fitting would need an area-resize hook; the window returns to a
  correct geometry on restore. This is acceptable for the first version.
- The minimize control's restore glyph is the same overlapping-squares icon the
  maximize control uses when maximized. Windows MDI uses the same restore glyph
  for both, so this follows the reference.

## Migration Plan

Change the float, the registry wiring, the readout helper, the icons, and the
theme; add the Qt Test suite; build and run it. To roll back, revert the source
and asset changes and re-run the icon and test gates.
