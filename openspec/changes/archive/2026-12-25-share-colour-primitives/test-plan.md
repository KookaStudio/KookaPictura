# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `lab_reference_white` | Convert red under each white and invert. Compare the D50 wrapper to the explicit path. | Rounded Lab is (54,81,70) or (53,80,67) respectively. D50 agrees with the wrapper and both round-trip within one level. | `pictura-color::lab_reference_white_round_trips` |
| `match_color_d65` | Measure opaque red and transfer colour between fixed chromatic source and target samples. | Mean rounds to (53,80,67) and output bytes match the prior D65 calculation. | `pictura-adjust::match_color_preserves_d65_transfer` |
| `cylindrical_models` | Round-trip magenta and mid-grey through HSL and HSV. Exercise hue wrap and near-grey selection. | Magenta gives 300°, L=0.5 and V=1. Grey has zero hue and saturation. Original bytes and band membership are preserved. | `pictura-color::cylindrical_models_preserve_rgb`, `pictura-select::a_colour_band_goes_by_hue_and_ignores_greys`, `pictura-paint::purity_desaturates` |
| `rec601_sample_scale` | Evaluate primaries and greys at unit and byte scales in both precisions. Compare core byte rounding at blue levels 249, 250 and 251. | Red yields approximately 0.299 or 76.245 before rounding and 76 as a byte. Greys remain unchanged. Blue samples round to 28, 29 and 29. | `pictura-color::rec601_preserves_sample_scale`, `pictura-core::rec601_rounds_byte_samples`, `pictura-filters::weights_sum_to_one_and_mix_channels` |
