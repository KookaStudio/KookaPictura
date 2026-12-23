# Pen shape boolean test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `pen_protected_shape_boolean` | Draw a shape, lock it, select Combine and close another contour. Repeat for position lock and Lock All. | Layer and outline stay unchanged, with the drawn Work Path available and no Path Operation. | tst_pen_drawing_options::penShapeBooleanRejectsLockedTarget |
| `pen_empty_shape_boolean` | Intersect disjoint contours or subtract a covering contour, then undo, redo, save, reopen and combine with a new outline. | One Path Operation clears the Work Path and leaves an invisible retained shape until a new outline is added. | tst_pen_drawing_options::penShapeBooleanCommitsEmpty |
| `pen_legacy_empty_mask` | Decode empty masks with and without the unfilled record and sample their coverage. | The authored unfilled mask hides and the unmarked empty mask keeps full coverage. | pictura-render::explicit_empty_vector_mask_hides_but_legacy_empty_is_permissive |
