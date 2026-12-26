| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| Keyboard navigation between adjustment and mask | Keyboard navigation between adjustment and mask | One checked header and correct controls on the same target | `tst_adjustment_properties::keyboardSwitchesCommitLevels` |
| Separate vector and pixel masks | Separate vector and pixel masks | One checked header and correct controls on the same target | `tst_adjustment_properties::separateMaskSwitches` |
| Layers controls the active page | Layers controls the active page | One checked header and correct controls on the same target | `tst_adjustment_properties::followsLayerThumbnails` |
| lmk_props | Exercise maskSectionAppearsForAMaskedLayer | Correct page, command availability and edit state | `tst_properties_panel::maskSectionAppearsForAMaskedLayer` |
| lmk_props_absent | Exercise maskSectionAppearsForAMaskedLayer | Correct page, command availability and edit state | `tst_properties_panel::maskSectionAppearsForAMaskedLayer` |
| lmk_props_delete | Exercise maskSectionAppearsForAMaskedLayer | Correct page, command availability and edit state | `tst_properties_panel::maskSectionAppearsForAMaskedLayer` |
| lmk_props_refine | Exercise maskDensityFeatherAndInvertEdit | Correct page, command availability and edit state | `tst_properties_panel::maskDensityFeatherAndInvertEdit` |
| lmk_props_invert | Exercise maskDensityFeatherAndInvertEdit | Correct page, command availability and edit state | `tst_properties_panel::maskDensityFeatherAndInvertEdit` |
| ppl_header | Exercise pixelLayerHeaderAndTabs | Correct page, command availability and edit state | `tst_properties_panel::pixelLayerHeaderAndTabs` |
| ppl_mask_tab | Exercise pixelLayerHeaderAndTabs | Correct page, command availability and edit state | `tst_properties_panel::pixelLayerHeaderAndTabs` |
| ppl_summary | Exercise nonPixelLayerKeepsSummary | Correct page, command availability and edit state | `tst_properties_panel::nonPixelLayerKeepsSummary` |
| documentSectionsAndActions | Open Document | Canvas, Rulers and Grids, Guides and Quick Actions appear | `tst_properties_document_pixel::documentSectionsAndActions` |
| pixelSectionsAndActions | Select a pixel layer | Transform, Align and Distribute and Quick Actions appear | `tst_properties_document_pixel::pixelSectionsAndActions` |
| compactAdjustmentPages | Inspect all 16 adjustment pages at 280 px | The compact editors fit and preserve their settings | `tst_properties_content::compactAdjustmentPages` |
| coloredTracks | Inspect Hue, Color Balance, Black and White and Channel Mixer | The tracks show contextual colors | `tst_properties_content::coloredTracks` |
| tonalEditors | Check Levels edge bins on a compact histogram. Edit Levels, Curves and Threshold | Both endpoint peaks are visible. Threshold places the lower-layer histogram above the slider and synchronized value field. Compact tonal controls update the document. | `tst_properties_content::tonalEditors`, `tst_properties_panel::thresholdHistogramShowsLowerLayers` |
| gradientMapEditing | Edit and reverse a gradient | The gradient updates and unsupported Dither has a disabled tooltip | `tst_properties_content::gradientMapEditing` |
| emptyMaskCreation | Open Masks on an unmasked layer and add a mask | Refinements activate only with a mask and the footer stays outside the scroller | `tst_adjustment_properties::emptyMaskCreation` |
| shapePathControls | Switch from Selective Color to a shape with a pixel mask at 280 × 350 | Fields, sliders and refine buttons have separate, unclipped bounds inside the viewport. Shape Path has a thumbnail and protected geometry with a separate pixel mask | `tst_adjustment_properties::shapePathControls`, `tst_adjustment_properties::firstShapeAfterAdjustment` |
| selectedBackground | Select a Background, then deselect all layers | Both show Document, with Canvas controls | `tst_properties_document_pixel::selectedBackgroundShowsDocument`, `tst_properties_document_pixel::documentSectionsAndActions` |
| vectorCoverage | Load Hide All and a half-density vector mask | Existing selection replaced by effective coverage | `tst_adjustment_properties::loadVectorCoverage` |
| currentPathMask | Add a vector mask from a square Work Path and a saved path | Properties opens Vector Mask and preserves the outline | `tst_adjustment_properties::addVectorUsesCurrentPath`, `tst_layers_mask_commands::currentPathUsesTheSelectedSavedPath` |
| maskAvailability | Open a mask editor and select two layers | Unsupported mask commands stay disabled | `tst_adjustment_properties::multiSelectionDisablesRefinement` |
| maskColorRange | Sample a white canvas with a live selection. Cancel, switch to content or a co-selected vector mask, then apply and undo. Switch the open sampler between Select and Properties in both directions. | Only acceptance on the original mask writes coverage, with one undo step and unchanged selection. | `tst_adjustment_properties::maskColorRange`, `tst_adjustment_properties::maskColorRangeRejectsVectorTarget`, `tst_adjustment_properties::colorRangeDestination` |
