# Test plan

This plan covers `fit-zoom-tile-rebuild` (#1610): the new capability
`compositing/uniform-tile-shortcuts`.

**Fixtures.** Render tests use `tests/composite_columns.rs`'s stroke documents
(sparse strokes on a full-canvas layer over a noisy or a uniform Background).
The oracle is the same region composited band by band, or reduced without the
probe, which `compositing/tile-pyramid` already checks against a whole
rebuild. App tests use `rebuild_tests.rs`'s 1100×600 documents (three levels,
odd at level 3), one with a stored composite and one layered.

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `utc_sparse` | Composite the stroke document as one band and as short bands | Equal | `pictura-render::a_sparse_stack_composites_as_its_short_bands_do` |
| `utc_columns` | Cut a band for layers transparent in some tile columns | Bare runs match the transparent tiles, merged | `pictura-render::bare_columns_follow_the_transparent_tiles` |
| `utc_skip` | Composite a band with a bare column | Base colour at 255 there; equals the short bands | `pictura-render::a_band_with_a_bare_column_skips_the_canvas_there` |
| `utc_refuse` | Offer a dense and an open stack | Declines, writes nothing; composite unchanged | `pictura-render::a_dense_or_open_stack_leaves_the_band_to_the_canvas` |
| `utc_empty` | Offer a band of a layerless document | Declines, no panic | `pictura-render::a_document_without_layers_leaves_the_band_to_the_canvas` |
| `utc_probe` | Ask the probe over bare, stroke, dense and grey cases | Colour at 255 only for the bare block | `pictura-render::a_solid_block_is_the_base_colour_under_transparent_layers` |
| `utc_level` | Reduce levels 1–4 with and without the probe | Equal; answered only over a uniform Background | `pictura-render::a_level_with_solid_blocks_equals_the_reduced_composite` |
| `utc_display` | Ask the app probe over a stored composite and layers | Displayed colour over uniform blocks; none over a patch | `pictura-app::a_solid_block_reads_as_the_display_shows_it` |
| `utc_tiles` | Build every reduced tile with and without the probe | Equal | `pictura-app::reduced_tiles_from_solid_blocks_match_the_display_source` |
| `utc_profile` | `jump_back_across_strokes_profile --release --ignored` before and after, same host | Recorded: 2615 ms (issue) → 676–793 ms (bare columns) → 203–238 ms (solid blocks) | manual: a 21000² release profile needs minutes and gigabytes; not a CI-sized test |
