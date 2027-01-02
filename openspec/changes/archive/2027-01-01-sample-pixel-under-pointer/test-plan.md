# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `pps_eyedropper` | At 100% and 800%, click and drag the Eyedropper to several positions inside a pixel with Point Sample and 3 by 3 Average. | The foreground equals the Info panel readout for that pixel. | `tst_eyedropper::samplesThePixelUnderThePointer` |
| `pps_edge` | At 800%, click in the last half pixel at the right and bottom edges, then just outside. | The last pixel is sampled; outside changes nothing. | `tst_eyedropper::lastHalfPixelSamplesTheLastPixel` |
| `pps_alt` | At 800%, Alt-click past a pixel's middle with each eligible painting tool and the Mixer Brush. | The color comes from the pixel under the pointer. | `tst_eyedropper::paintToolsSampleThePixelUnderThePointer` |
| `pps_hud` | At 800%, open the HUD color picker and hold Alt over the last red pixel, then the first white one. | The candidate is red, then white. | `tst_color_picker::hudAltSamplesThePixelUnderThePointer` |
| `pps_dialogs` | Sample past a pixel's middle from the Color Picker, Color Range, Replace Color and Hue/Saturation. | Each samples the pixel under the pointer. | `tst_eyedropper::pickerSamplesThePixelUnderThePointer`, `tst_color_range::samplesThePixelUnderThePointer`, `tst_replace_color::samplesThePixelUnderThePointer`, `tst_hue_saturation_controls::samplesThePixelUnderThePointer` |
| `pps_source` | Alt-click past a pixel's middle with the Clone Stamp and Healing Brush, then paint. Move the pointer inside one pixel with the overlay shown. | The offset joins the two pixels; the overlay stays still. | `tst_eyedropper::sourcePointsUseThePixelUnderThePointer`, `tst_clone_source_overlay::previewStaysWithinAPixel` |
| `pps_note` | Click past a pixel's middle with the Note and Count tools. | Each mark is at the nearest corner. | `tst_eyedropper::noteKeepsTheNearestCorner` |
| `pps_marker` | At 3200%, place a sampler past a pixel's middle, click beside its crosshair, then drag it into the last half pixel. | It is on the clicked pixel, no second sampler appears, and it ends on the last pixel. | `tst_eyedropper::samplerLandsOnTheClickedPixel` |
| `pps_crosshair` | At 1600%, place a sampler near a pixel's corner. | The crosshair crosses at the pixel's middle. | `tst_eyedropper::samplerCrosshairIsCentred` |
