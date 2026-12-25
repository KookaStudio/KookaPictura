# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `svg_open` | Open an SVG through the document open route | Untitled document of the SVG's size with its colours; the file is recent | `tst_svg_import::opensAsUntitledLayers` |
| `svg_sniff` | Sniff SVG, HTML, PNG, and PDF heads | Only SVG heads match | `pictura-render::sniffs_svg_by_content` |
| `svg_paths_colours` | Import a rectangle, circle, and curve with three colour syntaxes | Three named shape layers; composite matches resvg | `pictura-render::paths_and_colours_become_shape_layers` |
| `svg_fill_rule` | Import nested outlines under both rules | Inner area empty, then filled | `pictura-render::fill_rules_are_kept` |
| `svg_gradient` | Import an off-centre linear gradient and a centred radial gradient | Gradient-filled shape layers; composite matches resvg | `pictura-render::gradients_become_gradient_fills` |
| `svg_stroke` | Import a stroked rectangle and a dashed curve | A Stroke effect and an outline shape; composite matches resvg | `pictura-render::strokes_become_an_effect_or_an_outline` |
| `svg_groups` | Import a faded Multiply group and a clipped group | Layer groups with those settings and a vector mask | `pictura-render::groups_keep_opacity_blend_and_clip` |
| `svg_raster_fallback` | Import a plain, a patterned, and a blurred, transformed element | One shape layer and two cropped pixel layers; composite matches resvg | `pictura-render::only_inexpressible_elements_are_rasterized` |
| `svg_unsupported_warning` | Import and open an SVG with scripts, animation, and a linked local image | One warning per kind; no linked pixels | `pictura-render::unsupported_constructs_are_reported_once`, `tst_svg_import::warnsAboutSkippedContent` |
| `svg_refused` | Import truncated, oversized, and over-nested SVGs | An error and no document | `pictura-render::unsafe_or_malformed_files_are_refused`, `tst_svg_import::refusesMalformedFiles` |
| `svg_round_trip` | Export grouped solid and gradient shapes, and a pixel layer, then import | Shape layers in a group and a pixel layer; composites match the originals | `pictura-render::exported_shapes_round_trip`, `pictura-render::an_exported_raster_layer_round_trips` |
| `open_as_svg` | Open As SVG on an SVG named `.dat` and on a PNG; read the filters | The first opens, the second reports a mismatch; both filter lists hold SVG | `tst_svg_import::openAsForcesTheImporter` |
| `svg_long_header` | Open, and Open As SVG, a suffixless SVG after a 5,000-byte comment | Both import two layers | `tst_svg_import::longHeadersAreRecognized` |
| `svg_loop` | Import cubic and quadratic loops, alone and beside a box | Shape layers; composite matches resvg | `pictura-render::a_loop_of_one_curve_is_kept` |
| `svg_stroke_limits` | Import stroked outlines inside, at, and over the canvas edge, nested, crossing, and touching | An effect only where it matches; composites match resvg | `pictura-render::a_stroke_effect_is_used_only_where_it_matches` |
| `svg_raster_name` | Import a filtered and a masked rectangle with ids | Layers named by id | `pictura-render::a_rasterized_element_keeps_its_id` |
| `svg_hidden_text` | Import hidden text beside a rectangle | One layer | `pictura-render::hidden_text_makes_no_layer` |
| `svg_text_font` | Import text with no font and a missing font, and with no fonts installed | Drawn, or reported when there is no font | `pictura-render::text_never_vanishes_silently` |
| `svg_embedded_warning` | Import an embedded SVG holding a script and a linked image | Both kinds reported once | `pictura-render::content_skipped_in_an_embedded_svg_is_reported` |
