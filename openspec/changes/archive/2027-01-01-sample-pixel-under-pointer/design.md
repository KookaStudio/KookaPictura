## Decision

`pixelAt()` in `tool_services.h` floors an image-space point. Pixel n covers [n, n + 1), as `InfoPanel::refresh` already assumes. Each sampling site calls it in place of `qRound` or `QPointF::toPoint`.

The Clone Stamp and Healing Brush source, their stroke anchor and the overlay destination change together. The offset is source minus anchor, so changing only one of them would shift clones by a pixel.

Samplers and notes share `MarkerToolHandler`. Only samplers use `pixelAt()`. A note reads no pixel, and its glyph is centered on the stored corner, so the nearest corner keeps it closest to the pointer. Count marks are the same.

A sampler stores its pixel's top-left corner. Drawing the crosshair there would put it up to a pixel from the click at high zoom, so the overlay adds half a pixel. The grab test uses the same middle.

## Out of scope

The Magic Wand seed, Move auto-select and the test for a press inside a selection also round. They select or hit-test and do not sample.
