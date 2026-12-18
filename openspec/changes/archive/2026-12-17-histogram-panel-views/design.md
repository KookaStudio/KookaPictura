# Design

## Context

The working model is 8-bit. A 16-bit or 32-bit document keeps its layers'
native samples, and the retained source planes, at the recorded depth
(`Document::authoritative_plane`, `composite_native`, `hdr_scene_region`). The
canvas display is a tile pyramid in display space (`cxxqt_object/tiles.rs`). The
panel currently reads that pyramid's coarsest level as a `QImage` and rescales
it to fit 512×512.

## Decisions

### Binning moves to Rust

The bridge module is `crates/pictura-app/src/cxxqt_object/image_adjust/histogram/`:

- `compute.rs` contains the pure functions, tested with std `#[test]`.
  - `Bins { per_channel: Vec<Vec<u64>>, levels: usize, pixels: u64, cache_level: u8 }`.
    `levels` is 256, or 65,536 for an uncached 16-bit read.
  - The binning functions take samples at u8, u16, or f32. f32 samples go
    through `PreviewOptions::map`, are clamped to [0, 1], and land in 256 bins.
    A non-finite value is treated as clipped: NaN counts as 0 and +∞ as 1. No
    non-finite value can reach the statistics.
  - A pixel with zero alpha is skipped. Its alpha weight is not used.
  - Luminosity is `rec601_luma`, the same weighting as the Threshold histogram
    *(approximation; PAN-015 leaves the weights open)*.
- `stats.rs`: `Stats::of(bins: &[u64], levels, range: Option<(usize, usize)>)`.
  - Mean, Std Dev, and Median describe the whole channel. They are reported on
    the 0–255 scale: a 65,536-bin read divides by 257, so it keeps fractional
    precision.
  - Pixels is the number of pixels counted.
  - Level, Count, and Percentile describe the hovered level or the inclusive
    dragged range, given as display levels 0–255. Count sums the underlying
    bins.
  - Percentile is the share of pixels at or below the level. For a range it is
    the range's share *(inferred: CS6 range percentile is an open question)*;
    the two agree when the range starts at 0.
  - An empty histogram reports zeros and never divides by zero.
- `imp.rs` holds the job and the bridge functions. They are declared in the
  existing `image_adjust` bridge beside the Threshold histogram, which keeps
  the bridge-file count within its budget of 75, and they are recorded in
  `verb_manifest.tsv`. The channel list comes
  from the existing `channels_alpha_names` and `documentMode`:
  - `histogram_start(view, source, uncached) -> u64`: returns a ticket.
  - `histogram_take(view, ticket) -> Vec<u64>`: empty while the job runs or
    when the result is stale. Otherwise a header `[levels, channels, pixels,
    cache_level]` followed by channel-major bins.
  - `histogram_stats(bins, levels, first, last) -> Vec<f64>`.

### Composite channels

- The RGB composite is the sum of the red, green, and blue bins. Its Pixels is
  the pixel count, so the channel statistics are taken over `bins / 3`.
- Colors draws red, green, and blue overlaid with additive color. It reports the
  RGB composite's statistics.
- Gray is a grayscale document's composite.
- Alpha and spot channels are binned from `doc.channels`. The All Channels View
  per-channel list leaves them out (CS6 asymmetry).

### Sources

| Source | Read |
|---|---|
| Entire Image | The document composite. |
| Selected Layer | The active layer's own pixels with its mask applied. Its opacity and blend mode are ignored. |
| Adjustment Composite | The active adjustment layer composited over the layers below it, inside the same isolation boundary. |

The Adjustment Composite scope reuses the Threshold histogram's stack-below
walk. It is generalized as `stack_through(doc, path, include_self)` and moved to
`histogram/source.rs`. Threshold keeps `include_self = false`.

The Source menu is shown only in Expanded and All Channels views, and only when
`layer_count() > 1`. The Adjustment Composite entry is enabled only while the
active layer is an adjustment layer. A source that becomes unavailable falls
back to Entire Image.

### Cache levels

- CS6 cache level `k` is view-pyramid level `k − 1`. Both halve each axis with
  2×2 averaging (`region_level.rs`).
- An automatic refresh is triggered by a document change, the 120 ms panel
  timer, or a source or channel change. It reads pyramid level
  `min(coarsest available, Cache Levels − 1)`:
  - Entire Image reads the display tile pyramid, as today. It never calls
    `PictureView::image()`.
  - Selected Layer and Adjustment Composite read `composite_region_level` of
    the scoped document.
- The level is not rescaled any further. The 512×512 bound is replaced by the
  preference bound: the default of 4 gives 1/64 of the pixels.
- The reported Cache Level is `level + 1`. The Cached Data Warning is shown
  exactly when the Cache Level is above 1, so a small document whose only level
  is 0 never shows it.
- An uncached refresh composites level 0 at native depth:
  - 16-bit uses `composite_native`, exposed as `pub fn native_composite_samples`.
  - 32-bit uses `hdr_scene_region`.
  - 8-bit uses `composite_region`.
- An uncached result stays current until the next document change. That change
  starts a cached refresh, so the warning returns.

### Worker

- The job follows `PreparedJob<Bins>`. It works on a document clone, which is
  cheap because planes are `Arc`-backed, and on the `content_revision` captured
  at start. A newer start cancels the held run.
- C++ polls `histogram_take` on a 16 ms timer while a ticket is outstanding. A
  `Stale` landing is dropped: the document change that made it stale already
  schedules the panel's next refresh.
- The cached Entire Image path needs the display pyramid, which lives on the GUI
  thread. It snapshots the level with `level_snapshot` before spawning.

### Qt side

- `HistogramPanel` holds `view_`, `channel_`, `source_`, `showStats_`, and
  `showColor_`, and a `QStackedLayout` of compact and expanded content.
  - The panel-menu hook is installed with `PanelMenuHookStore::setPanelMenuHook("histogramPanel", …)`.
  - A view change keeps the channel. The first entry into Expanded or All
    Channels selects Colors (RGB) or Gray.
- The All Channels View draws the topmost `HistogramView` from the Channel menu,
  then one plot per color channel.
- `HistogramView` (moved from the panel into `panels/histogram_view.{h,cpp}`;
  the Threshold dialog keeps using it, with interaction off):
  - Pointer x maps to a display level as `floor(x · 256 / width)`.
  - A press-drag selects a range, normalized when dragged right to left.
  - Double-click emits `uncachedRefreshRequested`.
  - It draws the selected range as a translucent band.
- `HistogramStatsBlock` (`panels/histogram_stats_block.{h,cpp}`) is a two-column
  `QGridLayout` of eight read-outs. They are formatted in the system numeric
  locale, the same way the Info panel's numbers are.
- The Cached Data Warning is a `QToolButton` in the plot's top-right corner,
  showing the existing `layercomps.warning` icon, visible in every view when the
  Cache Level is above 1. The Uncached Refresh button reuses the circular-arrow
  `layers.reset` icon, so no new icon asset is needed.
- Keyboard access:
  - The panel menu and both combos take focus.
  - The refresh and warning buttons are tab stops.
  - Statistics and color are panel-menu toggles.

## Risks

- **Perf on large documents.** With Cache Levels 2, a 10k×10k document bins
  25 M pixels on an automatic refresh. This runs on the worker, and the GUI
  thread only snapshots tiles. That trade is accepted, and the preference
  controls it.
- **Converted CMYK/Lab documents.** The working model is RGB, so their channel
  menu lists RGB channels, not plates. This is recorded as a remaining divergence
  in parity gap PAN-7.
- **Test churn.** The existing 512×512 binning assertions in
  `tst_present_cache` and `tst_edit_refresh` become cache-level assertions, and
  `uiih_histogram_all_channels` is removed. These are spec changes, not
  weakened tests.
