# Design

## Stored and shown sizes

The stored size and the `TySh` matrix stay as they are, so files, styles, actions and rendering do not change. Only the options bar and the Character panel convert: shown = stored × scale.

`pictura_render::type_glyph_scale` is the one definition of the scale: `|det| / |baseline axis|`, a glyph's height across its baseline. Rotation, stretching along the baseline and slanting leave it alone. With uneven scaling the height decides. Path type follows its path, so its scale is 1.

This is an approximation of CS6: neither `docs/` nor an oracle states which axis CS6 reports, and no parity is claimed.

## The Type session

`TypeOptions::size` holds the shown size and is clamped to 1–1296. The session therefore keeps the stored size itself and changes it only when the bar's value changes. A clamped or rounded bar value cannot alter an edit that leaves the size alone. When a Ctrl-scale gesture ends, the bar shows the new size.

With a layer selected, the bar re-reads its shown size when the document refreshes. Free Transform and undo often repaint only a region, which skips that refresh, so `ToolHandler::onRegionPresented` covers those presents. It reads the stored size and matrix without laying text out.

## Text that does not fit

`render_type` still returns `None` when nothing paints. `type_content`, which builds a layer, substitutes an empty buffer over the placement rect when `nothing_fits` confirms that text exists and no line is visible. Keeping the rect at the box lets a click reopen the layer. Blank text and missing faces are still refused, and Update All Text Layers still keeps an imported layer's stored pixels.
