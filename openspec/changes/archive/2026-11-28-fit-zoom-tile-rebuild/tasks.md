# Tasks

## Tests

- [x] Band tests: `a_sparse_stack_composites_as_its_short_bands_do`, `bare_columns_follow_the_transparent_tiles`, `a_band_with_a_bare_column_skips_the_canvas_there`, `a_dense_or_open_stack_leaves_the_band_to_the_canvas`, `a_document_without_layers_leaves_the_band_to_the_canvas`
- [x] Solid-block tests: `a_solid_block_is_the_base_colour_under_transparent_layers`, `a_level_with_solid_blocks_equals_the_reduced_composite`
- [x] App tests: `a_solid_block_reads_as_the_display_shows_it`, `reduced_tiles_from_solid_blocks_match_the_display_source`

## Implementation

- [x] `composite_bare_columns` in the banded composite
- [x] `opaque_over` reads a uniform alpha tile
- [x] `CompositeSolid`, `region_level_solid`, `build_keys_solid`
- [x] The app's `DisplaySolid` for the composite display source
- [x] Phases printed by `jump_back_across_strokes_profile`
