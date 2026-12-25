# Test Plan

## imaging/liquify-filter

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `lq_mesh_roundtrip` | Draw a stroke, Save Mesh, Restore All, Load Mesh. | The preview matches the stroke again. | `tst_liquify_workspace::aSavedMeshLoadsBack`, `pictura-filters::a_mesh_file_round_trips_the_displacement` |
| `lq_mesh_scaled` | Load a mesh over a layer twice as large. | Offsets double at matching positions. | `pictura-filters::a_mesh_file_scales_to_another_layer` |
| `lq_mesh_refused` | Load a text file, a newer version, a truncated file, one with another node spacing, and one with an infinite offset. | Each is refused with its reason; the mesh is unchanged. | `tst_liquify_workspace::aForeignMeshFileIsRefused`, `pictura-filters::a_foreign_or_damaged_mesh_file_is_refused`, `pictura-filters::a_mesh_file_with_another_node_spacing_is_refused` |
| `lq_mask_combine` | Combine a half-frozen mask with an overlapping plane in all five modes. | Source, union, difference, intersection, symmetric difference. | `pictura-filters::a_coverage_plane_combines_with_the_freeze_mask` |
| `lq_mask_selection` | Select an ellipse, open Liquify, choose Replace with Selection, turn on Show Mask. | The ellipse is tinted, the corners are not. | `tst_liquify_workspace::aSelectionFreezesItsShape` |
| `lq_mask_sources` | Open the combine menus on a Background, on a layer with transparency, and after adding a layer mask. | Nothing, then Transparency, then Transparency and Layer Mask. | `tst_liquify_workspace::missingMaskSourcesAreDisabled` |
| `lq_quick_mask` | Enter Quick Mask, open Liquify, Replace with Quick Mask, stroke, OK, undo, redo. | The layer changes outside the frozen area; the Quick Mask never changes. | `tst_liquify_workspace::quickMaskIsASourceAndSurvivesTheCommit` |
| `lq_show_guides` | Add a guide, turn on Show Guides, zoom, turn it off. | A line in the guide colour at the guide's position, gone when off. | `tst_liquify_workspace::showGuidesDrawsTheDocumentsGuides` |
| `lq_pin_edges` | Turn on Pin Edges and drag across the border. | Border pixels are unchanged, inner pixels move. | `pictura-filters::pinned_edges_stay_bit_identical`, `tst_liquify_workspace::pinEdgesReachesTheBrush` |
| `lq_reconstruct_live` | Distort, open Reconstruct, change the amount. | The preview follows the amount. | `tst_liquify_workspace::reconstructPreviewsItsAmount` |
| `lq_reconstruct_cancel` | Cancel the prompt after changing the amount. | The distortion is back and undo removes the stroke, not a reconstruct. | `tst_liquify_workspace::cancellingReconstructRestoresTheMesh` |
| `lq_gesture_size` | Alt+right-drag 20 px right, then left past zero. | Size grows by 40, then stops at 1; nothing is distorted. | `tst_liquify_workspace::altRightDragSizesTheBrush` |
| `lq_gesture_zoom` | Ctrl+click, then Ctrl+Alt+click. | Zoom goes to 200 % and back to 100 %; the tool stays. | `tst_liquify_workspace::ctrlIsATemporaryZoomTool` |

## imaging/liquify-history

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `lq_undo_workspace` | Load a mesh file, combine a mask source, press Ctrl+Z twice. | The mask goes first, then the distortion. | `tst_liquify_workspace::meshLoadsAndMaskCombinesUndoSeparately` |
| `lq_undo_shortcut` | Edit the document, open Liquify over the visible main window, stroke, Ctrl+Z, Ctrl+Shift+Z, OK, Ctrl+Z. | The stroke is undone and redone; the last Ctrl+Z undoes the filter in the document. | `tst_liquify_workspace::undoWorksOverTheVisibleMainWindow` |

## Other checks

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| Advanced mode on a short screen | Open Liquify in Advanced mode on a 768 px high screen. | OK stays visible and the options scroll. | `tst_liquify_workspace::advancedModeFitsAShortScreen` |
| Alt+right-drag on a real desktop | Alt+right-drag over the preview under the usual window manager. | The brush resizes; the window does not move or resize. | manual: offscreen tests have no window manager to claim Alt-drags |
| Pin Edges feel | Push pixels at a photo's border with small and large brushes. | The transition into the pinned border looks smooth. | manual: the ramp is tuned by eye and has no oracle |
