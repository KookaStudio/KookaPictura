# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| The menu lists the five operations | Inspect the Rectangle Path Operations menu and pick a different operation. | Five distinct icons, reference order and labels, active operation checked, and separated Merge row. | `tst_shape_tools::optionsBar` |
| `shape_tool_overlays` | Select two shapes in the Layers panel while Rectangle is active. | Both outlines and anchors are shown and update on deselection without changing history. | `tst_path_selection_options::selectedShapeOverlays` |
| `path_selection_operation_icons` | Inspect the Path Selection menu and open it without an eligible target. | The ordered operation rows and separated Merge row have distinct icons. Merge is disabled. | `tst_path_selection_options::pathOperationMenu` |
| `pen_operation_icons` | Inspect the operation menu for both Pen variants. | The same rows and icons appear, Merge is separated, and New Layer is checked. | `tst_pen_drawing_options::pathCommandPopovers` |
| `selected_shape_overlays` | Select multiple shape layers, focus a component, switch path selection tools, and reduce the layer set. | Outlines and anchors follow layer selection. The focused component retains its selection cues and history does not change. | `tst_path_selection_options::selectedShapeOverlays`, `tst_path_selection_options::canvasTargets` |
| `shape_overlay_eligibility` | Activate a saved path while a multi-layer selection exists, then test hidden and locked secondary shapes. | The saved path displays alone and ineligible shapes contribute no secondary overlay. | `tst_path_selection_options::pathsRowRouting`, `tst_path_selection_options::selectedShapeOverlays` |
