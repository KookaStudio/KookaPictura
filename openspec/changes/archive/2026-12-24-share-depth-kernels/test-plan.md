# Test plan

These regressions exercise existing native-depth requirements. This refactor adds no scenarios to the specification.

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| Native u8 equals the existing apply | Apply covered adjustments through both entry points | Identical bytes | `pictura-adjust::native_u8_equals_apply_for_every_covered_adjustment` |
| Half-step color mixing | Mix red at 50 percent on each depth and inspect alpha | Half rounds up for bytes and native fractions survive | `pictura-adjust::mixer_rounding_tracks_storage_depth` |
| Extended float identity | Apply neutral color and exposure controls to extended float samples | Values stay unchanged | `pictura-adjust::neutral_kernels_preserve_extended_samples` |
| nda_exposure_linear | Apply one stop to linear mid-gray | Linear output reaches one | `pictura-adjust::native_exposure_linear` |
| nda_posterize_native | Quantize a 16-bit ramp | Native levels survive | `pictura-adjust::native_posterize_16bit` |
| nda_bw_cm_native | Apply tint and channel weights to 16-bit data | Gray clamps before tint and low bits survive | `pictura-adjust::native_bw_channel_mixer` |
| The ImageMagick oracle is unmoved | Compare Invert and Desaturate with ImageMagick | Existing tolerances hold | `pictura-adjust::invert_matches_imagemagick`, `pictura-adjust::desaturate_matches_imagemagick` |
| A 16-bit ColorLookup keeps precision | Apply an inverted cube to 16-bit data | Output retains low bits | `pictura-adjust::depth16_color_lookup_keeps_precision` |
| Half-step Color Lookup | Map black to 128.5/255 using a constant cube through each byte API | Both stores round to 129 in f32 | `pictura-adjust::lookup_rounds_byte_ties_in_f32` |
| Gradient Map half-opacity rounding | Map (0, 0, 30) through a black-to-white gradient at 50 percent opacity | Both byte APIs produce (2, 2, 17) and preserve alpha, while float retains the fraction | `pictura-adjust::gradient_map_half_opacity_rounds_by_depth` |
