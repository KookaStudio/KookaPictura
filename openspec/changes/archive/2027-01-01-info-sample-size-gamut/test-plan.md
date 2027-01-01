# Test Plan

`tst_info_panel` and `tst_info_before_after` drive a full main window and read
the Info panel.

| Scenario | Steps | Expected | Coverage |
| --- | --- | --- | --- |
| `iss_pointer` | Hover beside the edge of a two-color picture; set the options bar's Sample Size to 3 by 3. | The pixel's color, then the Eyedropper's 3×3 mean, without a pointer move. | `tst_info_panel::pointerAveragesOverTheSampleSize` |
| `iss_samplers` | Place two samplers near the edge; set 5 by 5, then Point Sample. | Both show their 5×5 means, then their pixels. | `tst_info_panel::samplersFollowTheSampleSize` |
| `iss_edge` | Hover a corner at 5 by 5 and 101 by 101. | The Eyedropper's color at the same point. | `tst_info_panel::pointerAveragesOverTheSampleSize`, `pictura-app::sample_box_clamps_to_the_canvas` |
| `iss_before_after` | Preview Brightness/Contrast and hover the edge at 3 by 3. | The mean before and the mean after. | `tst_info_before_after::pairsAverageOverTheSampleSize`, `pictura-app::adjustment_readout_averages_the_sampled_box` |
| `iss_section` | Preview Invert on the left half and read a 3×3 box across the section's edge. | The after value equals the one with the whole picture inverted. | `pictura-app::adjustment_readout_averages_the_sampled_box` |
| `iss_scene` | Average a 32-bit picture with values above 1 over 3×3. | The mean of the scene values. | `pictura-app::scene_mean_averages_unclamped_values` |
| `iss_match_color` | Place a sampler, open Match Color, and check Neutralize; then cancel. | The sampler reads the pointer's previewed color, then the original. | `tst_match_color::samplersFollowThePreview` |
| `iss_gamut` | Read CMYK over saturated green with the pointer and a sampler. | `!` after each value in both. | `tst_info_panel::cmykMarksOutOfGamutColors` |
| `iss_in_gamut` | Read CMYK over mid grey, and RGB over saturated green. | No `!`. | `tst_info_panel::cmykMarksOutOfGamutColors` |
| `iss_gamut_pair` | Read CMYK over saturated green and preview Vibrance at Saturation -100. | `!` on the before side only. | `tst_info_before_after::gamutMarkIsPerSide` |
| Readability | Show CMYK over an unprintable color in the pointer block and four samplers at the panel's default width, light and dark themes. | The marks are legible and not clipped. | manual: legibility on a real display is a visual judgement |
