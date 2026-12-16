# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `open_cmyk_policy` | Open a tagged CMYK PSD with RGB policy Preserve, CMYK policy Off | No resource 1039, no original profile | `pictura-codec::open_cmyk_policy_off_drops_profile` |
| `open_gray_policy_by_model` | Open a Gray Gamma 1.8 Grayscale PSD with RGB Convert, Gray Preserve | Pixels unchanged, Gray Gamma 1.8 kept | `pictura-codec::open_gray_policy_preserve_over_rgb_convert` |
| `open_single_policy` | `read_psd_with_options` with only `policy` Off on a tagged Grayscale PSD | Profile dropped | `pictura-codec::open_single_policy_applies_to_gray` |
| `gray_open_preserve` | Open a Gray Gamma 1.8 Grayscale PSD with Gray Preserve | Values unchanged; profile and 1039 are Gray Gamma 1.8 | `pictura-codec::gray_open_preserve_keeps_profile` |
| `gray_open_convert` | Open the same file with Gray Convert, working Gray Gamma 2.2 | Values = lcms2 conversion ±1; tagged 2.2; original 1.8 | `pictura-codec::gray_open_convert_matches_lcms2` |
| `gray_open_convert_16` | Open a 16-bit tagged Grayscale PSD with Gray Convert | Native 16-bit samples = 16-bit lcms2 conversion ±1 level | `pictura-codec::gray_open_convert_16_converts_native` |
| `gray_open_off` | Open the tagged Grayscale PSD with Gray Off | Values unchanged; no 1039; no profile | `pictura-codec::gray_open_off_drops_profile` |
| `gray_open_untagged` | Open an untagged Grayscale PSD with Gray Convert | Values unchanged; untagged | `pictura-codec::gray_open_untagged_stays_untagged` |
| `gray_open_jpeg2000` | Open a tagged gray JPEG 2000 with Gray Convert in the app open path | Grayscale, tagged working Gray, values = lcms2 ±1 | `pictura-app::jpeg2000_gray_convert_stays_grayscale` |
| `gray_open_raster` | Open a Gray Gamma 1.8-tagged gray JPEG with Gray Preserve | RGB pixels = lcms2 Gray 1.8 → sRGB ±1; original profile 1.8 | `pictura-app::gray_tagged_raster_converts_to_srgb` |
| `spot_plate_dot_gain` | Preview a 50% black plate with Dot Gain 30% and 10% | 30% darker; 0/255 unchanged; samples identical | `pictura-codec::dot_gain_darkens_plate_preview` |
| `spot_identity_default` | Preview a plate document with no registered Spot | Equals the undotted preview | `pictura-codec::unregistered_spot_preview_is_identity` |
| `spot_pdf_duotone` | Build the Duotone lookup with Dot Gain 30% and 10% | Mid-tone previews differ, 30% darker; ink amounts equal | `pictura-codec::pdf_duotone_preview_follows_dot_gain` |
| `spot_gray_registered` | Accept Color Settings with Gray Gamma 1.8 and Dot Gain 30% | Registered Gray and Spot match | `tst_color_settings::grayAndSpotRegistered` |
| Grayscale is a rounded luma | Library convert of `(10, 200, 30)` with no working Gray | One channel, value 124 | `pictura-render::grayscale_is_rounded_rec601_luma_on_layers_and_composite` |
| `mode_gray_working` | Convert RGB to Grayscale with working Gray Gamma 2.2 at 8 and 16 bits | Values = lcms2 ±1; tagged 2.2 | `pictura-render::grayscale_uses_working_gray_profile` |
| `mode_gray_app` | Image > Mode > Grayscale in the app with working Gray Gamma 1.8; undo | Differs from luma, = lcms2 ±1; undo restores RGB | `tst_image_mode::grayscaleUsesWorkingGray` |
| `mode_gray_to_rgb` | Convert a Gray Gamma 1.8 document to RGB with a working Gray | RGB = lcms2 Gray 1.8 → sRGB ±1; untagged | `pictura-render::gray_to_rgb_converts_through_profile` |
| A CMYK conversion uses the working profile | Convert RGB to CMYK with the coated working profile | lcms2 planes; 1039 tagged | `pictura-render::mode_profile_uses_working_cmyk` |
| A CMYK conversion without a working profile uses the fallback | Library convert to CMYK without profile | Profile-free black generation | `pictura-render::mode_profile_falls_back` |
| A CMYK conversion saves as CMYK | Write and re-read a converted CMYK document | Header CMYK, planes equal | `pictura-render::mode_profile_round_trip` |
| Convert transforms the pixels | Convert a patch with Perceptual + BPC | lcms2 reference ±1 | `pictura-codec::convert_options_match_lcms2` |
| Convert preserves appearance and tags the destination | sRGB → Adobe RGB, displayed | Display close; 1039 Adobe RGB | `pictura-codec::convert_srgb_to_adobe_matches_lcms2` |
| Dither changes only 8-bit output | Dither on/off at 8 and 16 bits | 8-bit differs deterministically; 16-bit equal | `pictura-codec::convert_options_dither_is_8bit_only` |
| Flatten leaves one Background | Convert with Flatten on a layered document | One Background | `pictura-render::convert_flatten_leaves_one_background` |
| A non-RGB document is refused | Convert a CMYK document; convert a Grayscale document to an RGB profile | False, unchanged | `pictura-codec::convert_refuses_non_rgb`, `pictura-codec::convert_gray_refuses_rgb_destination` |
| A source-mode native store is left alone | Convert a 16-bit layered CMYK-read document | CMYK store untouched | `pictura-codec::convert_does_not_reinterpret_native_cmyk_layers_as_rgb` |
| `gray_assign` | Assign sGray to a Grayscale document; undo | Pixels unchanged; sGray tagged; undo restores | `pictura-codec::assign_gray_profile_keeps_pixels`, `tst_profile_dialog::grayAssignUndo` |
| `gray_convert` | Convert a Gray Gamma 2.2 document to Gray Gamma 1.8 | Composite and layer = lcms2 ±1; tagged 1.8 | `pictura-codec::convert_gray_document_matches_lcms2` |
| `gray_profile_dialog` | Open both dialogs on a Grayscale document | Enabled; Gray profiles only; Assign adds Don't Color Manage | `tst_profile_dialog::grayProfileChoices` |
| `gray_convert_preview` | Preview a Gray conversion then cancel | Canvas showed converted pixels; document unchanged after cancel | `tst_profile_dialog::grayConvertPreviewCancel` |
| `gray_display_profile` | Display a Gray Gamma 1.8 mid-gray document | Shown = lcms2 1.8 → sRGB ±1; stored unchanged | `pictura-codec::gray_display_uses_document_profile` |
| `gray_display_working` | Display an untagged Grayscale document with and without a registered working Gray | Mapped with registration; identity without | `pictura-codec::gray_display_uses_registered_working_gray` |
| `gray_display_flat` | Convert a one-layer document to Grayscale with Gray Gamma 1.8 working; display the stored one-plane composite | Shown = 1.8 → sRGB of the stored gray ±1 | `pictura-render::mode_converted_gray_displays_through_its_profile`, `pictura-codec::gray_display_maps_a_flat_gray_plane` |
| `gray_display_not_output` | Convert a Gray Gamma 1.8 buffer with the file sRGB path and with the display path | File path leaves the stored gray; display path maps it | `pictura-codec::file_srgb_leaves_gray_samples` |
| `probe_gray_match` | Probe a Grayscale PSD tagged with the working Gray | No mismatch | `pictura-app::probe_gray_working_is_not_mismatch` |
| `probe_gray_mismatch` | Probe a Gray Gamma 1.8 PSD with working Gray Gamma 2.2 | Mismatch naming Gray Gamma 1.8 | `pictura-app::probe_gray_other_is_mismatch` |
| Gray display on a real monitor | Open a Gray Gamma 1.8 file, compare against Photoshop CS6 side by side | Similar tone; shadows lighter than raw | manual: perceptual CS6 comparison needs a calibrated monitor and Photoshop |
