# Test Plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| [sfw_keep_slice_options] | Set JPEG and PNG-24 separately, select both, then edit JPEG quality. | JPEG quality changes and PNG-24 options remain intact. | tst_save_for_web::multiSliceControlPreservesOtherOptions |
| [sfw_edit_selected_palettes] | Select separate indexed slices, load a palette, then edit a swatch and export. | Each slice uses the palette edits and retains its own pixel layout. | tst_save_for_web::paletteEditsApplyToSelectedSlices |
| [sfw_share_export_folder] | Export two subsets with matching custom names to separate pages in one directory. | The pages refer to distinct files and the first image is preserved. | tst_save_for_web::selectedExportsKeepStableNames |
| [sfw_decline_replacement] | Pre-create one slice asset and decline replacement. | The existing bytes stay intact and no other assets or page are written. | tst_save_for_web::declinedOverwriteKeepsFiles |
