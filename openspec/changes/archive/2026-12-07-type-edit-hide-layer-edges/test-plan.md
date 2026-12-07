# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `vm_layer_edges` | Add a small pixel layer to a larger canvas, make it active, and refresh with Layer Edges on. | The outline matches the layer's content rect, not the canvas. | `tst_view_menu::layerEdges` |
| `vm_layer_edges_target` | Switch the active layer between two layers at different positions. | The outline follows the new active layer's content bounds. | `tst_view_menu::layerEdges` |
| `vm_layer_edges_edit` | Paint on the active layer so its content bounds grow. | The outline updates to the new content rect. | `tst_view_menu::layerEdges` |
| `vm_layer_edges_drag` | Move-drag a shape layer and commit. | The dashed outline follows the preview offset and lands at the committed bounds. | `tst_view_menu::layerEdges` |
| `vm_layer_edges_active` | Select a different shape layer from the layer list. | The dashed outline shows the newly selected layer's bounds before any edit. | `tst_view_menu::layerEdges` |
| `vm_layer_edges_content_move` | Start a selection-content move preview and offset the canvas. | The dashed outline stays at the committed content bounds. | `tst_view_menu::contentMoveLeavesOverlays` |
| `vm_layer_edges_type_move` | On a 4000 × 4000 document, Move-drag a paragraph type layer by (40, 20). | The dashed outline follows the text during the drag and after the commit. | `tst_move_feedback::largeTypeMoveKeepsLayerEdgesOnTheText` |
| `vm_layer_edges_type_edit` | Commit a type layer, reopen it with the Type tool, add a line, then commit. | No used-character outline is drawn while the session is active; it returns at the grown text after the commit. | `tst_type_tools::hidesUsedCharBboxWhileTyping` |

## Verification record

- `bash scripts/with-build-lock.sh -- bash -c 'cmake -S . -B build -G Ninja && cmake --build build --parallel'`: passed.
- `tst_type_tools`: 29 passed. `tst_view_menu`: 25 passed. `tst_move_feedback`: 22 passed.
- `cargo fmt --all -- --check`: passed.
- `openspec validate --all --strict`: 586/586 passed before archive.
- `bash scripts/check-file-size.sh`: passed. `python3 scripts/check-test-plan.py`: 1 change checked, passed.
