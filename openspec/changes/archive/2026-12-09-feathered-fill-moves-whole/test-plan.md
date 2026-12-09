# Test Plan — feathered-fill-moves-whole

| Scenario | Steps | Expected | Coverage |
| --- | --- | --- | --- |
| Drag moves the selected pixels | Select pixels on a pixel layer and drag with the Move tool. | The covered pixels move by the offset and the source area is cleared. | `tst_move_feedback::pixelSelectionStillContentMoves`, `pictura-render::move_cuts_translates_and_merges_without_changing_layer_count` |
| The selection follows the pixels | Commit a selected-pixel drag by `(dx, dy)`. | The selection mask is translated by the same offset. | `tst_canvas_mask_domain::selectedMaskMoveRoutesCoverage` |
| No selection still moves the layer | Drag a layer with no selection. | The whole layer moves. | `tst_move_feedback::dragShowsAntsAndReadout` |
| `scm_type_whole` | Make a type layer active with a selection over it, then Move-drag by (36, 18). | The whole type layer previews and lands 36 × 18 away; the selection stays; one `Move Layer` state. | `tst_move_feedback::typeLayerMovesWholeWithASelection` |
| `scm_locked_clean` | Position-lock a type layer with and without a selection, then press and drag. | No Move preview starts, the layer rect is unchanged, and no history state is added. | `tst_move_feedback::positionLockedTypeLayerRefusesCleanly` |
| `scm_feather_fill_whole` | Fill a new layer through a 10 px feathered selection, keep it, Move-drag by (40, 20), then undo. | The whole layer previews; the fringe lands with the fill and white is left behind; the selection moved; one `Move Layer` state; undo restores both. | `tst_move_feedback::featheredFillMovesWholeWithItsSelection` |
| `scm_feather_fill_ctrl` | The same fill, Ctrl-drag inside the selection with the Rectangular Marquee by (40, 20), then undo. | The same result in one `Move Selection` state. | `tst_move_feedback::ctrlDragOfAFeatheredFillMovesItWhole` |
| `scm_reach_rule` | Check a mark against a full, a faint, and a partial selection, and a layer partly and wholly off the canvas. | Faint coverage reaches; a full cover keeps the cut; one uncovered pixel does not reach; off-canvas pixels are not checked; a layer wholly off the canvas does not reach. | `pictura-render::a_selection_reaching_every_shown_pixel_reaches_the_layer`, `pictura-render::only_on_canvas_pixels_need_the_selection` |

## Manual checks

None.
