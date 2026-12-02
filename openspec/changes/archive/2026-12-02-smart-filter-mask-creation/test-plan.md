# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `sfa_mask_from_selection` | On separate unfiltered objects, apply Gaussian Blur, Lens Correction, and Pictura Raw with the left half selected. | The mask covers the left half and only those pixels receive the filter. | `pictura-render::selection_becomes_mask`, `tst_smart_filter_apply::selectionBecomesFilterMask` |
| `sfa_mask_kept` | Apply a second filter with a different selection on a masked stack. | The first mask coverage remains. | `pictura-render::existing_mask_kept` |
| `sfa_white_filter_mask` | Apply a filter with no selection, check coverage and composite, then save and reopen PSD and PSB. | The mask is enabled, reveals all pixels, and round-trips. | `pictura-render::first_filter_white_mask_round_trips` |
| `sfa_no_selection` | Delete the initial mask before appending a second filter with no selection. | The stack has two filters and no mask. | `pictura-render::append_without_selection_keeps_deleted_mask_absent` |
| `sfcm_group_menu` | Open the Layers group menu with two filters and a mask. | Disable Smart Filters, Delete Filter Mask, and Clear Smart Filters appear in order. | `tst_layers_smart_filters::smartFiltersGroupMenu` |
| `sfcm_mask_gate` | Delete the mask and reopen the same group menu. | Enabled Add Filter Mask replaces Delete Filter Mask. | `tst_layers_smart_filters::deleteFilterMaskFollowsTheMask` |
| `sfcm_group_actions` | Use the group menu to disable and then clear Smart Filters. | The stack is disabled, then removed. | `tst_layers_smart_filters::menuTogglesAndClearsFilters` |
| `sfa_add_white_mask` | Delete the mask, choose Add Filter Mask without a selection, and choose Undo once. | The restored mask is white and Undo returns to the maskless stack. | `tst_layers_smart_filters::addFilterMaskRestoresWhiteAndUndoes` |
| `sfa_add_selected_mask` | Delete the mask, select the left half, and choose Add Filter Mask. | The thumbnail shows the left half in white and the right half in black. | `tst_layers_smart_filters::addFilterMaskUsesSelection`, `pictura-render::added_selection_mask_stays_black_outside_coverage` |
| `sfa_group_mask_thumbnail` | Apply the first filter without a selection, inspect the group and filter rows, then delete the mask. | One white thumbnail sits between the group eye and name, individual filter rows have no thumbnail, and deleting the mask restores the direct eye-to-name gap. | `tst_smart_filter_apply::groupShowsSharedMaskThumbnail`, `tst_layers_smart_filters::syntheticRowsHaveNoThumbnail`, `tst_layers_smart_filters::nestedEyeAlignsWithImageThumb` |
| Photoshop reads the white mask | Save a first-filter PSD with a white mask and open it in a licensed Photoshop installation. Inspect the mask thumbnail. | Photoshop shows white coverage for the authored filter mask. | manual: the repository has no runnable Photoshop oracle |
