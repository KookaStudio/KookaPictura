# Test plan

One row per spec scenario. Coverage names the automated test, or
`manual: <reason>` when it cannot be automated. Checked by
`scripts/check-test-plan.py`.

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `lcp_pivot_default` | Activate Crop, draw a new box, reset the box | The pivot is the centre of the preview, the drawn box, and the reset canvas | `tst_crop_pivot::pivotStartsAtBoxCentre` |
| `lcp_pivot_marker` | Show a preview and an active box; clear the box | The marker is painted at the pivot while a box is shown and gone with no box | `tst_crop_pivot::pivotMarkerShown` |
| `lcp_pivot_drag` | Press the active marker and drag it off every anchor | The pivot follows the pointer | `tst_crop_pivot::pivotDragMovesFreely` |
| `lcp_pivot_fixed_box` | Rotate, then move the box; resize the box | The pivot keeps its image position through both | `tst_crop_preview::movingTheBoxKeepsThePivot` |
| `lcp_pivot_undo` | Drag the pivot; tool Undo then Redo | The pivot returns to its previous position and then the dragged position | `tst_crop_pivot::pivotUndoRedo` |
| `lcp_pivot_snap_corner` | Drag the pivot within the threshold of each corner | The pivot lands exactly on the corner | `tst_crop_pivot::pivotSnapsToAnchors` |
| `lcp_pivot_snap_edge` | Drag the pivot within the threshold of each edge midpoint | The pivot lands exactly on the midpoint | `tst_crop_pivot::pivotSnapsToAnchors` |
| `lcp_pivot_snap_centre` | Drag the pivot within the threshold of the box centre | The pivot lands exactly on the centre | `tst_crop_pivot::pivotSnapsToAnchors` |
| `lcp_pivot_no_snap` | Drag the pivot beyond the threshold from every anchor | The pivot follows the pointer with no snap | `tst_crop_pivot::pivotDoesNotSnapOutsideThreshold` |
| `lcp_rotation_about_pivot` | Drag the pivot off centre, then rotate outside the box | The angle changes and the pivot keeps its position | `tst_crop_pivot::rotationKeepsTheDraggedPivot` |
| `lcp_ratio_about_pivot` | Drag the pivot to the box centre, then change the options-bar ratio | The box scales about the pivot and keeps its centre | `tst_crop_pivot::ratioScalesAboutThePivot` |
| `lcp_commit_pivot` | Commit a rotated crop after moving the pivot off centre | The committed result is sampled from the rotation about the pivot | `tst_crop_pivot::commitUsesThePivot` |
| `lcs_box_fixed` | Apply a straighten angle | The box stays axis-aligned and in place; the content rotates | `tst_crop_preview::straightenRotatesTheContent` |
| `lcs_move_keeps_content` | Move the box after straightening | The content stays; only the box moves | `tst_crop_preview::movingTheBoxKeepsThePivot` |
| `lcs_canvas_bbox` | Straighten a non-square document | The canvas grows to the rotated bounds | `tst_crop_preview::canvasGrowsToTheRotatedBounds` |
| Default angle is a no-op | Crop with angle 0 | Axis-aligned crop | `tst_crop_straighten::angleZeroIsAnAxisAlignedCrop` |
| `lcp_cursor_pivot` | Hover the active pivot, including on a handle | The pivot cursor, not the handle cursor | `tst_crop_pivot::pivotCursor` |
| `lcs_cursor_handle` | Hover a handle away from the pivot | Resize cursor | `tst_crop_cursor::cursorZones` |
| `lcs_cursor_box` | Hover the box body away from the pivot | Default arrow | `tst_crop_cursor::cursorZones` |
| `lcs_cursor_rotate` | Hover the rotate band, past the canvas edge | Rotate cursor | `tst_crop_cursor::cursorZones`, `tst_crop_cursor::rotateCursorZones` |
| `lcs_cursor_far` | Hover beyond the band | Default arrow | `tst_crop_cursor::farZoneDefaultAndApply` |
| `lcs_cursor_newcrop` | No box drawn | New-crop crosshair | `tst_crop_cursor::cursorZones` |
| `lcs_cursor_modifier` | Press Shift over a zone | Same zone cursor | `tst_crop_cursor::cursorZones` |
| `lcs_cursor_straighten` | Arm from the control, then by holding Ctrl | Straighten cursor | `tst_crop_straighten::referenceLineLevelsWithoutEmptyCorners`, `tst_crop_straighten::holdingCtrlArmsTheLine` |
