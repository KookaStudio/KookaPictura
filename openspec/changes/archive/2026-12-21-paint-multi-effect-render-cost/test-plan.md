# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `utc_styled_probe` | Ask `CompositeSolid::new` for an 8-bit RGB stack whose layer carries a drop shadow; also run the existing solid-probe tests | A styled document returns `None`; unstyled/stored probes still answer solid blocks | `pictura-render::a_styled_document_declines_the_solid_probe`, `pictura-render::a_solid_block_is_the_base_colour_under_transparent_layers` |
| `ctf_coarsest_expand` | Build a tile pyramid, request its coarsest keys, and call `expand_coarsest_keys` | The request includes level-below child keys while keeping the coarsest keys | `pictura-app::a_coarsest_key_expands_to_its_children` |
| `le_parallel_effects` | Composite a layer with multiple effects enabled cold, warm, and over a sub-region; build a ten-effect layer's passes serially and in 2, 3 and 10 lanes | Cold, warm and region outputs are byte-identical; every lane count's passes equal the serial build byte for byte | `pictura-render::effect_passes_are_byte_identical_cached`, `pictura-render::parallel_effect_builds_match_the_serial_build` |
| `le_effect_build_room` | Count the lanes for ten builds with no limit, room for three, room for less than one, unlimited room for four, and an empty extent | 10, 3, 1, 4, 3 | `pictura-render::lanes_follow_the_room`, `pictura-render::parallel_effect_builds_match_the_serial_build` |
| `le_multi_effect_profile` | Open a 13583×5417 document with ten effects in the headless app, edit layer opacity, and wait for the tile worker | The worker settles without a whole-document solid-probe effect build or duplicate coarsest composite | manual: wall-clock rendering depends on the host; measured with the headless control app and the same document |
