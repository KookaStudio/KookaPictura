# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| Organize a saved collection | Create a library with a user group and reopen its profile | Group and membership persist | `tst_swatches_panel::groupedStoreRoundTrip` |
| Open a flat collection | Load a flat legacy swatch library | Colors keep their root order | `tst_swatches_panel::groupedStoreRoundTrip` |
| Filter and display colors | Search in a grouped grid and choose a display mode | A matching group or color is visible | `tst_swatches_panel::groupSearch` |
| Move a selection | Select multiple colors and drag into a nested group | Selected colors move to the destination and retain order | `tst_swatches_panel::moveSelectedSwatches` |
| Export a chosen library subset | Select groups and individual colors and save ACO and ASE | Only selected colors are saved and ASE retains groups | `tst_swatches_panel::selectedGroupExport` |
| Validate group blocks during interchange | Read and write nested ASE groups and read malformed group streams | Valid hierarchy round-trips and malformed boundaries fail | `pictura-codec::ase_group_tree_round_trips`, `pictura-codec::ase_rejects_malformed_groups` |
| sw_cc_apply | Select a solid-color layer and click a swatch | The layer color and foreground color both change | `tst_fill_layer_editor::swatchAppliesToSelectedLayerContent` |
| sw_cc_layer_drop | Drag a swatch onto a bitmap layer in Layers or on the canvas | A solid color fill layer clips to the bitmap layer | `tst_fill_layer_editor::swatchDropOnLayer` |
| sw_default_palette | Append Legacy Swatches from a fresh profile | The original palette is available in its legacy group | `tst_swatches_panel::groupedStoreRoundTrip` |
| sw_cc_new_name | Click New Swatch and accept a name, then repeat and cancel | The first named swatch is saved in the selected group and the cancelled swatch is absent | `tst_swatches_panel::namedNewSwatch` |
| sw_cc_new_alt | Hold Alt and click the New Swatch footer button | A generated swatch appears and no dialog opens | manual: verify the native modifier chord in a real window |
