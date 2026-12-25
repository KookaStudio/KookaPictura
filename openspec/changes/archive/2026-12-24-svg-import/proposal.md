## Why

SVG export ships, but opening an SVG goes through Qt's image reader and gives one flat raster. `P-FMT-12` records the missing direction (#1511).

## What Changes

- Route SVG files from File > Open, drops, the command line, and Open As to a dedicated importer on the open worker.
- Import paths and basic shapes as editable shape layers and `<g>` elements as layer groups. Rasterize an element the shape model cannot hold, alone, at document resolution.
- Open the result as an untitled document, so Save never overwrites the SVG with a different structure.
- Skip unsupported constructs and list them in one warning. Never read a linked file or URL.
- Leave SVG export unchanged.

## Capabilities

### New Capabilities

- `interop/svg-import` covers recognition, the imported representation, the fallback, warnings, and limits.

### Modified Capabilities

- `interop/open-as` gains the SVG format and filter.

## Impact

`pictura-render` gains `resvg` (with `usvg`, `tiny-skia`, and `fontdb`), pure Rust under Apache-2.0 OR MIT. It resolves CSS, `use`, units, transforms, and text, and renders the raster fallback; none of the present crates parses or renders SVG outside Qt.
