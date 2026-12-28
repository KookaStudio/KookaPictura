# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `raw_open_dialog_ok` | Open a DNG, click OK | 16-bit RGB document, one layer, one state | `tst_raw_open::dialogOkOpensSixteenBit` |
| `raw_open_dialog_cancel` | Open a DNG, click Cancel | Nothing opens | `tst_raw_open::dialogCancelOpensNothing` |
| `raw_so_shift_ok` | Open a raw file, Shift+click OK | 8-bit document with one Smart Object holding the file and one Camera Raw filter | `tst_raw_smart_object::shiftOkOpensSmartObject` |
| `raw_so_button_label` | Press and release Shift in both dialogs | "Open Object" only in a raw open, only while Shift is down | `tst_raw_smart_object::shiftRenamesOk` |
| `raw_so_changed_file` | Change the file after the decode, then open as an object | The open fails with a reason | `pictura-app::raw_object_refuses_a_changed_file` |
| `raw_so_render_matches_develop` | Open as an object with Temperature and Exposure changed | Composite equals the 8-bit plain develop | `pictura-render::raw_object_renders_the_develop` |
| `raw_so_filter_hidden` | Hide and show the filter | As-shot develop, then the stored one | `pictura-render::hiding_the_raw_filter_shows_as_shot` |
| `raw_so_filter_deleted` | Hide, then delete a filter with a crop | Crop kept while hidden; the full image after the delete | `pictura-render::hiding_the_raw_filter_shows_as_shot` |
| `raw_so_filters_stack` | Add a second smart filter | It applies to the developed pixels | `pictura-render::filters_stack_over_the_raw_develop` |
| `raw_so_imported_proxy` | Composite a raw payload with baked channels | Baked pixels show | `pictura-render::imported_raw_object_keeps_its_baked_pixels` |
| `raw_so_reopen` | Double-click the layer thumbnail | Raw-mode dialog with the stored settings | `tst_raw_smart_object::doubleClickReopensStoredSettings` |
| `raw_so_reedit_ok` | Change Exposure, OK, Undo | One state; nothing written on disk; Undo restores | `tst_raw_smart_object::reeditIsOneUndoStep` |
| `raw_so_reedit_cancel` | Reopen, Cancel | Nothing changes | `tst_raw_smart_object::reeditCancelChangesNothing` |
| `raw_so_filter_menu` | Run Filter > Pictura Raw on the layer | Raw-mode dialog with the stored settings | `tst_raw_smart_object::filterMenuEditsRaw` |
| `raw_so_reedit_crop` | Re-edit a half-scale object with a half-width crop | Half as wide, same centre, same canvas | `pictura-render::reedit_crop_keeps_scale_and_centre` |
| `raw_so_round_trip` | Write a PSD and read it back | Same payload, settings and pixels | `pictura-render::raw_object_round_trips_through_psd` |
| `raw_so_reedit_after_reload` | Reload, re-edit without the crop, reload | No crop | `pictura-render::reedit_after_reload_drops_the_crop` |
| `raw_so_export` | Ask for the suffix and export | `orf`, same bytes | `tst_raw_smart_object::exportWritesRawFile` |
| `raw_so_replace_contents` | Replace the contents with a PSD | PSD pixels, no raw filter | `pictura-render::replacing_raw_contents_drops_the_raw_filter` |
| `raw_so_camera_tiff` | Embed a Sony and a Nikon TIFF without a sensor image | Neither is a raw object | `pictura-codec::embedded_sony_tiff_is_not_a_raw`, `pictura-codec::embedded_nikon_tiff_is_not_a_raw` |
| `raw_so_imported_refused` | Edit and reset an object with baked pixels and a foreign filter | Refused; filter and pixels unchanged | `pictura-render::imported_raw_object_keeps_its_baked_pixels` |
| `raw_so_edit_after_delete` | Delete the filter, reload, edit | New settings render | `pictura-render::deleted_raw_filter_can_be_edited_again` |
| `raw_so_reedit_hidden_group` | Hide the filter group, edit | Group shown, new settings render | `pictura-render::reedit_shows_a_hidden_filter_group` |
| `raw_so_filter_remove_job` | Delete the filter, undo, clear filters | A job and one state each | `tst_raw_smart_object::removingRawFilterRunsAsJob` |
| `raw_so_filter_blending` | Open the filter row's menu | Blending disabled, Edit enabled | `tst_raw_smart_object::rawFilterRowHasNoBlending` |
| `raw_so_reset_transform` | Reset a cropped, scaled object | Cropped develop's size; no Convert to Layers | `pictura-render::reset_transform_restores_the_developed_size`, `tst_raw_smart_object::resetTransformIsOffered` |
| Camera files | Shift+open a real camera raw of 20 MP or more, re-edit, save, reopen | Matches the plain open; usable speed | manual: no camera file ships in the repository |
| Photoshop interop | Open the saved PSD in Photoshop | Opens without an error | manual: needs a Photoshop installation |
