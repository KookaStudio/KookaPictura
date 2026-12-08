# Tasks

Checked implementation items have their code and coverage in place. A release-style Linux build and staging completed. Startup measurements, the final retirement audit, and the integration checks remain open.

## 1. Capture the compatibility baseline

- [x] 1.1 Record the existing desktop SVG and PNG IDs, render files, shared bindings, all 104 cursor IDs and hotspots from the branch base, stylesheet assets, website references, and retained license owners. Expand `tst_icon_assets::cursorBindingsCoverLegacyIds` to check the frozen set, and check all 272 glyphs in `cursorLibraryIsBundled`.
- [x] 1.2 Add `tst_icon_assets::existingIconIdsAndPngsResolve`, `completeInstalledIconCatalog`, and `catalogAliasesKeepTheirLogicalIds`. Use the baseline to check all existing IDs, packaged glyph metadata, and shared render bindings.
- [x] 1.3 Add the `tst_visual_asset_cache` cases from the test plan for staged launches, restart after a file replacement, cold and warm cache use, one-file and one-binding invalidation, render variants, equal-color tint behavior, unusable cache recovery, and concurrent publication. Register the suite with Qt Test.
- [x] 1.4 Add fixture tests for missing files and records, and add named checks for the real source tree, tracked review pages, and staged package. Add a deterministic generation check that runs the retained artwork generator on declared project inputs.

## 2. Make the icon JSON authoritative

- [x] 2.1 Give each named Sol and supplemental icon a stable ID, description, tags, and provenance. Add explicit bindings for the existing app and stylesheet SVG IDs, including shared and toolbar-specific render files. Verify inventory agreement with the provenance guard and `completeInstalledIconCatalog`.
- [x] 2.2 Move both `icon()` overloads to JSON lookup. Keep the existing tint modes, fixed fills, brand marks, and PNG fallback. Update the catalog tools and use `existingIconIdsAndPngsResolve`, `catalogAliasesKeepTheirLogicalIds`, and the existing Layers and Paths render tests for the file-based bindings.

## 3. Package and load the external artwork

- [x] 3.1 Stage the complete icon and cursor libraries and both maps for build-tree launches and installed packages. Wire the Linux/AppImage layout, Windows portable and NSIS staging, and macOS bundle layout. Use the staged-root Qt case and existing package smoke checks from a different working directory.
- [x] 3.2 Move the cursor map and glyph resolver and the desktop stylesheet SVG consumers to the external app data root. Remove their Qt SVG registrations. Cover valid and missing files, unchanged cursor IDs and hotspots, and light and dark stylesheet glyphs through the existing cursor and design-system suites.
- [x] 3.3 Update asset layout and developer guidance for replacing an SVG or binding between launches. Exercise the file replacement case using the same executable twice.

## 4. Persist cached artwork

- [x] 4.1 Add persistent image cache lookup and atomic publication shared by both render paths. Use content and render parameters to identify results. Cover cold and warm launches and output equivalence for size, DPR, explicit and implicit tint, cursor angle, and hotspot. Check same-key publication with overlapping processes, interrupt one before publication, and verify subsequent warm reuse.
- [x] 4.2 Cover targeted cache invalidation for one changed SVG and one changed binding. Check corrupt, obsolete, and unavailable cache paths against uncached rendering. Retain the in-process cursor cache for repeated pointer updates.
- [ ] 4.3 Document the cache location and startup behavior. Measure cold and warm startup artwork work on the same package and record render counts after one SVG edit. Keep broader performance claims tied to those results.

## 5. Retire the previous icon packs

- [ ] 5.1 Audit app icons, UI chrome, cursors, website copies, and comparisons against the retirement inventory from #1737. Replace any remaining derived artwork while retaining its logical ID. Verify all IDs resolve and check applicable attribution with the inventory and provenance guard.
- [x] 5.2 Remove retired SVG payloads, source pins, historical maps, and stock generator code. Keep project asset generation and check its determinism. Regenerate the current icon review under its neutral name and the full catalog, and retain the independent local reference workflows. Review the offline controls and brand marks.
- [x] 5.3 Remove obsolete licenses and notice entries, regenerate the legal notices, and update the provenance guard. Update tracked docs, changelog text, archived OpenSpec paths and references, scripts, and tests that name the retired packs. Audit paths and contents against the pre-removal inventory and check source, website, and release payloads.
- [x] 5.4 Archive the provenance requirement replacement and verify that the retained license, mapping, guard, and website scenarios carry forward.

## 6. Integration review

- [ ] 6.1 Run the icon, cursor, cache, and stylesheet tests on the final tree. Run the provenance check on the actual checkout and against each staged package root through its package smoke check. Run the retained artwork generator's deterministic output check. Review the manual rows in the test plan, include them in the PR, and archive the completed change with its spec updates.
