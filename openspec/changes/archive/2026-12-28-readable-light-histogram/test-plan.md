# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `hist_theme_contrast` | Plot Colors, then Red with Show Channels In Color off, in each theme | Every bar has at least 3:1 contrast against the background | `tst_histogram_panel::plotsStandOutInEveryTheme` |
| `hist_theme_preview` | Draw an original and an adjusted histogram together in each theme | The original is visible and fainter than the adjusted one | `tst_histogram_panel::plotsStandOutInEveryTheme` |
| `raw_dialog_histogram_contrast` | Show an image with one level per channel in each theme | Red, green and blue have at least 3:1 contrast against the background | `tst_acr_controls::histogramStandsOutInEveryTheme` |
| `raw_dialog_histogram_overlap` | Show a gray image in each theme | The shared bar is lighter than each channel on dark plots and darker on light ones | `tst_acr_controls::histogramStandsOutInEveryTheme` |
| Appearance across themes | Open Pictura Raw and the Histogram panel on a photo in Light, Sand, Flamingo and Dark | The channels are easy to tell apart and Dark looks as before | manual: visual balance needs a person to judge |
