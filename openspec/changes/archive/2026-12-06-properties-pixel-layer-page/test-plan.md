# Test plan

Covers every scenario in this change's deltas. All rows are automated; there
are no manual rows.

| Scenario | Steps | Expected result | Coverage |
|---|---|---|---|
| `ppl_header` | Select a pixel layer | Picture tab visible, Mask tab hidden, title "Pixel Layer", Transform section present | `tst_properties_panel::pixelLayerHeaderAndTabs` |
| `ppl_mask_tab` | Add a layer mask, select the Mask tab, then the picture tab | Mask controls show, then the content page returns | `tst_properties_panel::pixelLayerHeaderAndTabs` |
| `ppl_summary` | Select a group layer | Read-only summary shows; Transform section hidden | `tst_properties_panel::nonPixelLayerKeepsSummary` |
| `ppl_transform_reads` | Select a 20 x 10 pixel layer | W 20, H 10, X 0, Y 0, Angle 0 | `tst_properties_panel::pixelTransformReadsGeometry` |
| `ppl_transform_size` | With the aspect lock on, commit W 10 | Layer becomes 10 x 5, one "Transform" state | `tst_properties_panel::pixelTransformSizeAndLock` |
| `ppl_transform_position` | Commit X 4 and Y 3 | Layer rect moves to (4, 3), one state per field | `tst_properties_panel::pixelTransformPosition` |
| `ppl_transform_angle` | Commit Angle 90 on a 20 x 10 layer | Bounding rect becomes 10 x 20, one "Transform" state | `tst_properties_panel::pixelTransformAngle` |
| `ppl_transform_mirror` | Click Mirror H and Mirror V | "Flip Horizontal" and "Flip Vertical" states | `tst_properties_panel::pixelTransformMirror` |
| `ppl_align` | Select two, then three layers; click Align Left and Distribute Top | Buttons enable per count; named history states | `tst_properties_panel::pixelAlignAndDistribute` |
| `ppl_align_to` | Switch Align To Canvas and Selection | Move tool's Align To follows; enablement updates | `tst_properties_panel::pixelAlignToSharesMoveOptions` |
| `ppl_collapse` | Click each section header twice | Content hides then shows | `tst_properties_panel::pixelSectionsCollapse` |
| `pp_empty_none` | Clear the view | Header reads "No Properties" | `tst_properties_panel::plainDocumentShowsNoProperties` |
| `pp_empty_plain` | Removed: a pixel layer now shows its page instead of "No Properties" | The old No Properties behavior is gone | `tst_properties_panel::pixelLayerHeaderAndTabs` |
| `pp_no_document` | Clear the view | Header reads "No Properties" | `tst_properties_panel::plainDocumentShowsNoProperties` |
| `pp_pixel_page` | Select a pixel layer | Header reads "Pixel Layer", pixel page shown | `tst_properties_panel::pixelLayerHeaderAndTabs` |
| `pp_summary_page` | Select a group layer | Read-only summary shown | `tst_properties_panel::nonPixelLayerKeepsSummary` |
| `lmk_props` | Add a mask, select the Mask tab | Mask actions and refinement controls show | `tst_properties_panel::maskSectionAppearsForAMaskedLayer` |
| `lmk_props_absent` | A layer without a mask | No Mask tab and no section | `tst_properties_panel::maskSectionAppearsForAMaskedLayer` |
| `lmk_props_delete` | Activate Delete in the Mask section | Mask removed; Mask tab gone | `tst_properties_panel::maskSectionAppearsForAMaskedLayer` |
| `lmk_props_refine` | Commit Density 50 % and Feather 4 px | Mask stores 128 / 4, one state each | `tst_properties_panel::maskDensityFeatherAndInvertEdit` |
| `lmk_props_invert` | Activate Invert | Mask pixels invert in one state | `tst_properties_panel::maskDensityFeatherAndInvertEdit` |
| `vmk_props` | Add a vector mask, select the Mask tab | Vector Mask actions and refinement controls show | `tst_properties_panel::vectorMaskSectionAppears` |
| `vmk_props_absent` | A layer without a vector mask | No Vector Mask section | `tst_properties_panel::vectorMaskSectionAppears` |
| `vmk_props_delete` | Activate Delete in the Vector Mask section | Vector mask removed; section gone | `tst_properties_panel::vectorMaskSectionAppears` |
| `vmk_props_rasterize` | Activate Rasterize | Vector mask becomes a layer mask; section gone | `tst_properties_panel::vectorMaskSectionAppears` |
| `vmk_props_refine` | Commit Density 50 % and Feather 4 px | Vector mask stores 128 / 4, one state each | `tst_properties_panel::vectorMaskDensityAndFeatherEdit` |
