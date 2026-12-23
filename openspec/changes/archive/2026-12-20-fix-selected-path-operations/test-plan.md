# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `path_selected_layer_outlines` | Select two shape layers, activate Move, Path Selection, and Direct Selection, then select a Work Path. | Both shape outlines appear until the Work Path takes priority. Only the focused shape supplies editable anchors. | `tst_path_selection_options::selectedShapeOutlines` |
| `path_existing_boolean` | Click the front of two overlapping components and trigger each action on a Work Path or shape layer. Inspect the result, then undo. | Each action produces the expected fill and one history entry, and leaves the other layer alone. Undo restores the original component count. | `tst_path_selection_options::componentPathOperations` |
| `path_existing_boolean_empty` | Select the front contour in a shape layer with disjoint rectangles and apply Intersect. | The pixels reveal the background and Undo restores the fill. | `tst_path_selection_options::componentPathOperations` |
