# Design

## Channel presence without materialization

`Plane::as_slice()` materializes a tiled plane into one contiguous copy and
counts the materialization. `pictura_render::channel(layer, id)` returns the
slice, so any caller using only `.is_some()` / `.is_none()` pays that copy for
a metadata question.

Add `has_channel(layer, id) -> bool` beside `channel` that scans
`layer.channels()` by id only. Use it where the caller only needs presence:

- `apply_image_native`: chooses the RGB vs grayscale id set.
- `apply_configured_auto_native`: chooses the RGB vs grayscale id set.
- `shadow_highlight::apply_native_region`: detects the grayscale id set.

Callers that read samples keep `channel()` unchanged.

## Histogram snapshot

`PictureViewRust::level_snapshot(level)` builds missing tiles synchronously
because the large-brush preview needs an exact reduced level before its first
dab. The histogram does not need that, and compositing the whole level from the
document clone on a worker contends with painting on the shared CPU pool.

Add `cached_level_snapshot(level) -> Option<PyramidLevel>` that returns the
whole level only when no tile is missing, without calling `build_now`. Add
`level_snapshot_job(level)` for the missing case: it captures the cache
snapshot and the missing level keys, and `LevelSnapshotJob::build` folds those
keys into a local copy of the cache on the histogram worker, then crops the
whole level from that copy. The live tile cache is untouched. `histogram_start`
uses the cached snapshot when present and otherwise hands the job to its
worker. No pixel behavior changes: the cached bins still read the exact
reduced level, now folded off the GUI thread when the tiles are not already
cached.
