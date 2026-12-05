# Tasks

## 1. Tooling checks

- [x] 1.1 Add `check-icon-provenance::self_check` for SVG constraints, map and
  resource coverage, Bootstrap attribution, and website copy drift. Exercise
  valid and deliberately invalid fixtures with the checker's CLI.
- [x] 1.2 Add `sync-bootstrap-icons::self_check` for deterministic stock
  normalization, drift reporting, fixed-color chevron variants, manifest
  preservation, plus `icon-comparison::self_check` for separate public and
  local HTML output. Use synthetic inputs for the private reference path.

## 2. Qt checks

- [x] 2.1 Add `tst_icon_assets::allBundledSvgIconsRender` and extend
  `hidpiRenders`, `disabledTintStaysDimmed`, `disabledDiffers`, and
  `themeChangeRerenders` to cover the resource inventory, filled and stroked
  samples, and the same icon across light and dark themes. Retain the Light
  glyph's comparison with `theme.sun`.
- [x] 2.2 Add `tst_filter_gallery::thumbnailToggleUsesPaneIcons` and rename
  and strengthen the existing footer test as
  `tst_tool_hint_bar::directionButtonsUseBundledChevrons`. Compare the
  displayed glyphs with their resource IDs, including the direction and tint
  of the footer chevrons.
- [x] 2.3 Add `tst_design_system::inputFamilySharesSurfaceAndFont` and
  `inputChevronsFollowTheme` for the shared input styling and the retained
  QSS geometry, colors, and icon orientations.
- [x] 2.4 Add `tst_crop_options::cropButtonsUseBundledIcons` and
  `ratioDefaultsAndUserPresets`, and
  `tst_options_bars_parity::moveAutoSelectPicksTheAncestorGroup`. Use the
  existing options bar fixtures. Extend `ratioFieldsAcceptDecimals` to
  assert box geometry after both fields are committed and `cropOptionsPersist`
  to verify the preferences reload. Compare the Move menu icon to the
  bundled ellipsis in `moveControlsAndAlignToCanvas`.
- [x] 2.5 Add `tst_command_tree::panelCornerSurvivesElision` and extend
  `panelGroupChrome` and `tst_floating_workspaces::flyoutCloseButtonPlacement`
  to verify unchanged placement and the bundled menu and close icon IDs.

## 3. Desktop icon set and provenance

- [x] 3.1 Record Bootstrap Icons v1.13.2 and its commit in
  `assets/icons/bootstrap-map.json`. Add the upstream MIT text, implement
  `scripts/sync-bootstrap-icons.py`, and generate assets from the pinned release.
- [x] 3.2 Classify the existing SVG IDs by function. Import faithful stock
  paths for file, edit, layers, panels, tools, and other namespaces. Record
  the source slug per ID and preserve paired meanings.
- [x] 3.3 Draw original or adapted glyphs for every uncovered ID, including
  the #819 Adjustments glyphs. Record the upstream source of each adaptation.
- [x] 3.4 Regenerate the icon portion of `assets/pictura.qrc` and implement
  the Bootstrap checks in `scripts/check-icon-provenance.py`, preserving the
  manifest paths and non-icon entries.
- [x] 3.5 Update `assets/PROVENANCE.md`, `NOTICE.md`,
  `docs/dev/icon-provenance.md`, and the third-party license generator.
  Regenerate the icon section of `THIRD-PARTY-LICENSES` with the full upstream
  MIT text.

## 4. Website and Qt stylesheet assets

- [x] 4.1 Synchronize all 27 `site/icons/` files from the migrated desktop
  SVGs, retain the website's relative URLs, and include Bootstrap's notice
  in the published site tree.
- [x] 4.2 Rebuild the three `assets/ui/select-chevron*.svg` variants using
  the migrated chevron path and their existing explicit colors and dimensions.

## 5. Comparison sheets and legacy artwork

- [x] 5.1 Replace the tracked `lucide-icon-comparison.html` with
  `bootstrap-icon-comparison.html`. Save all previous SVGs in the legacy
  database and generate one row per SVG ID with previous and migrated art,
  provenance, and applicable upstream art.
- [x] 5.2 Generate the second comparison at
  `reference-fixtures/photoshop-icon-comparison.html`, using
  `/mnt/work2/repos/ps-cs6-icon-study/pngf2` as a read-only reference input.
  Include filename mappings, the light and `_DK` variants, native PNG sizes,
  unmatched labels, and local file URLs in the ignored output only.
- [x] 5.3 Preserve the legacy map and license for the comparison snapshot.
  Remove the obsolete Lucide sync script and update live provenance references,
  including the licensing overview.

## 6. Integration and handoff

- Build, test execution, and verification are pending a separate user prompt.

- [ ] 6.1 Run the budgeted build once after edits are complete. Run the Qt
  suites listed in the test plan and the tooling self-checks. Check sync
  drift, inventory and provenance, unchanged PNG and non-icon references in
  the manifest, notices in distributed artwork, absence of Lucide geometry
  in the migrated resources, and parity of site copies. Run
  `python3 scripts/check-test-plan.py` and `openspec validate --all --strict`.
  Rebuild only if source changes require it.
- [ ] 6.2 Complete the three manual review rows at 16, 20, and 24 px.
  Review the tool families, layer and path states, crop overlays, and
  Adjustments glyphs, and resolve the #819 and Character Styles-era
  decisions per ID. Check the local CS6 matches, sizes, and theme variants.
  Include the manual rows in the PR
  checklist. Record scope and verification in `docs/dev/STATE.md`, review
  `ROADMAP.md` and `PARITY.md`, and update the affected rows when the #819
  artwork review changes recorded coverage.
- [ ] 6.3 Archive the completed change in the shipping PR. Refresh the
  main `ui/icon-assets` purpose and the three legacy scenario titles
  carried through the delta by OpenSpec's scenario-preservation check.
  Verify the live requirements describe shipped artwork and run
  `bash scripts/verify-fast.sh` on the tree with the change archived.
