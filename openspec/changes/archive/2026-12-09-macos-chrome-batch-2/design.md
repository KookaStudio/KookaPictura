# Design

## Cursor hotspots

Qt's Cocoa plugin builds the `NSCursor` from `[NSImage imageFromQImage:]`,
which sizes the image in points from the pixmap's device pixel ratio, and
passes `QCursor::hotSpot()` through unchanged as the `NSCursor` hotspot, also
in points. xcb uses the hotspot as a pixel offset into the image.
`cursor_detail::hotspotScale(dpr)` returns 1 on macOS and `dpr` elsewhere;
`hotspotPixel()` maps a cursor's hotspot back to pixmap pixels for tests that
sample the artwork. A probe against Homebrew Qt 6.12.1 confirmed a 64×64 2×
pixmap with hotspot (9,2) becomes a 32×32 pt `NSCursor` with hotspot (9,2).

## System cursors on macOS

`usesPlatformCursor(shape, platformName)` is keyed on the cocoa platform
plugin, not `Q_OS_MACOS`: the offscreen suites on a Mac keep exercising the
library artwork, and a test checks the predicate without the cocoa plugin.

## Menu chrome

`QIcon::setIsMask(true)` reaches Cocoa as `NSImage.template`; it changes
nothing in Qt-drawn widgets. The corner widget is built before the Options bar
exists, so `placeMenuCorner()` runs from both the menu install and the Options
bar build; it reads `QMenuBar::isNativeMenuBar()` at runtime, because the
offscreen plugin draws an in-window bar on macOS too.

## UI size in the native menu

A `QWidgetAction` row inside an open `NSMenu` is drawn by Qt but the menu's
tracking loop neither flushes its deferred repaints nor reliably routes its
clicks. Under cocoa the registrar skips the row and leaves the existing
`window.uiSize` readout (label provider "UI Size: N%") and the three commands
as native rows, refreshing the registry on `aboutToShow`.
