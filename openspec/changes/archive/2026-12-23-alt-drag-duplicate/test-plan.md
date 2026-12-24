# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `add_panel_copy` | Three layers; Alt-drop the bottom row above the top row; undo. | Copy on top and selected, original in place, one state; undo removes the copy. | `tst_alt_drag_duplicate::altDropCopiesTheRow` |
| `add_panel_group` | Alt-drop a layer row on the centre of a group row. | Copy is the group's top child; original stays at the root. | `tst_alt_drag_duplicate::altDropIntoGroupCopies`, `pictura-render::duplicate_path_to_inserts_at_the_destination` |
| `add_panel_move` | Drop the bottom row above the top row without Alt. | The layer moves; same layer count. | `tst_alt_drag_duplicate::plainDropStillMoves` |
| `add_panel_refusals` | Copy below a Background, into its own group, and into a nesting-locked group. | Refused; document unchanged. | `pictura-render::duplicate_path_to_refuses_illegal_targets` |
| `add_panel_background` | Copy the Background above another layer. | Ordinary unlocked copy; Background unchanged. | `pictura-render::duplicate_path_to_releases_a_background_copy` |
| `add_canvas_multi` | Select two layers; Alt-drag on the canvas; undo. | Two copies at the offset, selected; originals in place; undo removes both. | `tst_alt_drag_duplicate::altDragDuplicatesTheSelection` |
| `add_canvas_linked` | Link two layers; select the lower one; Alt-drag it. | Only the copy moves; originals stay in place and linked. | `tst_alt_drag_duplicate::altDragLeavesLinkedLayersInPlace` |
| `add_canvas_move` | Select two layers; drag without Alt. | Both move; same layer count. | `tst_alt_drag_duplicate::plainDragStillMoves` |
| Window-manager drag | On a desktop session, hold Alt and drag a row in the Layers panel, then a layer on the canvas. | The desktop passes Alt through; both gestures duplicate. | manual: needs a real window manager, which may reserve Alt-drag |
