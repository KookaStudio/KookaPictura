# Design

## Context
Qt already exposes native controls. The shell builds many dialogs lazily and custom paints the canvas, labels and overlays.

## Decisions
Use the [Qt widget accessibility interfaces](https://doc.qt.io/qt-6/accessible-qwidget.html) and [QAccessible events](https://doc.qt.io/qt-6/qaccessible.html) with the platform AT-SPI bridge. Leave window titles to Qt. Resolve control names at show time and refresh generated labels when tooltips change. Preserve explicit names and announce editor state on change. Keep the high contrast ramp independent of the stored base theme. Apply [WCAG 2.2](https://www.w3.org/TR/WCAG22/) 1.4.1, 1.4.3, 1.4.11 and 2.3.3 as design targets. Use patterned overlays and suppress decorative motion. Render dedicated SVGs using a dark foreground, distinct shading, intentional cutouts and adjusted signal colours. Cache by source digest and render options.

Tab navigation takes precedence over the panel visibility shortcut when enabled, when high contrast is on or when an accessibility client is active. Toolbox colours, swatches, the Navigator thumbnail and the interactive histogram accept Tab focus so pointer clicks preserve canvas shortcuts. Curve arrow keys follow screen coordinates in both axis modes. A black and yellow focus outline covers painted controls as well as native widgets.

The artwork check composites each SVG onto real theme surfaces and requires 3:1 contrast for at least 20% of the alpha-weighted painted area and a minimum of four pixels at 32 px. Internal detail, anti-aliasing and the perceived weight of each stroke require visual review using the inventory in surfaces.md.

Light icons retain the Sol geometry. At native tool and panel sizes, use opaque ink for contours and pale paper for selected interior faces. Keep semantic gradients, accent colours and transparent openings. Check the original [CS6 workspace study](https://www.photoshopessentials.com/basics/interface-cs6/) and [middle light interface](https://www.photoshopforphotographers.com/pscs6/downloads/Photoshop-interface.pdf) for visual weight only. No reference artwork enters the build.

## Risks
Offscreen tests cannot exercise a desktop AT-SPI bus or verify human perception of every small glyph. Inspect both on a Linux desktop. Custom artwork roots may lack variants and need legacy rendering.
