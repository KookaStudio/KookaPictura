# Test Plan — move-drag-across-documents

One row per scenario in the change's three spec deltas.

| Scenario | Steps | Expected | Coverage |
| --- | --- | --- | --- |
| `lpr_drag_to_document` | Drag `Sky` from A onto B's tab and release | B gains selected `Sky` with the same opacity in one step; A keeps its layers | `tst_layers_panel::dragLayerOntoAnotherDocument` |
| `Move-tool drag from the canvas onto another document's tab` | Press the Move tool on A's canvas, drag to B's tab, release | B gains a copy of the selected layers; A's layers did not move | manual: the gesture ends in a blocking `QDrag::exec`; the hand-off test `tst_move_drag_documents::moveToolFindsTiledAndFloatingCanvas` and the drop tests cover its halves |
| `Drop a layer on another document's canvas` | Drag a layer from A, release on B's canvas | B gains a copy | `tst_layers_panel::dragLayerOntoAnotherDocument` |
| `mdd_canvas_handoff` | Tile two documents, then float one; probe the other document's canvas and the source's own canvas | Another document's tiled or floating canvas is a hand-off target; the source canvas is not | `tst_move_drag_documents::moveToolFindsTiledAndFloatingCanvas` |
| `mdd_canvas_target` | Tile A and B with A active; release a layer drag from A on B's canvas | B gains the copy and becomes active; A unchanged | `tst_move_drag_documents::canvasDropCopiesIntoThatDocument` |
| `mdd_drop_point` | Move-tool payload grabbed at (4, 4), released over B's image point (20, 12) | The copy moved by (16, 8) | `tst_move_drag_documents::moveDropLandsUnderThePointer`, `pictura-render::place_offset_moves_every_copied_node` |
| `mdd_tab_centre` | Move-tool payload with a 4×4 layer released on a 32×32 document's tab | Content at (14, 14) | `tst_move_drag_documents::moveDropOnATabCentres`, `pictura-render::place_centre_centres_the_content_union` |
| `mdd_shift_centre` | Shift release on a canvas of another size, then of the same size | Centred; then kept in place | `tst_move_drag_documents::shiftDropCentresOrKeepsPosition`, `pictura-render::place_shift_keeps_a_same_size_position` |
| `mdd_drop_zone` | Hover a layer drag over B's canvas, leave, hover again, release | B's canvas framed while hovered, unframed after leave and release; A never framed | `tst_move_drag_documents::dropZoneFramesTheTargetCanvas` |
| `mdd_convert_on_drop` | Release an RGB layer on a Grayscale tab | Gray copy, one step | `tst_layers_panel::dragLayerOntoAnotherDocument`, `tst_layer_target::crossDocumentMultiCopySelectsCopies` |
| `A mode mismatch refuses the drop` | Release an RGB layer on an Indexed document; hover and release on its tiled canvas | Unchanged; status message; no frame; the source stays active | `tst_move_drag_documents::indexedDestinationRefusesWithAMessage` |
| `The destination panel ignores the foreign drag` | Release a foreign drag on the destination panel rows | Refused | `tst_layers_panel::dragLayerOntoAnotherDocument` |
| `lpr_drag_to_document_multi` | Select `Sky` and `Sea`, drag `Sky` to B's tab | Both copied in order, one step | `tst_layer_target::crossDocumentMultiCopySelectsCopies` |
| `scm_drag_to_document` | 4×4 red selection; pixels payload grabbed at its corner, released on B's canvas | B gains `Layer 1` with the 4×4 red pixels under the pointer, one step; A unchanged | `tst_move_drag_documents::selectedPixelsDropBecomeALayer`, `tst_move_drag_documents::pixelsHandOffRestoresTheSource`, `pictura-render::selection_source_keeps_only_the_selected_pixels`, `pictura-render::selection_source_keeps_a_cmyk_store`, `pictura-render::selection_source_folds_the_layer_mask`, `pictura-render::selection_source_keeps_sixteen_bit_precision` |
| `scm_drag_to_document_tab` | Same payload released on B's tab | Pixels centred | `tst_move_drag_documents::selectedPixelsOnATabAreCentred` |
| `scm_drag_to_document_empty` | Selection over transparent pixels, released on B | Nothing changes | `pictura-render::selection_source_refuses_transparent_pixels`, `tst_move_drag_documents::selectedPixelsDropBecomeALayer` |
| `imc_transfer_gray` | Copy a red RGB layer into Grayscale | Gray value equals the Image > Mode result | `pictura-render::transfer_converts_rgb_into_grayscale` |
| `imc_transfer_cmyk` | Copy an RGB layer into CMYK | CMYK planes, CMYK document | `pictura-render::transfer_converts_rgb_into_cmyk` |
| `imc_transfer_depth` | Copy 8-bit into 16-bit | 16-bit store = v × 257 | `pictura-render::transfer_widens_eight_bit_into_sixteen` |
| `imc_transfer_hdr` | Copy two 32-bit layers into 8-bit | One merged 8-bit layer | `pictura-render::transfer_tone_maps_thirty_two_bit_layers` |
| `imc_transfer_refuse` | Copy RGB into Indexed | Refused | `pictura-render::transfer_refuses_another_mode_into_indexed` |

## Manual checks

- Move-tool drag from a tab-strip canvas onto another document's tab: B gains
  the copies centred, A's layers did not move.
- Tile two documents and Move-drag a layer from one canvas into the other: the
  copy lands under the pointer; repeat with Shift (centred).
- Float a document, Move-drag a layer into it from the tabbed one.
- During each drag, the target document shows a white frame round its canvas
  while the pointer is over it, and the frame goes on release or on leaving.
- With a marquee selection, Move-drag the selected pixels into another tiled
  document: a new `Layer N` appears there; the source pixels did not move.
