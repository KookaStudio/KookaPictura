# Test plan

Covers every scenario in this change's deltas. Rows for restated requirements
name the existing tests, whose pinned counts move from sixteen to seventeen
kinds (nineteen to twenty panel entries); their assertions stay exact. Light
rows name new tests. Everything is automated; there are no manual rows.

| Scenario | Steps | Expected result | Coverage |
|---|---|---|---|
| `light_params_ranges` | Apply Light with Exposure 5.5, Exposure NaN, and each band control at ±101 | `InvalidParams`, and the buffer is unchanged | `pictura-adjust::light_rejects_out_of_range` |
| `light_neutral_identity` | Apply all-zero Light to 8-, 16- and 32-bit buffers | Output equals input exactly | `pictura-adjust::light_neutral_is_identity` |
| `light_matches_pictura_raw` | Apply Light and render Pictura Raw with the same six Basic values to one 8-bit buffer | Identical bytes | `pictura-adjust::light_matches_pictura_raw_basic` |
| `light_controls_direction` | Apply each control alone at ±50 (Exposure ±1) to a grey ramp | Means and quarter-tone spread move in the stated direction | `pictura-adjust::light_controls_move_tone` |
| `light_alpha_preserved` | Apply non-neutral Light to RGBA with varied alpha | Alpha is unchanged | `pictura-adjust::light_keeps_alpha` |
| `light_native_depth` | Apply one Light to an 8-bit buffer and to its 16- and 32-bit widenings | Reduced to 8 bits, within 1 everywhere | `pictura-adjust::light_native_depths_agree` |
| `light_layer_create` | Trigger Layer > New Adjustment Layer > Light… in the main window, then Undo | Layer `Light` with the default block, selected, Properties shows the page; Undo removes it | `tst_light_adjustment::createsLightLayer` |
| `light_layer_composite` | Composite a Light layer (Exposure +1, Shadows +40) over pixels, then with a black mask | Equals a direct apply; masked, the pixels are unchanged | `pictura-render::light_layer_composites_like_direct_apply` |
| `light_properties_edit` | Select the Light layer, set Exposure and Blacks in Properties, then Undo | Six controls with the stated ranges; the block and canvas update; Undo restores | `tst_light_adjustment::propertiesEditsSixControls` |
| `light_image_dialog` | Open Image > Adjustments > Light…, set Highlights −60, accept | Opens at defaults; the pixels equal a direct apply | `tst_light_adjustment::imageDialogAppliesDestructively` |
| `light_gpu_falls_back` | Plan a document with a non-neutral Light layer on the GPU path | The planner declines the layer | `pictura-render::gpu_declines_light_layer` |
| `light_psd_round_trip` | Write a document with a fully non-zero Light layer to PSD, then read it | The key is `PkLt`, and the six values are equal | `pictura-codec::light_block_round_trips` |
| `light_psd_reopen_editable` | Save, close and reopen a document with an edited Light layer in the app | Still a Light layer; Properties shows the values; the canvas matches | `tst_light_adjustment::reopenedLightLayerStaysEditable` |
| `light_psd_malformed` | Read, composite and write a PSD with a version-2 and with a truncated `PkLt` | No adjustment is applied; the bytes are written back unchanged | `pictura-codec::light_malformed_block_is_preserved`, `pictura-render::light_malformed_block_composites_as_nothing` |
| `light_icon_resolves` | Request `icon("adjustments.light")` and run the provenance check | Non-null; the map entry is the previous outline set `sun` | `tst_icon_assets::lightIconResolves` |
| Grid shows all twenty entries in order | Show the Adjustments panel | Twenty entries in order, ending with Light | `tst_adjustments_panel::gridShowsAllTwentyInOrder` |
| Grid entries carry tooltips | Hover each grid entry | Each tooltip names its type, including Light | `tst_adjustments_panel::gridEntriesCarryTooltips` |
| Panel menu still lists the adjustment kinds | Open the Adjustments panel menu | Seventeen kinds ending with Light, then Add Mask by Default and Clip to Layer | `tst_command_tree::panelMenusToolsIcons` |
| `adj_add_mask_default_toggle` | Toggle Add Mask by Default | The check state follows the preference; creation honours it | `tst_layers_panel_bundle::addMaskByDefaultToggles` |
| Narrow panel wraps the grid | Shrink the panel below one row | All twenty entries remain visible and clickable | `tst_adjustments_panel::narrowPanelWrapsGrid` |
| `adjust_catalogue_complete` | Enumerate the catalogue against `AdjustmentKind::ALL` | Every kind once; seventeen dialogs, ending with Light | `pictura-render::adjustment_catalogue_covers_every_kind_once` |
| `adjust_catalogue_layer_rows` | List the layer entries in order | Seventeen, ending with Light; only Invert lacks an ellipsis | `pictura-render::adjustment_catalogue_layer_entries` |
| `adjust_catalogue_commands` | Resolve every Image and layer path | Every path, including both Light paths, resolves | `pictura-app::adjustment_catalogue_rows_resolve_commands` |
| `adjust_facts_dialog_default` | Build each dialog default and open its editor | Decodes under the row title at the declared defaults | `pictura-render::adjustment_row_dialog_defaults` |
| `adjust_facts_layer_default` | Build each layer default and decode it | Decodes to the row kind under the row title | `pictura-render::adjustment_row_layer_defaults`, `pictura-render::catalogue_rows_keep_every_fact_in_sync` |
| `adjust_facts_layer_default_cmyk` | Build the Channel Mixer default for RGB and CMYK | The CMYK ink identity differs from RGB | `pictura-codec::cmyk_channel_mixer_layer_default` |
| `adjust_facts_direct` | Invoke the direct constructors | Direct rows yield their kind; Light yields none | `pictura-render::catalogue_rows_keep_every_fact_in_sync` |
| `adjust_facts_gpu_id` | Check the inline and LUT ids against the shader dispatch | Unique, each marker once | `pictura-render::catalogue_rows_keep_every_fact_in_sync` |
| `adjust_facts_kind_map` | Resolve every layer-capable block through the preset and row paths | Both report the row kind, including `light` | `pictura-render::adjustment_kind_map_is_one_mapping`, `pictura-app::layer_row_kind_matches_the_store_kind` |
| `adjust_catalogue_control_kinds` | Call `list_adjustments` | Seventeen dialog kinds with non-empty pages, including Light | `tst_control_editing::adjustmentsListEveryDialogKind` |
| `adjust_facts_gpu_parity_rows` | Run the GPU parity case over the routed rows | Light has no route and is not iterated; the counts match | `pictura-render::adjustment_layers_match_cpu` |
| `adjust_facts_gpu_param_shape` | Plan Hue/Saturation with a colour range | The GPU declines it; the CPU result differs from the baseline | `pictura-render::gpu_route_falls_back_for_unmodelled_parameters` |
| `adjust_facts_defaults_distinct` | Compare each dialog and layer default | The declared differences hold; Light's two defaults are equal | `pictura-render::layer_defaults_differ_deliberately` |
| Every supported kind creates a named layer | Request each of the seventeen kinds | Each adds a named layer, including `Light` | `pictura-app::adjustment_layer_covers_every_kind_and_rejects_unknown` |
| Unknown kind is refused | Request an unknown kind | No layer; the request fails | `pictura-app::adjustment_layer_covers_every_kind_and_rejects_unknown` |
| The new kinds open on neutral defaults | Compare the five kinds' layer and dialog payloads | Equal; editors open under the row title | `pictura-render::layer_defaults_differ_deliberately`, `pictura-render::adjustment_row_layer_defaults` |
| The panel creation menu offers every kind | Open the Layers panel New Fill / Adjustment menu | Twenty entries; choosing Light adds the layer | `tst_adjustments_panel::layersPanelAdjustmentMenuFollowsCatalogue` |
| `adjust_layer_color_lookup_preset` | Create a Color Lookup layer and resolve its preset | Index 0 (`None`) | `pictura-app::color_lookup_layer_names_none_preset` |
| Mapping table matches the implemented contract | Check the oracle table rows against the adjustment variants | Light has a no-equivalent row at tolerance 0 | `pictura-adjust::mapping_marks_no_equivalent_operators` |
| Missing ImageMagick skips cleanly | Run the differential tests without `magick` | They skip with a message | `pictura-adjust::imagemagick_runs` |
