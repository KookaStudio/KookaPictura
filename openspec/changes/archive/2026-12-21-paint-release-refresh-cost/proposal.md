# Proposal

## Why

Issue #1944. On a 16507×16196 RGB document at 18 % zoom, a Brush stroke with a
40 px tip blocks the GUI for about 1–2 s after the mouse release before the next
stroke can start. `profile-tools.py` on the same document shows two post-commit
refresh costs on the GUI thread:

- `filter.filter.gallery`'s enabled check takes 340–460 ms. The check reaches
  `apply_image_native`, which calls `channel(layer, 1).is_some()`; `channel()`
  reads the plane through `Plane::as_slice()`, which materializes a tiled
  256 MB channel plane just to test whether green exists. A paint commit
  replaces the layer's tiled plane, so the next refresh materializes it again.
- The debounced Histogram panel refresh takes 280–540 ms. `histogram_start`
  calls `level_snapshot`, which builds missing pyramid tiles synchronously on
  the GUI thread instead of leaving the read to its worker.

## What Changes

- Filter availability checks test whether a layer channel exists without
  materializing the channel plane.
- Other existence-only channel checks (Auto Color/Tone native path and the
  native Shadows/Highlights grayscale check) use the same metadata test.
- The Histogram panel reads a cached level snapshot only when its tiles are
  already cached. When they are not and no fully cached finer level exists,
  it starts no snapshot job and keeps the previous histogram
  (`pr_hist_no_source_build`); it never builds the reduced level from the
  layer sources.

## Measured result

16507×16196 world map, `profile-tools.py --scenarios brush-40 --moves 20` and
a 5-move stroke with `PICTURA_PAINT_TIMING=1`:

| Phase after mouse release | Before | After |
|---|---|---|
| `registry filter.filter.gallery` | 463 ms | not reported (< 1 ms; `cxx_registry_refresh` 3.22 ms) |
| `cxx_frame_refresh (total)` | 468 ms | 4.71 ms |
| `cxx_histogramPanel_refresh` | 281–540 ms | 0.09–0.19 ms |
| `cxx_refreshPanels (debounced timer)` | 284–552 ms | 6.39–10.68 ms |
| `up_ms` | 61 ms | 53–63 ms |

## Not in this change

The paint dab path's per-dab tile repairs and the large-document region
composite cost stay as they are; the issue is the post-release stall that keeps
the brush unavailable after the mouse leaves the stroke.

## Capabilities

### Modified Capabilities

- `ui/command-refresh-responsiveness`: filter availability checks decide channel
  presence without materializing a tiled channel plane.
- `ui/panel-refresh-responsiveness`: the automatic histogram refresh never
  builds missing pyramid tiles on the GUI thread, so a large-document brush
  release returns to the event loop promptly.
