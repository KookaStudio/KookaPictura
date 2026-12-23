| Scenario | Steps | Expected result | Coverage |
|---|---|---|---|
| Browse and resize the shape picker | Open the picker, toggle a section, and drag the grip | Preset visibility and picker size change while active shape is retained | `tst_custom_shape_libraries::pickerViewsAndGroups` |
| Change shape presentation | Select each presentation mode in the gear menu | Text, icon sizes, and layouts update while the active shape keeps Defined Size | `tst_custom_shape_libraries::pickerViewsAndGroups` |
| Rename or delete a selected shape | Rename an authored shape, cancel deletion, then confirm deletion | Store and picker retain the renamed shape and its geometry, then select an available fallback | `tst_custom_shape_libraries::pickerSelectionActions` |
| Append, import, and export shapes | Append defaults, import a native set, and export two selected rows | Append and import preserve existing rows, and the output contains only selected presets | `tst_custom_shape_libraries::pickerSelectionActions`, `tst_custom_shape_libraries::customShapeLibraries` |
