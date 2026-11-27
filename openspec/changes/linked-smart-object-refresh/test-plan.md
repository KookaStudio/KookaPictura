# Test plan

The cases below describe planned regression coverage. Execution is pending.

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| linked_no_consent | Reopen a document with a supported link using a recording file-access seam, inspect its status notice, then dismiss inspection; open a non-local link | No direct link path is touched; the notice and cached preview remain; a non-local link disables inspection but retains Relink | `tst_smart_object_relink::reopenDoesNotInspectWithoutConsent`, `tst_smart_object_relink::inspectRequiresSupportedLocalPath` |
| linked_refresh | Modify a linked source on disk and reopen, authorize inspection, select the changed source, then undo and redo | All matching instances update in one history state and recover their prior layer pixels and metadata on undo | `tst_smart_object_relink::updatesSharedSourceOnReopen` |
| linked_missing | Inspect a missing link and try to update an incompatible source | Correct statuses, with the recorded link, saved preview, and history unchanged | `tst_smart_object_relink::keepsPreviewForFailedSource` |
| linked_consent_scope | Reopen after inspection and decline, reject refresh with an old generation or different recorded path, and refresh an incompatible source containing a nested link | Denied or stale consent performs zero source opens and the outer attempt accesses only its direct path | `tst_smart_object_relink::consentIsScopedAndNeverFollowsNestedLinks` |
| linked_revision_unknown | Inspect versions 2 and 3, then replace version 4 source bytes while preserving size and mtime | Status is Unknown and an explicit update takes effect | `tst_smart_object_relink::uncertainRevisionsCanBeUpdated` |
| linked_export_safety | Target the host, a symlink, a regular file, a hard link, and a missing parent, and inject a streaming error | Existing bytes survive, failed writes leave no temporary or incomplete destination, and failed conversion leaves history unchanged | `tst_smart_object_relink::exportNeverReplacesOrPublishesPartialFiles`, `pictura-app::new_export_cleans_up_failed_streams_and_protects_existing_destinations` |
| linked_eligibility | Try an external object, a sharing layer lacking a stored preview, an unmaterialized object, and duplicate record identity | Unsafe objects are refused and no partial export is published | `tst_smart_object_relink::rejectsUnsupportedConversion`, `tst_smart_object_actions::rowMenuOffersSmartObjectContents`, `pictura-codec::converted_external_record_roundtrips` |
| linked_convert | Convert a supported shared object whose embedded pixels differ from its saved proxy and undo | Source file contains original bytes, all instances preserve placement and rendered appearance, undo restores embedded state and file remains | `tst_smart_object_relink::convertsSharedSource` |
| linked_convert_failure | Cancel from an eligible embedded row's export picker | The source remains embedded and history stays unchanged | `tst_smart_object_relink::refusesFailedConversion` |
| linked_convert_roundtrip | Serialize PSD and PSB after replacing one supported source record and reopen without its asset; probe duplicate and absent embedded records | Version 4 stores the exact file URL, metadata and UUID without source payload; saved previews and unrelated payload survive; duplicate or absent records are refused | `pictura-codec::converted_external_record_roundtrips` |
| external_link_open | Open the generated external fixture with the asset absent and leave inspection unused | Stored preview and Relink remain available | `tst_smart_object_relink::opensWithStoredPreview` |
| external_link_row | Open the row menu for a supported imported link and invoke Relink | It targets the clicked record independently of the new flow | `tst_smart_object_relink::rowActionTargetsClickedSource` |
| Optional psd-tools pair | If the local psd-tools specimen pair is available, characterize its records and previews without redistribution | Provenance is unconfirmed; observations are optional local characterization only and never shipment evidence | manual: local pair and provenance are not established |
| Photoshop compatibility matrix | Use the locally Photoshop-authored specimens required by the document-version policy and record actual Photoshop reopen results | Expected appearance, editability, restrictions, and known failures by specimen, with exact builds and save options | manual: requires real Photoshop releases, locally authored files, and inspection in Photoshop |
| `m39_menus` | Open the panel menu | The wired commands are present and unimplemented ones are disabled with the tooltip | `tst_command_tree::menusPanel`, `tst_layers_panel_fixes::legacyMoveLayerShiftsAndRefuses` |
| `m39_menus` | Pick Red from the row color-label submenu | The layer's color label becomes Red | `tst_command_tree::menusPanel` |
| `m39_menus` | Pick Move Layer Up for a non-top row | The layer swaps in one undo step | `tst_layers_panel_fixes::legacyMoveLayerShiftsAndRefuses` |
| `m39_strip` | Show the Layers panel | Exactly seven strip buttons, no Move buttons | `tst_layers_panel_fixes::actionStripStaysFixedAndCentred` |
| `Pixel and smart-object rows offer export` | Open the row menu for a pixel and a smart-object row | Export As… and Quick Export, Quick Export first | `tst_layers_row_menu::pixelAndSmartRowsOfferExport` |
| `Group and adjustment rows offer export` | Open the row menu for a group and an adjustment row | Quick Export and Export As… | `tst_layers_row_menu::groupAndAdjustmentOfferExport` |
| `Type rows offer export` | Open the row menu for a type row | Quick Export and Export As… | `tst_layers_row_menu::typeRowsOfferExport` |
| `A shape row offers its shape commands` | Open the row menu for a shape row | Copy/Paste Shape Attributes and Rasterize Shape enabled | `tst_layers_panel::shapeRowActions` |
| `A shape row is not offered the adjustment edit` | Open the row menu for a shape row | No Edit Adjustment… row | `tst_layers_row_menu::shapeOmitsEditAdjustment` |
| `lpr_convert_row` | Pick Convert to Smart Object on a pixel row | The layer converts and the smart object is selected | `tst_smart_object_actions::rowMenuOffersSmartRows` |
| `An existing smart object disables Convert to Smart Object` | Open the row menu on a smart object | Convert to Smart Object is disabled | `tst_smart_object_actions::rowMenuOffersSmartRows` |
| `lpr_smart_rows` | Open the row menu on an embedded PSD/PSB Smart Object | Its six Smart Object commands are enabled | `tst_smart_object_actions::rowMenuOffersSmartRows`, `tst_smart_object_actions::rowMenuOffersSmartObjectContents` |
| lpr_smart_linked | Open the menu for an eligible embedded row | Convert targets the clicked row and Relink is disabled | `tst_smart_object_relink::conversionTargetsClickedRow` |
| `A plain pixel row omits the smart-object commands` | Open the row menu on a plain pixel row | No smart-object rows | `tst_layers_row_menu::plainPixelOmitsSmartRows` |
| `A pixel row offers its full command set` | Open the row menu on a pixel row | Common, export, mask, style, clipping, smart-object, rasterize rows | `tst_layers_row_menu::pixelRowFullSet` |
| `lmk_rowmenu` | Pick Add Layer Mask > Reveal All, then Delete Layer Mask | A mask is added then removed, one state each | `tst_layers_mask_commands::addMaskSubmenu` |
| `lpr_add_mask_submenu` | Pick Reveal All, then Reveal Selection with a selection | Both masks added, one state each; Reveal Selection disabled without a selection | `tst_layers_mask_commands::addMaskSubmenu` |
| `lpr_add_vector_mask_submenu` | Pick Reveal All in the Add Vector Mask submenu | A reveal-all vector mask is added | `tst_layers_mask_commands::addVectorMaskSubmenu` |
| `lmk_rowmenu_enable` | Pick Enable/Disable Layer Mask on a masked row | The disabled bit flips in one state | `tst_layers_mask_commands::maskMenuActions` |
| A group row omits content commands | Open the row menu on a group | Ungroup, mask, and export rows present | `tst_layers_row_menu::groupRows` |
| `A type row offers rasterize` | Open the row menu on a type row | Rasterize Type present | `tst_layers_row_menu::rasterizeRows` |
| `An unimplemented applicable command is disabled, not absent` | Open the row menu for a kind with an unimplemented applicable row | The row is present, disabled, with the tooltip | `tst_layers_row_menu::unimplementedDisabled` |
| `lpr_row_blocks` | Open the row menu on a styled, masked, mergeable pixel row | Blocks appear in CS6 order with one separator between non-empty blocks | `tst_layers_row_menu::rowBlocksInOrder` |
| `lpr_background_brief` | Open the row menu on the Background | Only the six brief rows | `tst_layers_row_menu::backgroundBriefMenu` |
| `lpr_group_rows` | Open the row menu on a group | Mask, export, link, merge, and flatten rows | `tst_layers_row_menu::groupRows` |
| `lpr_pixel_mask_rows` | Open the row menu on a pixel row that can clip | Create Clipping Mask and the vector-mask rows | `tst_layers_row_menu::pixelMaskAndClippingRows` |
| `lpr_link_rows` | Open the row menu on an unlinked pixel row, then link it | Link/Select Linked, then Unlink | `tst_layers_row_menu::linkRows` |
| `lpr_merge_rows` | Open the row menu for one row above another, then a multi-selection | Merge Down then Merge Layers | `tst_layers_row_menu::mergeRows` |
| `lpr_rasterize_rows` | Open type, shape, fill, smart and plain pixel menus | Kind-specific rasterize labels; plain pixel hides them; styled pixel enables Rasterize Layer Style; styled fill disables it | `tst_layers_row_menu::rasterizeRows`, `tst_layers_row_model::theRowTableCarriesStaticCommandIds` |
| `lpr_isolation_row` | Open the row menu with isolation active | Release from Isolation between the style and merge blocks | `tst_layers_row_menu::isolationRow` |
| `lpr_row_action_target` | Right-click an unselected row and run an action | The row is selected first and the action applies to it | `tst_layers_panel::maskRowActionsTargetTheClickedRow` |
| `lpr_row_action_anchor` | Select two layers, right-click the second, run a layer-specific command | Both stay selected; the clicked row is the anchor | `tst_layers_row_menu::rightClickAnchorsInsideSelection` |
| `lpr_row_action_registry` | Open the row menu on a pixel row | Every implemented document-command row carries its command id and registry state | `tst_layers_row_menu::rowActionsCarryCommandIds` |
