# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `raw_preview_native_detail` | Open a wide DNG, enter a zoom above 400%, and wait for detail. | Native-sized geometry reaches 3200%, and a bounded detail crop arrives. | `tst_raw_open::dngPreviewUsesNativeZoomAndDetail` |
| `raw_preview_generation` | Finish a level for an obsolete request, then publish the current request. | Only the current request supplies a ready level. | `pictura-app::raw_preview_discards_superseded_detail` |
| `raw_preview_level_crops` | Develop a native level and request a crop crossing a tile boundary. | The returned crop is byte-identical to the corresponding developed pixels. | `pictura-app::raw_preview_detail_crops_native_pixels` |
