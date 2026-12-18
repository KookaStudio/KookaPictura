# Proposal

## Why

The Histogram panel draws a single 8-bit, 256-bin distribution behind a channel
combo (`histogram_panel.cpp`). It has none of the CS6 panel's views, statistics,
Source menu, cache warning, or uncached refresh. A 16-bit or 32-bit document is
binned from its 8-bit display image. Issue #515 (parity gap PAN-7) closes these
gaps against `docs/02-ui-ux/panels/histogram-panel.md` (PAN-015) and
`docs/07-color-painting/histogram-and-info.md` (CLR-004).

## What Changes

- **View modes.** The panel menu offers Compact View (the default: the histogram
  only), Expanded View, and All Channels View. The two larger views add the
  Channel menu, Source menu, Uncached Refresh button, Cached Data Warning, and
  statistics block. All Channels View adds one histogram per color channel.
  Show Statistics, Show Channels In Color, and Uncached Refresh are panel-menu
  entries.
- **CS6 channel menu.** By document mode it offers RGB, Red, Green, Blue,
  Luminosity, and Colors, or Gray, followed by the document's alpha and spot
  channels. **Breaking:** the old `All Channels` combo entry becomes `Colors`,
  and the panel opens in Compact View with no visible controls.
- **Statistics.** Mean, Std Dev, Median, Pixels, Level, Count, Percentile, and
  Cache Level are shown. Level, Count, and Percentile follow the hovered level
  or a dragged range.
- **Source menu.** Entire Image, Selected Layer, and Adjustment Composite. The
  menu is hidden for single-layer documents.
- **Cache and refresh.** Automatic refreshes read a cached pyramid level, bounded
  by the Performance preference's Cache Levels. A histogram above cache level 1
  shows the Cached Data Warning. Four paths start an uncached refresh, which runs
  on a worker thread: the button, the warning icon, double-clicking the
  histogram, and the panel-menu entry.
- **16/32-bit bins.** An uncached 16-bit histogram keeps 65,536 bins for its
  statistics. A 32-bit histogram maps scene values through the document's 32-bit
  preview exposure and gamma into 256 bins *(approximation: CS6 does not
  document 32-bit binning)*.
- **Out of scope.** The adjustment-preview overlay (original and adjusted
  histograms) is moved to a follow-up issue.

## Capabilities

### New Capabilities

- `ui/histogram-panel`: the Histogram panel's views, channel and source menus,
  statistics, cache state, and high-depth bins.

### Modified Capabilities

- `ui/info-histogram-panel`: `Histogram view` now defers to `ui/histogram-panel`.
  `Histogram All Channels` is removed, replaced by the Colors channel and the All
  Channels View. The histogram half of `Tile-based panel sampling and bounded
  histogram binning` replaces the 512×512 rescale with the cache-level bound.

## Impact

- Rust: a new `cxxqt_object/image_adjust/histogram` bridge module that computes bins and
  statistics from native-depth sources on a worker thread. It shares the
  stack-below helper with the Threshold histogram.
- C++: `panels/histogram_panel.{h,cpp}` is rebuilt around the views. The
  statistics block and the histogram plot widget move into their own files
  to stay under the size cap.
- Trackers: PARITY P-PAN-08, ROADMAP #515, and parity gap PAN-7.
