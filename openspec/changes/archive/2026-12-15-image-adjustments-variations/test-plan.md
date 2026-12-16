# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `variations_menu_depth` | Inspect `Image > Adjustments > Variations…` at 8, 16, and 32 bpc; check the command catalogue enablement row | Entry has an ellipsis, is enabled at 8 bpc, disabled at 16 and 32 bpc | `tst_variations::menuAndDepthAvailability`, `pictura-script::variations_requires_eight_bit` |
| `variations_modes` | Convert an 8-bpc document through RGB, CMYK, Lab, Grayscale, Bitmap, and Indexed; refresh the menu | Enabled in RGB/CMYK/Lab/Grayscale; disabled in Bitmap/Indexed | `tst_variations::enabledInEightBitModes` |
| `variations_not_smart` | Select a Smart Object; inspect Image, Layer, and Adjustments-panel entries | Variations disabled on the Smart Object; no adjustment-layer or panel entry | `tst_variations::disabledOnSmartObjectAndNoLayerEntry` |
| `variations_identity_alpha` | Apply zero Variations and non-zero Variations to RGBA buffers | Zero is bit-exact identity; alpha is bit-identical | `pictura-adjust::variations_identity_alpha_validation` |
| `variations_color_bands` | Apply color shifts to neutral pixels and a red shift to dark/mid/light pixels | Directional channel moves; each band affects its luminance region most | `pictura-adjust::variations_color_shifts_and_bands` |
| `variations_lightness_saturation` | Apply Lighter/Darker, saturation extremes, and a color shift in Grayscale mode | Lightness raises/lowers all channels; saturation -100 is gray and positive increases spread; Grayscale ignores color but applies lightness | `pictura-adjust::variations_lightness_saturation_and_grayscale` |
| `variations_validation_native` | Pass invalid values to `apply`; call `apply_native` with Variations on a depth-16 store | `InvalidParams` and unchanged buffer; `Unsupported` and unchanged store | `pictura-adjust::variations_validation_and_native_refusal` |
| `variations_dialog_preview_cancel` | Open dialog, click More Red, toggle Preview off/on, cancel | Preview changes canvas; toggling off restores; cancel restores exactly with no history | `tst_variations::previewAndCancelRestores` |
| `variations_apply_selection_undo` | Select a region, open dialog, click More Red, OK, then undo | Only selection changes; one `Variations` state; undo restores | `tst_variations::appliesWithinSelectionAsOneState` |
| `variations_fine_coarse` | Click More Red with Fine–Coarse at 1, reset, click with slider at 10 | Coarse click produces a larger pixel change than fine | `tst_variations::fineCoarseScalesStep` |
| `variations_saturation_mode` | Select Saturation; check labels and disabled color buttons; click Less Saturated then More Saturated | Labels swap, color buttons disabled, channel spread decreases then increases | `tst_variations::saturationModeChangesSaturation` |
| `variations_thumbnails_clipping` | Click More Red; compare Original/Current Pick thumbnails; enable Show Clipping on a clipping image | Current Pick changes, Original stays, Show Clipping changes thumbnail pixels | `tst_variations::thumbnailsUpdateAndShowClipping` |
