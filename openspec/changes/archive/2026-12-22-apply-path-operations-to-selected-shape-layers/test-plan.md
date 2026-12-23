# Selected shape-layer path operations

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `selected_shape_layer_boolean` | Select two distinct shape rows around an unrelated layer. Apply each operation, inspect the canvas and undo and redo. | Geometry matches the Boolean, style follows the topmost layer, and unrelated content and history are preserved. | `tst_path_selection_options::selectedShapeLayerOperations` |
| `selected_shape_layer_refusal` | Select a shape and a raster or a locked shape row and open Path Operations. | The four operation actions are disabled and geometry remains intact. | `tst_path_selection_options::ineligibleShapeLayerOperations` |
| `selected_shape_layer_explicit_path` | Select two shape layers, activate a Work Path and select one component. Apply a path operation. | The path changes while both layers remain. | `tst_path_selection_options::explicitPathKeepsShapeLayers` |
