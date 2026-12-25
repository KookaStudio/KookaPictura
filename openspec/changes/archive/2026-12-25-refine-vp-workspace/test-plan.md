# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| vp_controls | Open without planes and inspect the rail, options and help strip. | Nine active tools, disabled Measure, five separators and the plane defaults. | `tst_vanishing_point::opensWithControls` |
| `vp_create` | Click three corners, Backspace, two more, separately Esc after two | One valid plane, Edit Plane selected | `tst_vanishing_point::fourClicksCreateAPlane` |
| `vp_drag` | Drag a corner, then the inside | Corner follows, move shifts all corners | `tst_vanishing_point::dragReshapesAndMoves` |
| `vp_tear_off_ui` | Ctrl-drag an edge node, set Angle 45, select the parent | Second plane at 90 then 45, Angle disabled on the parent | `tst_vanishing_point::ctrlDragTearsOffAndAngleTurns` |
| `vp_cycle_ui` | Ctrl-click an overlap, press Delete | Active plane changes, Delete removes it | `tst_vanishing_point::ctrlClickCyclesAndDeleteRemoves` |
| `vp_show_edges` | Press Ctrl+H twice | Planes hidden, then shown | `tst_vanishing_point::showEdgesHidesOverlays` |
| `vp_undo_ui` | Make a plane, Ctrl+Z, Ctrl+Shift+Z | Plane gone, then back | `tst_vanishing_point::undoRedoPlaneEdits` |
| `vp_grid_size` | Grid Size 100 → 50 | More grid lines | `tst_vanishing_point::gridSizeChangesTheGrid` |
| `vp_tool_keys` | Press C, M, S, B, T, I, H, Z, V | Each selects its tool | `tst_vanishing_point::toolShortcuts` |
| vp_zoom_controls | Type zoom, inspect presets and choose named views. | Field and title follow the canvas and fitting respects the enlargement cap. | `tst_vanishing_point::zoomControls` |
| vp_preview_batches | Open a megapixel image and observe capture turns and initial pixels. | Bounded units progress promptly and the expected pixels publish. | `tst_vanishing_point_retouch::largePreviewProgressesInBatches` |
