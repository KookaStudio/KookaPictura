# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| sw_cc_intrinsic_locks | Select live Type and Shape and click a swatch | Text and shape colors change with their intrinsic raster locks in place | `tst_fill_layer_editor::swatchAppliesToSelectedLayerContent` |
| sw_cc_lock_all | Enable Lock All on the live Type layer and select a different swatch | Foreground updates and the locked layer keeps its prior color | `tst_fill_layer_editor::swatchAppliesToSelectedLayerContent` |
