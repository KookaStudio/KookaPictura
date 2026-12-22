# Test Plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `info_doc_details` | Open a 16×16 RGB 8-bit document at 72 ppi and inspect the document detail lines. | The size, colour, channel, layer, file, modified, zoom, and path lines match the documented defaults. | `tst_info_panel::documentDetailsShowDimensionsModeAndState` |
| `info_doc_zoom` | Change the active canvas zoom and inspect the document detail lines. | The zoom line follows the canvas percentage. | `tst_info_panel::documentDetailsZoomFollowsCanvas` |
| `info_doc_physical` | Open a 600×600 document, set its resolution to 300 ppi, and inspect the size line. | The size line shows 600 × 600 px, 2.00 × 2.00 in, and 5.08 × 5.08 cm. | `tst_info_panel::documentDetailsPhysicalUnitsUsePpi` |
| `info_doc_file_state` | Open a PNG from disk, edit the document, save it, and inspect the details after each step. | Path and disk size are shown, Modified toggles Yes after editing and No after saving with the updated size. | `tst_info_panel::documentDetailsTrackFileState` |
| `info_doc_channels` | Add an extra alpha channel named Alpha 1 and inspect the channel line. | The line lists R, G, B, and Alpha 1 with a count of four. | `tst_info_panel::documentDetailsListExtraChannels` |
| `info_layer_details` | Activate a pixel layer, hover inside it and then outside it. | The layer line shows name, Pixel, and dimensions; channels show R, G, B, A; the pixel line follows the cursor and blanks to — off-layer. | `tst_info_panel::layerDetailsShowTypeChannelsAndPixel` |
| `info_layer_type` | Add a shape layer, make it active, and inspect the layer line. | The layer line shows the layer name with `(Shape)` and lists its channels. | `tst_info_panel::layerDetailsShowShapeType` |
| `info_details_locale` | Switch to a comma-decimal locale, open a document, and inspect fractional size and file figures. | Fractional values use the comma decimal separator with the established precision and units. | `tst_info_panel::detailNumbersUseNumericLocale` |
| `info_details_no_doc` | Close all documents and inspect the detail lines. | The document and layer detail labels are empty and no crash occurs. | `tst_info_panel::detailsBlankWithoutDocument` |
| `info_details_no_restat` | Open a file, remove it from disk, and move the cursor across the canvas. | Document and layer metadata stay unchanged while the layer pixel readout follows the cursor. | `tst_info_panel::cursorMoveDoesNotRestatTheDocument` |
| Bridge channel labels | Unit-test the pure channel-label helper on RGB, CMYK, and Lab layers with alpha and mask. | Labels follow the document colour mode: `R, G, B, A, Mask`, `C, M, Y, K, A`, and `L, a, b, A`. | `pictura-app::layer_channel_labels_cover_colour_alpha_and_masks` |
| Bridge pixel sampling | Unit-test the pure layer pixel helper inside and outside a layer rectangle. | An inside point returns RGBA and an outside point returns an empty result. | `pictura-app::layer_pixel_at_reads_inside_and_rejects_outside` |
