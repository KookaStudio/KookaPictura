# Design

## Zoom row

The row reads left to right as `[zoom box] [Zoom Out] [slider] [Zoom In]`, matching
the CS6 Help labels D, E, F, and G. The zoom box is a `NumericField` configured
like the status bar's zoom box (1–3200%, a `%` suffix, fractional entry allowed).
`valueCommitted` sets the zoom about the viewport centre, and `syncFromCanvas`
writes it back with `setValue`, which emits nothing, so the two never loop. The
buttons call `ImageView::zoomOut` / `zoomIn`, the same ×1.2 step about the viewport
centre that the View menu handlers use. `syncFromCanvas` disables Zoom Out at
the 1% bound and Zoom In at the 3200% bound. With no canvas, the box, buttons, and
slider are all disabled.

## Thumbnail gestures

`NavigatorThumbnail` keeps one gesture state per press:

- **Ctrl press:** a zoom-area band anchored at the press point. A move updates
  the band, which is painted dashed in the proxy colour. On release, a band whose
  sides are both at least 3 thumbnail pixels calls `zoomAreaPicked(QRectF
  imageRect)`. A smaller band counts as a click and recentres on the press point.
  Qt reports macOS Cmd as `Qt::ControlModifier`, so one test covers both platforms.
- **Press inside the proxy:** stores `grab = cursorImage − proxyCentreImage`. Each
  move recentres on `cursorImage − grab`, so the proxy follows the pointer without
  jumping.
- **Press outside the proxy:** recentres on the press point, then continues as a
  grab with a zero offset, so dragging keeps panning.

The panel turns `zoomAreaPicked` into a zoom of `min(viewW / rectW, viewH / rectH)`
(clamped by `setZoom`) about the viewport centre, followed by a `panBy` that puts the
rectangle's centre at the viewport centre. Both calls run synchronously inside one
mouse release, so the canvas repaints once. Neither touches History.

## Proxy colour

`SessionState::navigatorProxyColor` stores the colour as `#rrggbb`, with the Light
Red preset (`#ff4a4a`) as the default. An invalid stored value loads the default.
History Options uses the same session store for panel options. The proxy is painted
with a 2-pixel cosmetic pen in that colour.

**Panel Options…** stays in the static panel-menu table as a disabled row. The panel
host registers a menu hook for `navigatorPanel`, as the Info panel does. The hook
enables the row, clears its "not implemented yet" tooltip, and connects it once
(guarded by a dynamic property) to `NavigatorPanel::openPanelOptions()`. This avoids
adding a catalogue command, along with its goldens and allowlist rows, for a
panel-local dialog.

The dialog (`navigatorPanelOptionsDialog`) has a "Proxy View Area" group holding a
`Color:` combo and a `ColorSwatchWidget`. Choosing a preset updates the swatch. Choosing
Custom… or clicking the swatch opens `QColorDialog`, and cancelling that picker restores
the previous choice. OK applies and persists the colour; Cancel changes nothing.

## Shared guide colours

`kGuideColors`, `swatchIcon`, and `colorCombo` move verbatim from the anonymous
namespace of `preferences_dialog.cpp` into `guide_colors.{h,cpp}` as
`guideColorCombo()`. They keep the
`pictura::PreferencesDialog` translation context, so existing translations still
resolve. This is a pure move, and the Preferences behaviour does not change.

## Removed

The Fit and 100% buttons are removed from the panel (decided with the owner on
#520). The `Navigator zoom controls` requirement is removed and replaced by `Navigator CS6 zoom row`.
