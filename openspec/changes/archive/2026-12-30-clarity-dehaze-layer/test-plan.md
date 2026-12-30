# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `clarity_controls` | Apply each sign and zero to RGBA midtones | Spread moves in the expected direction and alpha persists | `pictura-adjust::clarity_dehaze_controls` |
| `clarity_composite` | Composite with and without a black mask | Only the unmasked output changes | `pictura-render::clarity_dehaze_composite` |
| `clarity_reopen` | Create through Layer > New Adjustment Layer, edit, save and reopen PSD, then edit and undo | Controls and canvas persist and remain editable | `tst_light_adjustment::clarityDehazeReopensEditable` |
| `clarity_storage` | Round-trip good and malformed blocks in PSD and PSB | Only valid blocks decode and bytes survive | `pictura-codec::clarity_dehaze_round_trip` |
| `adjust_catalogue_complete` | Enumerate the catalogue against `AdjustmentKind::ALL` | Every kind once; seventeen dialogs, ending with Light | `pictura-render::adjustment_catalogue_covers_every_kind_once` |
| `adjust_catalogue_layer_rows` | List the layer entries in order | Eighteen, ending with Clarity and Dehaze; only Invert lacks an ellipsis | `pictura-render::adjustment_catalogue_layer_entries` |
| `adjust_catalogue_commands` | Resolve every Image and layer path and look up command translations | Every path resolves and bundled command labels include Clarity and Dehaze | `pictura-app::adjustment_catalogue_rows_resolve_commands`, `tst_ui_localization::bundledCatalogsTranslateUi` |
| `lt_deselect` | Select a layer and click below the rows with room for an empty row | The selection, anchor and current row clear | `tst_layer_target::clickingEmptySpaceClearsCurrentRow` |
| Every supported kind creates a named layer | Request each of the eighteen kinds | Each adds a named layer, including `Light` | `pictura-app::adjustment_layer_covers_every_kind_and_rejects_unknown` |
| Unknown kind is refused | Request an unknown kind | No layer; the request fails | `pictura-app::adjustment_layer_covers_every_kind_and_rejects_unknown` |
| The new kinds open on neutral defaults | Compare the five kinds' layer and dialog payloads | Equal; editors open under the row title | `pictura-render::layer_defaults_differ_deliberately`, `pictura-render::adjustment_row_layer_defaults` |
| The panel creation menu offers every kind | Open the Layers panel New Fill / Adjustment menu | Twenty-one entries; choosing Levels adds the layer | `tst_adjustments_panel::layersPanelAdjustmentMenuFollowsCatalogue` |
| `adjust_layer_color_lookup_preset` | Create a Color Lookup layer and resolve its preset | Index 0 (`None`) | `pictura-app::color_lookup_layer_names_none_preset` |
| Panel menu still lists the adjustment kinds | Open the Adjustments panel menu | Eighteen kinds ending with Clarity and Dehaze, then Add Mask by Default and Clip to Layer | `tst_command_tree::layerAdjustmentMenu` |
| `adj_add_mask_default_toggle` | Toggle Add Mask by Default | The check state follows the preference; creation honours it | `tst_layers_panel_bundle::addMaskByDefaultToggles` |
| Narrow panel wraps the grid | Shrink the panel below one row | All twenty-one entries remain visible and clickable | `tst_adjustments_panel::narrowPanelWrapsGrid` |
| Grid shows all twenty entries in order | Show the Adjustments panel | Twenty-one entries in order, ending with Clarity and Dehaze, with each icon resolving at 16 px | `tst_adjustments_panel::gridShowsAllEntriesInOrder`, `tst_adjustments_panel::tilesAndMenuFollowCatalogue`, `tst_icon_assets::adjustmentsGlyphsResolve` |
| Grid entries carry tooltips | Hover each grid entry | Each tooltip names its type, including Light | `tst_adjustments_panel::gridEntriesCarryTooltips` |
| Mapping table matches the implemented contract | Check the oracle table rows against the adjustment variants | ClarityDehaze has a no-equivalent row at tolerance 0 | `pictura-adjust::mapping_marks_no_equivalent_operators` |
| Missing ImageMagick skips cleanly | Run the differential tests without `magick` | They skip with a message | `pictura-adjust::imagemagick_runs` |
