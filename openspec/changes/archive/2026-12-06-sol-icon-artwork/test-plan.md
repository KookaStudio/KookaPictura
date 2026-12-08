# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `sol_icon_mapping` | Compare the app resource and map inventories, exercise the SVG asset checks, and compare synchronized site copies. | Every replaced ID resolves to a valid SVG. Its provenance identifies the study glyph. Its existing site copy matches. | `check-icon-provenance::self_check`, `tst_icon_assets::allBundledSvgIconsRender` |
| `sol_icon_meaning` | Review the new artwork in its control family at 16, 20, and 24 px on both backgrounds. | Each replacement retains the intended function, direction, or state and remains legible beside similar controls. | manual: judging functional fit and legibility requires visual review |
| `sol_link_marks` | Compare the Discord and GitHub previews with the old app column and inspect their map entries. | Both retain their respective brand silhouettes and Simple Icons attribution. | manual: review of the recognizable branding |
| `light_icon_resolves` | Load the Light tile icon and the theme sun. | Each renders visibly and the glyphs differ. | `tst_icon_assets::lightIconResolves` |
| `ds_input_family_surface` | Exercise both theme families and the widget state rules. | Every input uses the shared surfaces. | `tst_design_system::inputFamilySharesSurfaceAndFont` |
| `ds_input_family_font` | Inspect the font rule on each input family member. | Their text sizes agree. | `tst_design_system::inputFamilySharesSurfaceAndFont` |
| `ds_input_family_height` | Compare the input-family control heights. | Their heights agree within platform rounding. | `tst_design_system::inputsShareOneHeight` |
| `ds_input_family_select` | Compare dropdown and workspace switcher styling. | They share the input surface and arrow. | `tst_design_system::inputChevronsFollowTheme` |
| `ds_input_family_chevron` | Render the desktop Down SVG and fixed-color arrows at the same size, then render Up. | The Down masks agree and Up is visibly distinct. | `tst_design_system::inputChevronsFollowTheme` |
| `sol_shape_filter` | Add a shape and an adjustment and click the Shape kind filter. | The shape remains and the adjustment is hidden. | `tst_panels_parity::shapeKindFilter` |
| `lia_license` | Inspect the shipped notices and exercise the original and upstream attribution fixtures. | The original artwork carries the project MIT license and the old comparison retains the previous outline set's terms. | `check-icon-provenance::self_check` |
| `lia_mapped` | Compare map IDs with render SVGs and public Qt resource aliases. | Every app ID has one recorded source and public resource URL. | `check-icon-provenance::self_check` |
| `lia_guard` | Exercise incomplete inventory fixtures. | Missing and orphaned IDs are reported. | `check-icon-provenance::self_check` |
| `bis_sync_stock` | Generate stock derivatives in a synthetic pinned-source fixture. | Repeated generation yields identical stock bytes. | `former-stock-art-generator::self_check` |
| `bis_site_copies` | Inspect stock and stale website copy fixtures. | Site copies are required to match the desktop SVGs. | `check-icon-provenance::self_check` |
| `bis_review_sheet` | Open the app comparison offline and switch theme and size. | The current and archived previews appear at all sizes with applicable provenance. | manual: browser preview legibility needs visual review |
| `bis_cs6_sheet` | Open the ignored Photoshop comparison with local source PNGs available. | The relevant source PNGs render next to their app glyphs. | manual: image sources are local to the reviewer |
| `bis_cs6_local` | Inspect the public and local comparison outputs. | Only the ignored sheet contains local PNG links. | `icon-comparison::self_check` |
| `sol_catalog_sources` | Inspect catalog fixture files and validate cursor exclusion and mapped glyph references. | Every binding references a present catalog glyph and cursor names are rejected. | `check-icon-provenance::self_check` |
| `sol_catalog_mapping` | Generate a resource manifest for two app IDs sharing a glyph and a normalized asset. | Both original public SVG paths resolve to the intended render source. | `former-stock-art-generator::self_check`, `check-icon-provenance::self_check` |
| `sol_catalog_comparison` | Open the offline catalog and switch between mapped and available glyphs. | Both groups show their artwork and any app IDs. | manual: browse catalog previews and labels |
| `plg_layers_resolve` | Request all Layers panel glyphs. | The glyphs render from their existing resource paths. | `tst_icon_assets::panelGlyphsResolve` |
| `plg_path_resolve` | Request all Paths panel glyphs. | The glyphs render from their existing resource paths. | `tst_icon_assets::pathGlyphsResolve` |
| `plg_panel_menu_resolve` | Request the corner menu glyph and compare its map entry. | The glyph renders and has a registered app mapping. | `tst_icon_assets::allBundledSvgIconsRender`, `check-icon-provenance::self_check` |
| `plg_unknown_null` | Request a missing icon ID. | The request returns a null icon. | `tst_icon_assets::unknownIdIsNull` |
| `character_styles_icon` | Request the Character Styles glyph and inspect the app map. | It renders and has a valid provenance entry. | `tst_icon_assets::characterStylesGlyphResolves` |
| `sol_tool_canvas_fit` | Render each bundled tool SVG at eight samples per canvas unit and inspect its alpha bounds. | The SVG matches the 24×20 toolbar box, the artwork approaches one dimension of the 23×19 fit area, and the margins are centered and clear. | `tst_icon_assets::toolArtworkUsesCanvas`, `check-icon-provenance::self_check` |
| Every implemented command has an icon | Compare public Qt IDs, map bindings, and disk resources. | The existing command SVG URLs remain registered and render. | `check-icon-provenance::self_check`, `tst_icon_assets::allBundledSvgIconsRender` |
| Every tool has an icon | Enumerate and render the bundled tool SVGs. | Each existing tool ID has a visible SVG. | `check-icon-provenance::self_check`, `tst_icon_assets::toolArtworkUsesCanvas` |
| Every icon uses the bundled SVG artwork contract | Check tool and panel viewBoxes and exercise the tint and stroke fixtures. | The role-specific viewBoxes pass and invalid dimensions or SVG attributes are rejected. | `check-icon-provenance::self_check` |
| `bis_custom_gaps` | Inspect purpose-drawn glyphs at 16 and 20 px alongside their control families. | Each glyph is legible and visually distinct from different functions. | manual: semantic fit and legibility require visual review |
| `sol_tool_variants` | Compare the Qt renderings of Stamp and Pen with their corresponding variants at 24×20. | The base drawing remains intact and the Anchor Point signs appear to the left of the shifted nibs. | `tst_icon_assets::toolVariantsKeepBaseArtwork` |
| `sol_fixed_icon_accents` | Render Path Selection, Direct Selection, and Tab Close through Qt in both theme families. | The black interior, theme outline, theme arrow, and red tab cross are visible. | `tst_icon_assets::fixedAccentIconsRender`, `check-icon-provenance::self_check` |
| `sol_polished_glyphs` | Inspect Content-Aware Move, brush lock, both close glyphs, panel menu, and Paragraph icons at actual sizes. | The requested visual details remain legible on light and dark surfaces. | manual: assessing the joins and apparent glyph balance requires visual review |
