| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| Replace a document with pending save options | Stage profile, raster, Save As, transient and GIF choices then replace the document | All choices clear | `pictura-app::replacement_clears_outgoing_state` |
| Retain preferences while clearing previews | Seed a pending placement, move origin, selection cache and remembered filter. Compare Revert teardown and full replacement with native history entries | Placement, origin and cache clear while the filter survives. Native history survives only Revert | `pictura-app::replacement_preserves_filter_and_clears_preview_caches`, `pictura-app::native_pixels_follow_history_across_revert_and_replacement` |
