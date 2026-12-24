## Decisions

- **One importer in `pictura-render`.** The document builder needs the shape-layer and fill encoders there, so parsing and building share `svg_import/` with no intermediate tree in the codec.
- **`usvg` resolves, Pictura maps.** Every path arrives with absolute segments and an absolute transform. Outlines are written in document pixels with their SVG fill rule.
- **Paint opacity is layer Fill, group opacity is layer Opacity.** This is the inverse of the exporter.
- **Strokes.** The Stroke layer effect grows the matte with a square kernel, so it equals an SVG stroke only on a closed, axis-aligned, mitred outline with an even whole-pixel width. That case becomes an editable Stroke effect. Every other solid or gradient stroke is expanded to its outline and becomes a shape layer of its own, which keeps joins, caps, and dashes exact.
- **Gradients.** The gradient fill is centred on the layer rectangle, which for a shape layer is the canvas. An off-centre linear gradient is refitted to the canvas and its stops moved to match. A radial gradient is kept only when it is circular and centred on the canvas. Transparent stops, repeat or reflect spread, a focal point, and linearRGB interpolation have no counterpart, so the element is rasterized.
- **Groups.** An unnamed group holding one layer folds into it, because `usvg` also wraps a single faded or transformed element in such a group. A group with one simple clip path gets a vector mask; masks, filters, and compound clips rasterize the group.
- **Untitled result.** Like PDF and EPS import, the document has no path. The SVG is still the recent entry.
- **Limits.** 256 MiB of text, 1,000,000 nodes, 256 levels of nesting, 32 levels of layer groups (deeper groups are rasterized), 8,000 layers, and the shared image budget for the canvas, all fallback rasters together, and each embedded image.

## Risks

- Text needs the fonts installed on the system. Text with no usable font is reported.
- Shape antialiasing comes from Pictura's compositor, so edge pixels can differ slightly from a browser.
- Place keeps its present SVG route; the documentation leaves SVG Smart Objects open.
