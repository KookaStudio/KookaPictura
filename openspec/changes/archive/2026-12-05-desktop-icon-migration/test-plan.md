# Test plan

The scenario titles below match the OpenSpec deltas. Existing title text is
preserved where OpenSpec uses it to detect scenario removal. Planned automated
checks are listed in the first two task groups.

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| Every implemented command has an icon | Compare pre-migration command icon resource IDs with the current SVG inventory and render each bundled SVG. | The original command icon IDs still resolve and render. | `check-icon-provenance::self_check`, `tst_icon_assets::allBundledSvgIconsRender` |
| Every tool has an icon | Compare the existing tool icon IDs with the SVG inventory and render them. | The tool IDs resolve at 16 px. | `check-icon-provenance::self_check`, `tst_icon_assets::allBundledSvgIconsRender` |
| Every icon is the previous outline set or outline-style | Validate stock and custom SVG fixtures and run the guard on the migrated set. | Valid normalized drawings pass. Root dimensions, baked foreground color, unsupported elements and invalid stroke styling are reported. | `check-icon-provenance::self_check` |
| `bis_custom_gaps` | Inspect glyphs without faithful stock matches in both sheets, inspecting neighboring tools, states, and the five #819 Adjustments glyphs. | Each fallback communicates its function at 16 and 20 px and its origin is recorded. | manual: semantic fit and legibility need visual judgment |
| A known id resolves | Enumerate the Qt SVG resources and sample the alpha of the pixmap at 16 px. | Each icon has visible pixels. | `tst_icon_assets::allBundledSvgIconsRender` |
| An explicit colour is honoured | Render an SVG with an explicit red tint and sample its strongest pixel. | The pixel uses the requested red. | `tst_icon_assets::explicitColour` |
| An unknown id is null | Request a never-registered icon ID. | The resulting icon is null. | `tst_icon_assets::unknownIdIsNull` |
| `bis_resource_paths` | Regenerate a fixture manifest containing the SVG and both PNG forms, and compare the real manifest to the merge base. | Each existing icon URL occurs once and non-icon entries are retained. | `former-stock-art-generator::self_check` |
| HiDPI request | Request filled and stroked samples at 16 logical px and 2× DPR. | The 32 px images contain visible pixels and have DPR 2. | `tst_icon_assets::hidpiRenders` |
| `plg_layers_resolve` | Request the four Layers glyphs at 16 px. | Each returns an icon with visible pixels. | `tst_icon_assets::panelGlyphsResolve`, `tst_icon_assets::allBundledSvgIconsRender` |
| `plg_path_resolve` | Request the seven Paths glyphs at 16 px. | Each returns an icon with visible pixels. | `tst_icon_assets::pathGlyphsResolve`, `tst_icon_assets::allBundledSvgIconsRender` |
| `plg_panel_menu_resolve` | Request `panel.menu` and check its map and Qt resource entries. | A visible glyph is registered in both. | `tst_icon_assets::allBundledSvgIconsRender`, `check-icon-provenance::self_check` |
| `plg_unknown_null` | Request an unknown panel icon. | It resolves to a null icon. | `tst_icon_assets::unknownIdIsNull` |
| `lia_foreground` | Sample an opaque area of an icon in the dark family. | Its color is white at about 80% alpha. | `tst_icon_assets::defaultTintIsWhite` |
| `lia_disabled` | Render representative fill and stroke glyphs in both modes and sample opaque areas. | The disabled pixels use the disabled palette color and differ from normal. | `tst_icon_assets::disabledTintStaysDimmed`, `tst_icon_assets::disabledDiffers` |
| `lia_light_family` | Sample the icon in the light family. | The pixel uses the dark icon token. | `tst_icon_assets::lightFamilyTintIsDark` |
| `lia_theme_change` | Hold an icon across a brightness change and check palette generation before rendering again. | The palette advances and the icon renders with the current icon token. | `tst_icon_assets::themeChangeRerenders` |
| `bis_theme_family` | Render the same QIcon before and after changing theme family. | The same object renders the newly active tint. | `tst_icon_assets::themeChangeRerenders` |
| `lia_license` | Check tree, legacy database, and static-site notice files, and exercise a fixture with missing attribution. | upstream's MIT text is distributed, the retained the previous outline set assets remain attributed, and missing attribution is detected. | `check-icon-provenance::self_check` |
| `lia_mapped` | Check matching inventory and malformed records, including missing upstream slugs. | The valid inventory passes and invalid forms fail. | `check-icon-provenance::self_check` |
| `lia_guard` | Test orphaned SVG files, duplicate map IDs, and missing or orphaned Qt entries. | The guard fails and identifies each affected ID. | `check-icon-provenance::self_check` |
| `bis_sync_stock` | Normalize representative upstream SVG fixtures twice and invoke check mode with deliberate output drift. | Outputs are identical, fills and transforms are correct, and drift is detected. | `former-stock-art-generator::self_check` |
| `bis_site_copies` | Validate the icon references in the static site against their files and the synchronized desktop copies, including a stale-copy fixture. | Each reference resolves to the current desktop art and drift fails the check. | `check-icon-provenance::self_check` |
| Adjustments panel item glyphs resolve | Render each Adjustments item icon at 16 px. | Every item has visible pixels. | `tst_icon_assets::adjustmentsGlyphsResolve`, `tst_icon_assets::allBundledSvgIconsRender` |
| Panel item glyphs are mapped | Compare the `adjustments.*` files, map entries, and resources. | The sets agree. | `check-icon-provenance::self_check` |
| `bis_review_sheet` | Open the tracked HTML offline. Filter stock, adapted and original IDs and switch backgrounds at each displayed size. | All rows show the preserved legacy art, migrated art, and applicable upstream references with attribution at 16, 20, and 24 px. | manual: rendered browser previews and legibility need visual review |
| `bis_cs6_sheet` | Open the ignored HTML with access to the supplied PNG directory and inspect theme variants, missing matches, and uncertain matches. | The file shows likely and uncertain candidates at native size and labels uncertain and unmatched rows. | manual: CS6 PNGs and semantic mappings are local to the reviewer |
| `bis_cs6_local` | Exercise both generator paths with a synthetic local reference and inspect the tracked output and ignored destination. | Public HTML has no local references or embedded reference bytes. The local HTML points to input files by URL. | `icon-comparison::self_check` |
| `light_icon_resolves` | Compare the rendered Light tile and the theme sun and verify their provenance entries. | Both use the same visible upstream sun glyph. | `tst_icon_assets::lightIconResolves`, `check-icon-provenance::self_check` |
| `character_styles_icon` | Render the Character Styles panel glyph and check its map entry. | It resolves and is attributed. | `tst_icon_assets::characterStylesGlyphResolves`, `check-icon-provenance::self_check` |
| `fg_thumbnails_toggle` | Click the thumbnail toggle twice and compare the icons to the expected resource IDs. | The pane closes and reopens with the corresponding distinct glyphs. | `tst_filter_gallery::thumbnailToggleUsesPaneIcons` |
| `uth_chevron_icons` | Show the four directional keycaps and compare their bundled assets, orientations, and tint. | Each direction uses the corresponding tinted chevron. | `tst_tool_hint_bar::directionButtonsUseBundledChevrons` |
| `ltf_move_align_canvas` | Use Align To Canvas and trigger an alignment. | The layer aligns to the canvas edge. | `tst_options_bars_parity::moveControlsAndAlignToCanvas` |
| `ltf_move_controls` | Inspect the Move options bar and its three-dots menu. | The expected controls are present, including the bundled ellipsis icon and enablement rule. | `tst_options_bars_parity::moveControlsAndAlignToCanvas` |
| `ltf_move_auto_select` | Press on two covering layers in Layer mode with Auto-Select enabled. | The topmost covering layer is selected. | `tst_options_bars_parity::moveAutoSelectPicksTheTopmostLayer` |
| `ltf_move_auto_select_group` | Turn on Auto-Select in Group mode and press on a nested layer's visible content. | The top-level group is selected. | `tst_options_bars_parity::moveAutoSelectPicksTheAncestorGroup` |
| `ltf_crop_icons` | Inspect each Crop icon button and compare its icon to the corresponding bundled SVG. | Each renders its intended glyph and the existing Straighten label is present. | `tst_crop_options::cropButtonsUseBundledIcons` |
| `ltf_crop_mode` | Drag a crop box in each mode. | Classic moves the box and Modern repositions the content. | `tst_crop_cursor::classicMovesBoxModernMovesContent` |
| `ltf_crop_mode_init` | Enter Crop in each mode. | The centered preview box and handles are present. | `tst_crop_preview::bothModesStartInPreview`, `tst_crop_preview::previewShowsItsHandles` |
| `ltf_crop_ratio_menu` | Switch from Ratio and a preset to resolution mode. | The fields show ratios or pixel values with a resolution unit as applicable. | `tst_crop_options::ratioFieldsShowRatioValues`, `tst_crop_options::resolutionModeShowsPixels` |
| `ltf_crop_persist` | Set the Crop options and restart with the same profile. | The mode, grid, ratio, and delete toggle are restored. | `tst_crop_options::cropOptionsPersist` |
| `ltf_crop_preset` | Pick a preset and resize the box. | The box keeps the selected ratio. | `tst_crop_options::ratioPresetLocksTheBox` |
| `ltf_crop_preset_crud` | Add and remove a user preset with the options bar menu. | The preset appears and then disappears. | `tst_crop_options::ratioDefaultsAndUserPresets` |
| `ltf_crop_ratio_default` | Activate Crop with clean options. | The first and selected entry is the unconstrained Ratio. | `tst_crop_options::ratioDefaultsAndUserPresets` |
| `ltf_crop_separators` | Inspect the Crop options bar's layouts and dividers. | The existing visual control groups are separated. | `tst_crop_options::cropButtonsUseBundledIcons` |
| `ltf_crop_content_aware` | Open the Crop options bar. | There is no Content-Aware checkbox. | `tst_crop_options::noContentAwareCheckbox` |
| `ltf_crop_fields` | Commit new W and H ratio values. | The box follows the entered ratio. | `tst_crop_options::ratioFieldsAcceptDecimals` |
| `ltf_crop_straighten` | Arm Straighten, drag a line and release. | Its inclination sets the crop angle and Straighten disarms. | `tst_crop_options::straightenToggleArmsLineMode`, `tst_crop_straighten::referenceLineLevelsWithoutEmptyCorners` |
| `ds_input_family_surface` | Inspect state rules for each input control and the editable combo's inner editor. | The controls share surface-state tokens and the inner editor adds no frame. | `tst_design_system::inputFamilySharesSurfaceAndFont` |
| `ds_input_family_font` | Compare generated input-family font styles with the application font. | All members use the same one-pixel-smaller text size. | `tst_design_system::inputFamilySharesSurfaceAndFont` |
| `ds_input_family_height` | Compare the rendered heights of the line edit, combo, and spin box. | Inputs render at the shared height within platform rounding. | `tst_design_system::inputsShareOneHeight` |
| `ds_input_family_select` | Inspect the combo and workspace switcher in each theme family. | They share the input surface and flat dropdown styling and use the same family chevron resource. | `tst_design_system::inputChevronsFollowTheme` |
| `ds_input_family_chevron` | Compare dark, light, and disabled QSS images with the runtime geometry and inspect up and down spin arrows. | The variants share the migrated shape with the expected color and orientation. | `tst_design_system::inputChevronsFollowTheme` |
| `m43_corner` | Narrow a panel column to its minimum width. | The corner button is fully inside its row. | `tst_command_tree::panelCornerSurvivesElision` |
| `m43_corner` | Use a long tab title at the minimum width. | The title elides and the corner button stays visible. | `tst_command_tree::panelCornerSurvivesElision` |
| `pc_corner_menu_glyph` | Compare the panel corner button with the bundled `panel.menu` icon and inspect its row placement. | It renders the menu icon centered with a right margin. | `tst_command_tree::panelGroupChrome` |
| `pc_flyout_close_placement` | Open a flyout and inspect the corner's buttons. | The right-facing close glyph is immediately left of the widget menu. | `tst_floating_workspaces::flyoutCloseButtonPlacement` |
| `pc_flyout_close_action` | Activate the flyout close control. | The flyout closes and the group returns to its column. | `tst_floating_workspaces::flyoutCloseButtonHidesFlyout` |
| `pc_flyout_close_visibility` | Check the same panel group's docked, floating, and flyout states. | The close control appears in the flyout only. | `tst_floating_workspaces::flyoutCloseButtonOnlyInFlyout` |
