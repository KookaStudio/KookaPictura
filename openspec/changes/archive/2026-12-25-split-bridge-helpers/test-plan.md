| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| Damage and hit ordering | Mark diagonal tiles and pick overlapping layers | Separate tiles and the topmost layer | `pictura-app::a_diagonal_decomposes_into_tiles_not_its_bounding_box`, `pictura-app::auto_select_picks_the_topmost_covering_layer` |
| Partial alpha | Convert and sample a half-transparent pixel | Straight channels survive sampling and display channels are scaled | `pictura-render::planar_alpha_conversions_preserve_sampling` |
| Numeric segments | Parse a canonical path and a padded path | Canonical parser rejects padding and app ordering retains the index | `pictura-app::numeric_layer_paths_keep_legacy_ordering` |
