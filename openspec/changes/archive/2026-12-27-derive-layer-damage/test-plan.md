# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| type_tick | Replace type colour and preview, then profile a 4000×4000 canvas | CPU match and zero full composites, latency reported | `pictura-app::type_colour_preview_is_regional`, `pictura-app::type_preview_4000_profile` |
| style_toggle | Toggle a layer effect | CPU match and zero full composites | `pictura-app::style_toggle_is_regional`, `pictura-app::styled_filter_preview_and_cancel_have_bounds` |
| many_layers | Move two layers, hide styled layers and update a masked adjustment | Old and new extents covered | `pictura-app::named_layers_include_old_positions`, `pictura-app::hidden_layers_erase_their_effects`, `pictura-app::adjustment_mask_shrink_erases_old_reach` |
| unknown_layer | Include an unresolved path | One full composite | `pictura-app::unknown_layer_forces_full_refresh` |
