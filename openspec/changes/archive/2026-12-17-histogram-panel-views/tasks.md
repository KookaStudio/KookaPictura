# Tasks

## 1. Regression coverage

- [x] 1.1 Write the Rust cases in `histogram/tests.rs` named in the test plan (binning, statistics, sources, cache levels, high-depth, job supersession).
- [x] 1.2 Write the Qt cases in `tst_histogram_panel.cpp` named in the test plan, and retire `allChannelsIsDefaultWithRgbOverlay` and `singleChannelDropsToItsCurve` with the removed requirement.
- [x] 1.3 Move `tst_present_cache::panelsUseTileCrops` from the 512×512 rescale to the cache-level rule, and make `tst_edit_refresh` read 64-bit bins and wait for the read an undo starts.

## 2. Rust histogram bridge

- [x] 2.1 Add `histogram/compute.rs` and `histogram/stats.rs`: u8/u16/f32 binning, luma, the RGB composite, extra channels, non-finite clipping, and statistics on the 0–255 scale.
- [x] 2.2 Add `histogram/source.rs`: Entire Image, Selected Layer, and Adjustment Composite scopes, and move the stack-below walk out of `threshold_histogram.rs` as `stack_through`.
- [x] 2.3 Expose `pictura_render::native_composite_samples` for the uncached 16/32-bit read.
- [x] 2.4 Add the `PreparedJob`-backed worker and the bridge functions `histogram_start`, `histogram_take`, `histogram_stats`, and `histogram_set_delay_for_test`. Regenerate `verb_manifest.tsv`.

## 3. Qt panel

- [x] 3.1 Move `HistogramView` into `panels/histogram_view.{h,cpp}` (the Threshold dialog keeps using it) and add opt-in hover, range drag, double-click, and the range band.
- [x] 3.2 Add `panels/histogram_stats_block.{h,cpp}` with locale-formatted read-outs.
- [x] 3.3 Rebuild `HistogramPanel`: views, panel-menu hook, Channel and Source menus, Show Statistics, Show Channels In Color, cache warning, Uncached Refresh, polling, and All Channels plots.
- [x] 3.4 Register the new sources in `cmake/sources/*.cmake`. New strings are marked with `tr()`; the catalogs refresh through `scripts/update-translations.py`.

## 4. Trackers

- [x] 4.1 Update PARITY P-PAN-08, ROADMAP #515, and parity gap PAN-7. The adjustment preview and converted CMYK/Lab plates remain, each linked to a follow-up issue.

## 5. Build and verify

- [x] 5.1 Build once, run the new Rust and Qt cases, then `scripts/verify-fast.sh`.
- [x] 5.2 Archive the change with `openspec archive histogram-panel-views`.
