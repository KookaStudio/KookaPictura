# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `raw_develop_neutral_grey` | Develop a uniform 0.18 pro-photo camera grey at as-shot white balance. | Output encodes sRGB 0.18 within tolerance. | `pictura-codec::neutral_grey_develops_to_srgb_grey` |
| `raw_develop_white_balance` | Develop the same grey at 3000 K and 9000 K. | 9000 K is redder. | `pictura-codec::warmer_temperature_is_redder` |
| `raw_develop_baseline_exposure` | Develop uniform 0.1 and 0.8 greys with BaselineExposure 0 and 1. | 0.1 becomes 0.2; 0.8 clips to white. | `pictura-codec::baseline_exposure_scales_linear_light` |
| `raw_develop_baseline_before_clip` | Apply a negative Exposure to a camera whose baseline would clip above white. | Highlight separation survives before the clip. | `pictura-app::negative_exposure_recovers_clipped_highlights` |
| `raw_develop_profile_tone_curve` | Develop a 0.5 camera grey with ProfileToneCurve 0.5→0.25. | Output encodes linear 0.25 in sRGB. | `pictura-codec::profile_tone_curve_maps_linear_pro_photo` |
| `raw_develop_profile_tone_curve_tag` | Put FLOAT pairs in DNG IFD0 tag 50940 and read the DNG. | Decoded colour tags expose the same pairs. | `pictura-codec::color_tags_are_reported` |
| `raw_develop_default_crop` | Develop a camera with DefaultCropOrigin/Size. | Output size and top-left pixel follow the crop. | `pictura-codec::default_crop_is_applied` |
| `raw_develop_orientation` | Develop marked images with orientations 1–8. | Sizes and marked pixel follow the TIFF orientation table. | `pictura-codec::orientation_rotates_and_mirrors` |
| `light_tone_bands_preserve_black` | Render a grey ramp with Highlights -33, Shadows 28, Whites 0, Blacks -19. | Pure black stays zero, lower midtone rises, upper tone falls. | `pictura-adjust::tone_bands_do_not_wash_black_or_highlights` |
| `raw_dialog_header_names_file_and_layer` | Open the dialog for a named document/layer and via a raw open of `shot.dng`. | Window title contains both filename and layer name. | `tst_acr_dialog::headerNamesFilenameAndLayer`, `tst_raw_open::rawDialogShowsPhotoInfo` |
| `raw_dialog_initial_size` | Compute the requested size for a large main window and a small screen, then construct the dialog. | About 90% height, proportional width, fits screen and resizes. | `tst_acr_dialog::initialSizeFollowsMainWindowAndFitsScreen` |
| `raw_dialog_toolbar` | Inspect toolbar buttons, use Zoom/Hand/Color Sampler and a raw White Balance click. | Working tools are enabled and act; unsupported tools and rotate are disabled with gap tooltips. | `tst_acr_dialog::toolbarExposesToolsAndDisablesGaps`, `tst_acr_dialog::zoomHandSamplerAndWhiteBalanceToolsActOnPreview` |
| `raw_dialog_presets_snapshots` | Apply Punch, save a snapshot, apply Default, restore the snapshot. | Settings text and the Contrast control follow each change. | `tst_acr_dialog::presetsApplyAndSnapshotsRestore` |
| `raw_dialog_tab_strip` | Open the dialog and inspect the tab strip. | Ten icon tabs include Presets and Snapshots. | `tst_acr_dialog::dialogShowsEveryTab` |
| `raw_dialog_panel_scroll` | Construct the dialog and locate the panel scroll area. | The stack sits inside `acrPanelScroll`. | `tst_acr_dialog::initialSizeFollowsMainWindowAndFitsScreen` |
