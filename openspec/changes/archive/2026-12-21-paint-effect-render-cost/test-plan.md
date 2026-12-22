# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `bc_effect_region` | Composite a styled document in bands over a clip smaller than the document and inspect the effect-build probe records | Each styled layer starts one bounded pass equal to the clip and no whole-layer pass; output stays byte-identical | `pictura-render::banded_sub_region_builds_a_bounded_effect_pass` |
| `tp_paint_async` | Start a live stroke on a view with forced async tile building and call `tiles_sync`; verify the large-document async path is not overridden by `painting()` | Missing tiles are not built synchronously while the stroke is active | `pictura-app::a_live_stroke_does_not_force_synchronous_tile_builds` |
| `pr_hist_no_source_build` | Build a view whose cached level has missing tiles and whose finer levels are stale or absent; call `level_snapshot_job`; separately prime a current finer level and verify the worker fold still returns the exact level | Without a current finer level the job is `None` and no source composite starts; with a current finer level the worker folds the exact snapshot | `pictura-app::level_snapshot_job_refuses_without_a_current_finer_level`, `pictura-app::a_cached_level_snapshot_never_builds_missing_tiles` |
