# Test Plan — selection-transform-box

| Scenario | Steps | Expected | Coverage |
| --- | --- | --- | --- |
| `lmtc_box_shown` | Check Show Transform Controls with Move on a raster layer | Box and handles round the content; no pivot; no session | `tst_transform_controls::checkingTheBoxShowsControls` |
| `lmtc_box_hidden` | Uncheck while shown | Box gone; no session | `tst_transform_controls::checkingTheBoxShowsControls` |
| `lmtc_box_follows` | Select another layer; change its content | Box on the new content rect | `tst_transform_controls::boxFollowsTheActiveLayer` |
| `lmtc_box_linked` | Select one of two linked layers | The box spans the union and follows link/unlink | `tst_linked_layers::linkedControlsBoxResizesTheSet` |
| `lmtc_box_refused` | Background document; tool switch | No box | `tst_transform_controls::backgroundAndToolSwitchSuppressTheBox` |
| `lmtc_box_selection` | Select an empty area beside the square, then deselect | No box, then `10 8 30 28` | `tst_transform_controls::selectionBoxesTheSelectedPixels` |
| `lmtc_box_selected` | Select the square's corner, then the whole square | Box `10 8 11 11`, then `10 8 30 28` | `tst_transform_controls::selectionBoxesTheSelectedPixels` |
| `lmtc_box_reaching_selection` | Fill a 20 × 20 square, select round it with a 4 px feather, shrink from the top-left handle to (16, 14), apply | Box `10 8 30 28` with the selection up; (11, 9) white after the apply, the square's centre black | `tst_transform_controls::reachingSelectionKeepsTheLayerBox` |
| `lmtc_box_no_history` | Show and hide the box | History unchanged | `tst_transform_controls::checkingTheBoxShowsControls` |
| `lmtc_box_idle` | Show the box on a canvas-sized layer holding a square | Box hugs the square; layer rect stays 0 0 40 30 | `tst_transform_controls::idleBoxLeavesTheLayerAlone` |

## Manual checks

None.
