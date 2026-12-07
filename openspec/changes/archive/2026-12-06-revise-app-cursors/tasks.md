# Tasks

## 1. Baseline and automated coverage

- [x] 1.1 Capture the 89 bundled cursor IDs and their legacy artwork for the compatibility cases and offline comparison. Record the full numbered Sol import inventory.
- [x] 1.2 Add `cursorLibraryIsBundled`, `cursorBindingsCoverLegacyIds`, `cursorBindingsRenderMappedGlyphs`, and `unavailableCursorBindingFallsBack` to `tst_icon_assets`. Cover the source inventory, resource and provenance agreement, mapped rendering, and unavailable artwork.
- [x] 1.3 Add `cursorStatesKeepExistingSelection`, `mappedCursorHotspotsMatch`, `cursorOffsetsTranslateArtwork`, `rotatedCursorOffsetKeepsHotspot`, and `workspaceCursorArrowsMatch` to `tst_icon_assets`. Use the existing crop-zone and Space-pan cases for specialized state coverage.

## 2. Library and bindings

- [x] 2.1 Import all 240 numbered Sol SVGs under their original names, register the glyphs and map in `assets/pictura.qrc`, and update `assets/PROVENANCE.md` and the artwork notice coverage. The import inventory and resource test cover both assigned and unassigned glyphs.
- [x] 2.2 Bind every captured ID in `assets/cursors/map.json`. Draw a project-owned supplemental library glyph where needed and document its provenance. Place each binding's action point at the current runtime hotspot through artwork placement or a measured offset. The compatibility inventory and hotspot cases cover the mapping.
- [x] 2.3 Update the cursor style and hotspot guidance in `openspec/changes/archive/2026-09-16-m38-icon-cursor-library/milestone-brief.md` to describe the Sol library, catalogue and caller hotspots, and the map's optional offset.

## 3. Cursor renderer and cutover

- [x] 3.1 Resolve logical cursor IDs through the bundled map in the existing Qt loader. Handle invalid or unavailable bindings through the existing null-pixmap result and preserve the callers' selection and caching behavior. The binding, fallback, and cursor state cases cover this path.
- [x] 3.2 Apply the artwork offset in logical pixels before rotation and preserve the existing `QCursor` hotspot and DPR handling. The offset and rotation cases cover 1×, 2×, and shared-glyph alignment.
- [x] 3.3 Retire the individual legacy SVG files and their Qt resource entries once every previous ID resolves. Confirm the full compatibility inventory is still covered by the bundled map.

## 4. Integration review

- [x] 4.1 Provide `scripts/cursor-comparison.py` to recreate the offline cursor comparison under the ignored fixtures area. Include every previous ID, both appearances, 1× and 2× DPR, light and dark backgrounds, and the click-point marker.
- [x] 4.2 Record the maintainer’s successful local build and tests, include the manual comparison checklist in the PR, and archive the change with its spec update.

## 5. Remaining app cursor states

- [x] 5.1 Add coverage for explicitly mapped standard cursor shapes and update existing cursor-state assertions to compare the mapped appearances.
- [x] 5.2 Bind the remaining app-selected shapes to the Sol library and route their callers through the cursor loader.
- [x] 5.3 Refresh the offline comparison with the current bindings and native hover previews for the converted states.

## 6. Cursor catalog and reviewed bindings

- [x] 6.1 Catalog every bundled glyph with a description and search tags in the cursor map. The library inventory case covers the catalog and resource entries.
- [x] 6.2 Apply the reviewed tool-to-glyph bindings and align the blade and sponge cursor tips. The hotspot cases and offline comparison cover their placement.
- [x] 6.3 Add the searchable glyph catalog to the offline comparison, including the glyphs that are available for future bindings.

## 7. Review fixes

- [x] 7.1 Align the Gradient and Color Sampler hotspots to their glyph targets. Cover the rendered dot and ring with `samplingActionMarksMatchHotspots`.
- [x] 7.2 Track the offline comparison generator and document how to recreate the sheet from the repository.

## 8. Artwork normalization

- [x] 8.1 Normalize artwork size and placement across the complete library, keeping shared family geometry and rotation clearance. Cover representative sizes and margins in `normalizedCursorArtworkKeepsMargins`.
- [x] 8.2 Align binding offsets and catalogue hotspots to the normalized action points. Refresh the offline comparison for manual review.
- [x] 8.3 Extend the cursor asset canvas, mapped pixmaps, and offline previews to 32×32 and cover the dimensions, artwork scale, and hotspot at 1× and 2×.
- [x] 8.4 Reduce unused canvas space while retaining the existing pointer geometry and action hotspots. Cover the compound artwork footprint.
