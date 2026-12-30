# Test Plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `pane_auto_update` | Open a PNG, rewrite it with the setting off, then on; undo the update. | Only the second change loads, the document stays clean, and Undo restores the earlier pixels. | `tst_preference_documents::aCleanDocumentFollowsItsFile` |
| `pane_auto_update_dirty` | Edit an open document, then rewrite its file. | Pixels and history stay the same and the status bar reports it. | `tst_preference_documents::unsavedChangesAreKept` |
| `pane_auto_update_own_save` | Save an edited document with the setting on and wait. | No Revert state appears. | `tst_preference_documents::savingDoesNotReload` |
| `pane_place_resize` | Place a 400×300 file on a 100×100 canvas with the setting on, then off. | The layers measure 100×75 and 400×300, the second centred at (-150, -100). | `tst_preference_documents::placeKeepsTheFullSize` |
| `pane_place_raster` | Place a PNG and a PSD with the smart object setting off. | Pixel layer, then smart object, one history state each. | `tst_preference_documents::rasterFilesBecomeNormalLayers`, `pictura-app::a_raster_place_can_make_a_pixel_layer` |
| `pane_snap_vector` | Click with the Pen and drag a rectangle between pixels, with the setting on, then off. | Whole coordinates, then fractional ones. | `tst_preference_documents::penAndShapesLandOnPixels` |
| `pane_snap_pen_close` | At 2000% click three anchors between pixels, then the first spot again. | The path is closed with three anchors. | `tst_preference_documents::aPenPathClosesOnItsSnappedAnchor` |
| `pane_snap_path` | At 200% drag and nudge a component with the setting on, then off. | Whole-pixel moves, then a half-pixel nudge. | `tst_preference_documents::pathsMoveByWholePixels` |
| `pane_snap_transform` | Rotate a 20×11 layer by 90° and drag a transform corner between pixels. | Every corner is on a whole pixel. | `tst_preference_documents::transformsLandOnPixels` |
| `pane_snap_priority` | Snap a point near a guide at 10.5 with the pixel grid on. | x is 10.5 and y is whole. | `tst_preference_documents::snapTargetsWinOverThePixelGrid` |
| `pane_image_previews` | Save as PSD with Always Save, then Never Save. | Resource 1036 is present, then absent. | `tst_preference_documents::previewsFollowTheSetting` |
| `pane_image_previews_ask` | Save As with the Thumbnail option cleared, then set, then Save. | Absent, present, present. | `tst_preference_documents::saveAsAsksForAThumbnail` |
| `pane_image_previews_current` | Save an edited document that holds an old thumbnail. | The thumbnail decodes to the new colour at 160×80. | `pictura-app::a_saved_thumbnail_shows_the_new_image`, `pictura-codec::a_thumbnail_replaces_the_stored_one` |
| `pane_image_previews_repair` | Load a file with `imagePreviews = 7`. | It reads 2. | `pictura-app::pane_settings_are_normalized` |
