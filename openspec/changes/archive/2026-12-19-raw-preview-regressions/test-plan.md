# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `raw_straighten_reference` | Draw horizontal and slanted reference lines. | Zero and signed leveling corrections. | `tst_acr_dialog::straightenFollowsReferenceLine` |
| `raw_crop_composition` | Crop the image twice using the visible preview. | Second gesture stays inside the first crop. | `tst_acr_dialog::secondCropUsesVisibleFrame` |
| `raw_local_geometry_alignment` | Apply a local brush on a rotated and cropped raster preview. | The brightened pixel remains at the preview location on commit. | `pictura-render::destructive_local_adjustment_matches_transformed_preview` |
| `raw_filter_geometry_once` | Apply a Smart Filter crop and confirm the stored settings again. Rotate and crop a selected area on a separate first apply. | Canvas geometry is applied once. The new filter mask follows the selected pixels. | `pictura-render::smart_filter_commits_geometry_once`, `pictura-render::smart_filter_mask_follows_raw_geometry` |
| `dng_rewrite_multiple_primary_previews` | Update a DNG with two primary JPEGs and one alternate rendering. | Primary samples change and alternate bytes remain unchanged. | `pictura-codec::rewrite_refreshes_every_primary_jpeg` |
