# Test plan

Rust cases live in `crates/pictura-app/src/cxxqt_object/image_adjust/histogram/tests.rs`;
Qt cases in `crates/pictura-app/cpp/tests/tst_histogram_panel.cpp`.

| Scenario | Steps | Expected result | Coverage |
|---|---|---|---|
| hist_rgb_channels | Expanded View on an 8-bit RGB document. | Menu lists RGB, Red, Green, Blue, Luminosity, Colors; Colors selected. | `tst_histogram_panel::rgbChannelMenu` |
| hist_gray_channels | Expanded View on a grayscale document. | Menu lists Gray only; Gray selected. | `tst_histogram_panel::grayChannelMenu` |
| hist_cmyk_channels | Convert an RGB document to CMYK, enter Expanded and All Channels views. | Menu lists Composite, Cyan, Magenta, Yellow, Black, Luminosity, Colors with Colors selected; four color-channel plots. | `tst_histogram_panel::cmykChannelMenu` |
| hist_lab_channels | Convert an RGB document to Lab, enter Expanded and All Channels views. | Menu lists Lightness, a, b with Lightness selected and no Luminosity/Colors; three color-channel plots. | `tst_histogram_panel::labChannelMenu` |
| hist_source_mode_plates | Bin CMYK and Lab documents with known source-mode planes. | Each plate histogram counts the source-mode plane values, not the working RGB values. | `pictura-app::histogram_cmyk_source_plates`, `pictura-app::histogram_lab_source_plates` |
| hist_luminosity | Bin a (200, 100, 50) fill as Luminosity. | All counts in the `rec601_luma` bin. | `pictura-app::histogram_luminosity_uses_rec601_luma` |
| hist_alpha_selectable | Fill an alpha channel with 128; select it. | Plot counts sit at level 128. | `tst_histogram_panel::alphaChannelSelectable`, `pictura-app::histogram_bins_extra_channels` |
| hist_all_channels_topmost | All Channels View, select Red. | Topmost plot becomes red; per-channel plots unchanged. | `tst_histogram_panel::allChannelsMenuDrivesTopmost` |
