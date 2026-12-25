| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| Keyboard navigation between adjustment and mask | Verify Levels opens on its controls, change Levels, press Space on both header buttons in turn | Accessible icons, same layer, saved parameter and one edit | `tst_adjustment_properties::keyboardSwitchesCommitLevels` |
| Separate vector and pixel masks | Switch from the Curves pixel mask to its vector mask, change companions, then delete the pixel mask | Layers retains the vector selection and one companion, Properties shows only the chosen page, and unavailable buttons disappear | `tst_adjustment_properties::separateMaskSwitches` |
| Layers controls the active page | Click Layers thumbnails and switch to an unmasked layer | The checked button and page follow selection | `tst_adjustment_properties::followsLayerThumbnails` |
