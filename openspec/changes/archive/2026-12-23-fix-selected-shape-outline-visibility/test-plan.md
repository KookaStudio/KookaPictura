# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `selected_shape_layer_passive_visibility` | Select two shape layers, toggle Target Path in Move and Direct Selection, toggle Extras, then select an explicit saved path. | The Show toggle controls both outlines in Move and only the passive outline in Direct Selection. Extras hides the editing overlay too. A saved path suppresses the layer outlines. | `tst_path_selection_options::selectedShapeOutlines` |
| `path_selected_layer_outlines` | Select two independent shape rows, switch between Move, the shape drawing tool and the path selection tools, then activate a saved path. | Both shape outlines appear until the saved path takes priority. Only the focused shape supplies editable anchors. | `tst_path_selection_options::selectedShapeOutlines` |
