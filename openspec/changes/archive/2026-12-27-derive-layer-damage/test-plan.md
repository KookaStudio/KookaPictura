# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| type_tick | Replace type colour and preview, then profile a 4000×4000 canvas | CPU match and zero full composites, latency reported | `pictura-app::type_colour_preview_is_regional`, `pictura-app::type_preview_4000_profile` |
| style_toggle | Toggle a layer effect | CPU match and zero full composites | `pictura-app::style_toggle_is_regional`, `pictura-app::styled_filter_preview_and_cancel_have_bounds` |
| many_layers | Move two layers, hide styled layers and update a masked adjustment | Old and new extents covered | `pictura-app::named_layers_include_old_positions`, `pictura-app::hidden_layers_erase_their_effects`, `pictura-app::adjustment_mask_shrink_erases_old_reach` |
| unknown_layer | Include an unresolved path | One full composite | `pictura-app::unknown_layer_forces_full_refresh` |

## Existing tool contracts

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| btc_styled | Draw a gradient with Color Overlay enabled | Frame revision changes and pixels match a full CPU render | `tst_tool_commit::aLayerStyleRecompositesTheDocument` |
| mgc_magic_styled | Erase a pixel on a styled layer | Frame revision changes and pixels match a full CPU render | `tst_tool_commit::aStyledMagicEraserRecompositesWhole` |
| btc_fill | Draw a gradient in a selection without styles | Frame revision stays unchanged and pixels match a full CPU render | `tst_tool_commit::aFillCompositesItsRect` |
| mgc_magic_region | Erase one pixel without styles and undo | Frame stays regional, one history state is recorded and undo restores the pixels | `tst_tool_commit::aMagicEraserCompositesItsRegion` |

## Review regressions

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| history_extent | Change pixels beyond a clip base and undo and redo | All changed tiles survive redo and styled filter bounds do not limit history | `pictura-app::clipped_pixels_survive_redo` |
| solo_mask | Resolve a mask replacement in solo view | Refresh the full mask | `pictura-app::solo_mask_change_refreshes_all_tiles` |
| fixed_stack | Change the base of a clipped adjustment with a knockout present | Refresh stays regional | `pictura-app::fixed_stack_keeps_base_bounded` |
| sparse_targets | Preview two targets in opposite corners | Two damage regions survive | `pictura-app::distant_targets_keep_separate_regions` |
| placed_region | Schedule a large bounded structural move | Preserve the region in the pending job | `pictura-app::bounded_structural_move_can_defer` |
