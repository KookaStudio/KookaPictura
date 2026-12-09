# Proposal

## Why

The icon replacement and cursor migration are complete, so the retired icon packs named in #1737 can be removed. A complete icon map and file-based artwork libraries let the app pick up SVG changes on restart, and a persistent cache can avoid rendering the same artwork on each launch.

## What Changes

- Make the desktop icon JSON authoritative for app bindings and for the complete icon catalog. Record stable glyph IDs, descriptions, tags, provenance, and explicit rendering assets. Package every glyph, including those available for future bindings.
- Ship the icon and cursor maps and SVG files as app data outside the executable. Load them in installed, portable, and build-tree launches. Preserve logical IDs, icon appearance, and cursor geometry, motion, and hotspots.
- Populate a per-user cache for startup artwork on first use and render other variants on demand. Reuse unchanged entries after restart, and refresh affected variants when an SVG or its effective binding changes.
- Replace remaining artwork from either retired pack. Remove their SVG archives, historical maps, source pins, generator paths, obsolete notices, and mentions from the tracked tree and release packages. Regenerate the tracked icon review pages from the current assets and keep Photoshop reference images in local fixtures.
- **BREAKING** for direct Qt SVG resource URLs. Migrate the desktop consumers to file-based lookup and retain the icon and cursor lookup APIs and logical IDs. Continue packaging the application and panel PNG resources.

## Capabilities

### New Capabilities

- `ui/visual-asset-cache` covers the external artwork data layout and the persistent cache shared by the icon and cursor renderers.

### Modified Capabilities

- `ui/icon-assets` covers the complete metadata catalog, JSON bindings, external icon resolution, and current artwork provenance and review.
- `ui/svg-cursors` covers loading the complete cursor library and its map from external app data with the existing cursor contract.

## Impact

Issue [#1737](https://github.com/KookaStudio/KookaPictura/issues/1737) affects the Qt icon and cursor loaders, desktop stylesheets, the application asset layout, CMake and release staging, provenance and license generation, and offline review tools. The static website keeps its existing icon URLs and applicable licenses.
