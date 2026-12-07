# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `fdr_drop_deferred` | Open a 16 px document; send DragEnter and Drop carrying one PNG to the canvas; read the layer count before the event loop runs. | Both events accepted; layer count unchanged; after the loop runs, a transform session is active on the new layer. | `tst_drop_place::dropReturnsBeforePlacing` |
| Multiple files place as multiple objects | Drop two PNGs on the canvas; commit each transform with Enter, recording the layer count at the first session. | Two sessions; first session sees base + 1 layers; base + 2 layers and two Place states at the end. | `tst_drop_place::dropPlacesOneAtATime` |
| A PSD dropped on the canvas stays native | Save an 8 px PSD; drop it on the canvas; commit; export the placed layer's contents. | One Place state; the layer is embedded; exported bytes equal the PSD file. | `tst_drop_place::droppedPsdStaysNative` |
| A file that fails to decode is skipped | Drop a PNG and an undecodable `.png`; commit the transform. | One layer and one Place state added; summary shown naming the bad file. | `tst_drop_place::dropSummarizesFailures` |
| `fdr_drop_escape` | Drop two PNGs; Escape the first transform; answer Continue; commit the second. | One continue prompt; base + 1 layers; one Place state. | `tst_drop_place::dropEscapeAsksToContinue` |
| `pj_progress` | Hold the view's document job 700 ms; place one PNG through `placeDocuments`; while it runs, count a 20 ms GUI timer and look for `jobProgress`. | Progress window visible before the layer appears; timer fired several times; one Place state once it lands. | `tst_drop_place::slowPlaceShowsProgress` |
| `pj_cancel` | Hold jobs 3 s; place two PNGs; click Cancel in `jobProgress` for the first; answer Continue; clear the hold; commit the second. | One continue prompt; base + 1 layers; one Place state. | `tst_drop_place::cancelWhilePreparingSkipsTheFile` |
| `pj_no_proxy` | Place 3×2 RGBA pixels with `place_embedded_raster`, and through `add_raster_layer_from_rgba` + `convert_to_smart_object` + clearing channels. | `write_psd` bytes equal; the placed layer has no channels. | `pictura-render::placed_raster_matches_the_released_proxy` |
