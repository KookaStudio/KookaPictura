# Test Plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `ppl_transform_reads` | Show a 20×10 layer at (0, 0). | W 20, H 10, X 0, Y 0, Angle 0. | `tst_properties_panel::pixelTransformReadsGeometry` |
| `ppl_transform_size` | Commit W 10 with the aspect lock on. | The layer becomes 10×5 in one Transform state. | `tst_properties_panel::pixelTransformSizeAndLock` |
| `ppl_transform_position` | Commit X 4 and Y 3. | The layer moves to (4, 3), one state per field. | `tst_properties_panel::pixelTransformPosition` |
| `ppl_transform_position_masked` | Add a reveal-all mask, type X seven past the shown X, press Enter. | Content moves seven right; X shows the typed value. | `tst_properties_transform::typedXMovesAMaskedLayerByTheShownBox` |
| `ppl_transform_angle` | Commit Angle 90 on a 20×10 layer. | 10×20 about the same centre in one Transform state. | `tst_properties_panel::pixelTransformAngle` |
| `ppl_transform_angle_typed` | Type 90 and Enter on a 20×10 layer at (60, 20). | 10×20 centred on (70, 25), one Transform state. | `tst_properties_transform::typedAngleTurnsAnOffCentreLayer` |
| `ppl_transform_dial` | Drag the picker to point right, release. | Field reads 90; layer turns about its centre; one state. | `tst_properties_transform::dialTurnsTheLayerAndCommitsOnce` |
| `ppl_transform_visible` | Rotate twice, then commit a width. | W/X read the visible box; visible pixels take the width. | `tst_properties_transform::sizeAfterRotationsReadsVisiblePixels` |
| `ppl_angle_readout` | Commit 30, then 45, then undo twice. | Reads 30, 45 (45 in all), 30, 0; the picker follows. | `tst_properties_transform::angleShowsTheLayersRotation` |
| `ppl_angle_undo` | Commit 180, undo, redo. | Reads 180, 0, 180. | `tst_properties_transform::undoneHalfTurnReadsZero` |
| `ppl_angle_refused` | Rotate a large layer and cancel the commit's progress window (or hit the memory gate). | The angle reads as before the rotation. | manual: the progress window and memory gate need a commit large and slow enough to cancel, which the offscreen suites cannot stage deterministically |
| `ppl_transform_mirror` | Click Mirror H, then Mirror V. | One Flip Horizontal, then one Flip Vertical state. | `tst_properties_panel::pixelTransformMirror` |
| `ppl_layout_rows` | Show the page and the Canvas section. | The row arrangement and alignments hold. | `tst_ui_scale::propertiesGroupsShareRows` |
| `ppl_layout_hug` | Show the page at 420 px wide. | W and X keep their natural width. | `tst_ui_scale::propertiesFieldsHugTheirLabels` |
