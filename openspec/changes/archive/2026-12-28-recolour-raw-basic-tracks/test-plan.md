# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `raw_dialog_basic_track_colours` | Open the Basic tab for a filter and for a raw file and look at both ends of the colour and tone tracks | Dark blue to yellow, vivid green to magenta, black to white, mid gray to white | `tst_acr_controls::basicTrackColours` |
| `raw_dialog_dashed_tracks` | Look at Contrast and Clarity | Plain dark gray, then dashes that strengthen to full black and white | `tst_acr_controls::contrastTracksEndInDashes` |
| `raw_dialog_spectrum_tracks` | Look at Vibrance and Saturation | Mid gray, then red through magenta | `tst_acr_controls::saturationTracksEndInSpectrum` |
| `raw_dialog_untinted_tracks` | Move each Basic slider from its minimum to its maximum | Track colours stay the same | `tst_acr_controls::basicTracksIgnoreValue` |
| `raw_dialog_tracks_against_panel` | Open the Basic tab in each theme | Both ends of every track differ from the panel | `tst_acr_controls::selectedTabStandsOutInEveryTheme` |
| Appearance across themes | Open the Basic tab in Dark, Light and Business Class | The dark, gray, white and saturated tracks are easy to tell apart | manual: visual balance needs a person to judge |
