# Test plan

Rust cases live in `crates/pictura-app/src/cxxqt_object/image_adjust/histogram/tests.rs`;
Qt cases in `crates/pictura-app/cpp/tests/tst_histogram_panel.cpp` unless named
otherwise.

| Scenario | Steps | Expected result | Coverage |
|---|---|---|---|
| hist_compact_default | Open a 16×16 RGB document and bind the panel. | Compact View, one plot, controls and statistics hidden. | `tst_histogram_panel::compactViewIsDefault` |
| hist_expanded_controls | Choose Expanded View from the panel-menu hook. | Channel menu, refresh button, statistics block visible. | `tst_histogram_panel::expandedViewShowsControls` |
| hist_all_channels_view | Add an alpha channel, choose All Channels View. | Topmost plot plus three plots (red, green, blue); no alpha plot. | `tst_histogram_panel::allChannelsViewStacksColorChannels` |
| hist_channel_kept_in_compact | Expanded → Green → Compact. | Compact plot is the green channel. | `tst_histogram_panel::compactViewKeepsChannel` |
| hist_rgb_channels | Expanded View on an 8-bit RGB document. | Menu lists RGB, Red, Green, Blue, Luminosity, Colors; Colors selected. | `tst_histogram_panel::rgbChannelMenu` |
| hist_gray_channels | Expanded View on a grayscale document. | Menu lists Gray only (plus extra channels); Gray selected. | `tst_histogram_panel::grayChannelMenu` |
| hist_luminosity | Bin a (200, 100, 50) fill as Luminosity. | All counts in the `rec601_luma` bin. | `pictura-app::histogram_luminosity_uses_rec601_luma` |
| hist_alpha_selectable | Fill an alpha channel with 128; select it. | Plot counts sit at level 128. | `tst_histogram_panel::alphaChannelSelectable`, `pictura-app::histogram_bins_extra_channels` |
| hist_all_channels_topmost | All Channels View, select Red. | Topmost plot becomes red; the three per-channel plots are unchanged. | `tst_histogram_panel::allChannelsMenuDrivesTopmost` |
| hist_channel_in_color | Red + Show Channels In Color, switch to Compact; toggle off. | Red hue, then neutral color. | `tst_histogram_panel::channelColorPersistsInCompact` |
| hist_stats_values | Stats of a half-0 / half-200 histogram. | Mean 100, Std Dev 100, Median 0, Pixels = total. | `pictura-app::histogram_stats_whole_channel`, `tst_histogram_panel::statisticsShowWholeChannel` |
| hist_hover_level | Hover level 200 on the plot. | Level 200, Count = pixels at 200, Percentile 100.00. | `pictura-app::histogram_stats_at_level`, `tst_histogram_panel::hoverShowsLevelStatistics` |
| hist_range_drag | Drag 220 → 10. | Level "10…220", Count and Percentile of the range. | `pictura-app::histogram_stats_range_normalizes`, `tst_histogram_panel::rangeDragNormalizes` |
| hist_range_document_scope | Drag a range, fill, then switch to a new document. | Range kept with Percentile 100 after the fill; blank on the new document. | `tst_histogram_panel::rangeClearsOnAnotherDocument` |
| hist_stats_toggle | Uncheck, then recheck Show Statistics. | Block hidden then shown; controls stay. | `tst_histogram_panel::statisticsToggle` |
| hist_stats_empty | Stats of empty bins; panel on a transparent layer source. | All zero and finite. | `pictura-app::histogram_stats_empty_is_zero` |
| hist_source_hidden_single | Expanded View, one layer; add a layer. | Source menu hidden, then visible. | `tst_histogram_panel::sourceMenuHiddenForSingleLayer` |
| hist_source_layer | Black top layer over white background; Selected Layer on the background. | Counts at 255; Entire Image counts at 0. | `pictura-app::histogram_selected_layer_source`, `tst_histogram_panel::selectedLayerSource` |
| hist_source_adjustment | Invert adjustment over white with a top layer; Adjustment Composite. | Counts at 0; top layer excluded; entry disabled off an adjustment layer. | `pictura-app::histogram_adjustment_composite_source`, `tst_histogram_panel::adjustmentCompositeSource` |
| hist_source_follows_selection | Selected Layer, then select the background row in the Layers panel; Adjustment Composite, then select a pixel layer. | Re-reads the new layer; entry disables and falls back to Entire Image. | `tst_histogram_panel::sourceFollowsLayerSelection` |
| hist_compact_entire_image | Selected Layer in Expanded View, then Compact View, then Expanded View. | Compact re-reads the Entire Image; Expanded restores Selected Layer. | `tst_histogram_panel::compactViewReadsEntireImage` |
| hist_cache_level_bound | Cache Levels 2, 1024×1024 document. | Cache Level 2, warning visible, pixels = 512². | `tst_histogram_panel::cacheLevelRespectsPreference` |
| hist_cache_quarter | Cached bins at levels 1, 2, 3 of a 64×64 document. | 4096, 1024, 256 pixels. | `pictura-app::histogram_cache_levels_quarter_pixels` |
| hist_uncached_paths | From a cached state, trigger each of the four refresh paths. | Each lands Cache Level 1, hides the warning, counts every pixel. | `tst_histogram_panel::uncachedRefreshPaths` |
| hist_refresh_async | Hold the worker with the test delay, start twice. | First ticket yields nothing, second result lands. | `pictura-app::histogram_job_supersedes_older_ticket`, `tst_histogram_panel::refreshRunsOnWorker` |
| hist_edit_restores_warning | Uncached refresh on a large document, then fill. | Cached level again, warning visible. | `tst_histogram_panel::editReturnsToCache` |
| hist_16bit_precision | 16-bit samples 32768 / 32769, uncached. | 65,536 levels, precise Mean, one shared display level. | `pictura-app::histogram_sixteen_bit_keeps_precision` |
| hist_32bit_mapping | 32-bit 0.25 with exposure +1, gamma 1; and values above 1. | Level of 0.5; clipped values at 255. | `pictura-app::histogram_thirty_two_bit_follows_preview_mapping` |
| hist_32bit_nonfinite | 32-bit samples with NaN and +∞. | NaN at 0, +∞ at 255, finite statistics. | `pictura-app::histogram_non_finite_scene_values_are_clipped` |
| Channel selection | Select Blue in Expanded View. | Plot is the blue distribution. | `tst_histogram_panel::rgbChannelMenu` |
| Recompute on edit | Commit a stroke; undo. | Bins change after the debounce. | `tst_edit_refresh::aStrokeCommitRefreshesPanels`, `tst_edit_refresh::anUndoLeavesThePanelsToTheDebounce` |
| Sampling a large document performs no full composite | Sample the Info panel on a 4000×4000 document. | Region or tile read; no full composite. | `pictura-app::panel_reads_stay_bounded` |
| hist_bins_cache_level | Refresh on 1024×768 and 2048×1536 at the default Cache Levels. | Bins the coarsest held level unscaled; Cache Level = level + 1. | `tst_present_cache::panelsUseTileCrops` |
| Histogram refresh uses a tile level | Refresh after a region refresh. | Tile-level read; the canvas holds no full image. | `tst_present_cache::panelsUseTileCrops` |
| hist_thin_level0 | Refresh on 4096×2. | Bins level 0; Cache Level 1; no warning. | `tst_present_cache::panelsUseTileCrops` |
