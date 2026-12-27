# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| Bounded repair | Populate every level, edit pixels and repair a small region, then compare with a new frame | All bytes match at each level | `pictura-render::bounded_repair_matches_every_level` |
| Clipped damage | Refresh across an edge with cold and populated tiles and take damage twice | Only the clipped edit, then empty | `pictura-render::clipped_damage_is_consumed_once`, `pictura-app::refresh_reports_only_the_clipped_change` |
| Solo coverage | Rebuild with a disabled mask and inspect each mask level | Opaque stored values at every scale | `pictura-render::solo_rebuild_folds_stored_coverage` |
| Rebuild invalidations | Rebuild with live state and a missing solo target, then idle | Only active state reported and revisions advanced | `pictura-render::rebuild_reports_live_state` |
| Stroke display lifecycle | Sample once, finish the stroke and restore the prior document, then exercise history undo | The first dab persists through commit and the original pixels return | `pictura-render::first_dab_commit_and_restore`, `pictura-app::paint_commit_undo_restores_the_prior_pixels` |
