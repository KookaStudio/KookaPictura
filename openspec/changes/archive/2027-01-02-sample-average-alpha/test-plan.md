# Test Plan

| Scenario | Steps | Expected | Coverage |
| --- | --- | --- | --- |
| `ltf_eyedropper_sample` | Choose a Sample Size and a Sample scope and click. | The average of that size from that scope. | `tst_options_bars_parity::eyedropperSampleSize`, `tst_options_bars_parity::eyedropperSampleScope` |
| `ltf_eyedropper_ring` | Check Show Sampling Ring and hover the canvas. | A ring is drawn around the pointer. | `tst_options_bars_parity::eyedropperSamplingRing` |
| `ltf_eyedropper_alpha` | Click at 3 by 3 beside one-third-alpha green, opaque red and clear pixels, from Current Layer and All Layers. | The alpha-weighted mean; pure green where only green is visible. | `tst_eyedropper::averagesWeightColorByAlpha`, `pictura-app::mean_argb_weights_color_by_alpha`, `pictura-app::mean_argb_holds_the_largest_box` |
| `ltf_eyedropper_clear` | Click clear pixels that still hold blue, at Point Sample and 3 by 3. | The foreground does not change. | `tst_eyedropper::averagesWeightColorByAlpha` |
| `iss_pointer` | Hover beside the edge of a two-color picture; set 3 by 3. | The pixel's color, then the Eyedropper's mean. | `tst_info_panel::pointerAveragesOverTheSampleSize` |
| `iss_samplers` | Place two samplers near the edge; set 5 by 5, then Point Sample. | Their 5×5 means, then their pixels. | `tst_info_panel::samplersFollowTheSampleSize` |
| `iss_edge` | Hover a corner at 5 by 5 and 101 by 101. | The Eyedropper's color there. | `tst_info_panel::pointerAveragesOverTheSampleSize`, `pictura-app::sample_box_clamps_to_the_canvas` |
| `iss_before_after` | Preview an adjustment and hover the edge at 3 by 3. | The mean before and the mean after. | `tst_info_before_after::pairsAverageOverTheSampleSize`, `pictura-app::adjustment_readout_averages_the_sampled_box` |
| `iss_section` | Preview Invert on the left half and read a box across its edge. | The after value of the whole picture inverted. | `pictura-app::adjustment_readout_averages_the_sampled_box` |
| `iss_scene` | Average 32-bit values above 1. | The mean of the scene values. | `pictura-app::scene_mean_averages_unclamped_values` |
| `iss_match_color` | Place a sampler, open Match Color, check Neutralize; then cancel. | The previewed color, then the original. | `tst_match_color::samplersFollowThePreview` |
| `iss_alpha` | Read the picture of `ltf_eyedropper_alpha` with the pointer and samplers, then as a Match Color preview image; preview and apply Match Color over pixels of alpha 1; average 32-bit values beside clear ones. | The alpha-weighted mean in each; the preview reads as the applied result. | `tst_info_panel::averagesWeightColorByAlpha`, `tst_match_color::faintPixelsReadAsApplied`, `pictura-app::scene_mean_weights_color_by_alpha` |
| `iss_clear` | Read clear pixels that still hold blue, in RGB, CMYK and Total Ink. | Zero in every channel, without `!`. | `tst_info_panel::averagesWeightColorByAlpha`, `pictura-app::scene_mean_weights_color_by_alpha` |
| CS6 parity | In CS6, sample 3 by 3 beside transparency and compare. | The same values. | manual: needs Photoshop CS6; no oracle exists here |
