# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| shape_boolean_empty | Seed a separate Work Path, draw a rectangle in Shape mode and apply disjoint intersection, covering subtraction or identical exclusion. Undo, Redo, and Combine. | One history state removes the fill without deleting the layer, changing style or clearing the Work Path. Undo/Redo restore and clear the outline. Combine reuses the empty layer. | tst_shape_tools::shapeBooleanCommitsEmpty |
| shape_boolean_no_target | Select a background layer and try Subtract, Intersect and Exclude in Shape mode. | Layer count, history and canvas remain unchanged. | tst_shape_tools::shapeBooleanWithoutTarget |
| path_boolean_empty | Draw a path rectangle. In separate cases keep it as Work Path or save it under a name. Draw a disjoint intersecting operand, then Undo and Redo. | One path-only edit clears the target. Work Path disappears when empty and the saved row keeps its name and identity. Undo restores the original path and Redo clears it. | tst_shape_tools::pathBooleanCommitsEmpty |
