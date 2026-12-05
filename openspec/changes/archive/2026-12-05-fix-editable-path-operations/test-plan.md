# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `editable_cutout` | Draw a shape, draw a smaller subtract shape in it, then drag the second component with Path Selection. | The original rectangle stays in place and the hole moves. | `tst_shape_tools::editableSubtractMovesCutout` |
| `editable_empty_result` | Draw a disjoint intersection and then a full subtraction on a valid target. Change the latter operand's operation. | Coverage is empty until the change. Both components can still be selected. | `tst_shape_tools::emptyOperationsRetainComponents` |
| Subtract removes the overlap | Draw an overlapping rectangle using Subtract. | Only the base area outside the second rectangle shows. | `tst_shape_tools::pathOperations` |
| Intersect keeps the overlap | Draw an overlapping rectangle using Intersect. | Only the intersection shows. | `tst_shape_tools::pathOperations` |
| Subtract on the Work Path | Draw an overlapping rectangle using Subtract on a Work Path. | The Work Path coverage omits the second rectangle. | `tst_shape_tools::pathOperationsWorkPath` |
| Exclude removes the shared area | Draw two overlapping rectangles using Exclude. | Only their overlap is transparent. | `tst_shape_tools::pathOperations` |
| Combine with no target creates a layer | Choose Combine while a pixel layer is active and draw a rectangle. | The rectangle is a new shape layer. | `tst_shape_tools::pathOperations` |
| `saved_path_operation` | Subtract inside a saved path, save and reopen, then convert it to a selection. | Both contours and the operation round-trip. Selection covers the base and omits the cutout. | `tst_shape_tools::pathOperationsWorkPath`, `pictura-codec::editable_path_operations_round_trip` |
| `pen_path_operation` | Draw closed Pen and Freeform Pen components in an existing path with Subtract chosen. | The new components remain editable and omit their interiors from path coverage. | `tst_pen_drawing_options::booleanDrawingPaths` |
| `path_operation_modifiers` | In Path mode hold Shift, Alt, or both before clicking or dragging to draw. | Coverage follows the modifier while the toolbar preference stays selected. | `tst_shape_tools::pathOperationModifiers` |
| `reorder_path_operation` | Select a middle component, change it to Subtract, then bring it to the front and undo. | The fill follows ordering and undo restores coverage. | `tst_path_selection_options::changeAndArrangeOperations` |
| `merge_editable_operations` | Merge an eligible ordered path and undo. | The resulting outline has the same coverage and undo restores the original editable operands. | `tst_merge_shape_components::mergesEditableOperations` |
| Live CS6 gesture and empty-result follow-up | On a CS6 installation, draw disjoint intersecting components and test modifier timing and empty merge availability. | Record the exact UI behavior for empty results and modifiers held before versus after gesture start. | manual: live Photoshop CS6 is required to observe its options bar and gesture handling. |

Docker execution is pending.
