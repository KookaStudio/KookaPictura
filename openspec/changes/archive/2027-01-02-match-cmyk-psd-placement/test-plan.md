# Test Plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `pcg_cmyk_mapped` | Convert a white document to CMYK with the coated profile; place an opaque pure-red raster as an embedded smart object. | The composite equals red's profile decode, not `(255, 0, 0)`; alpha 255; the embedded payload still holds `(255, 0, 0)`. | `pictura-render::placed_red_in_cmyk_shows_the_profile_colour`, `pictura-app::place_file_maps_a_raster_through_the_cmyk_profile` |
| `pcg_psd_mapped` | Convert a white document to CMYK with the coated profile; place a 2×2 pure-red RGB PSD through the native branch. | The composite equals the raster placement's colour; the payload equals the file's bytes. | `pictura-render::placed_psd_in_cmyk_shows_the_profile_colour`, `pictura-app::place_file_maps_a_psd_through_the_cmyk_profile` |
| `pcg_other_modes` | Place an opaque pure-red raster into an RGB and a Lab document. | The composite shows `(255, 0, 0)`. | `pictura-render::placed_red_outside_cmyk_is_unchanged` |
| `pcg_convert_maps_source` | Place a pure-red PSD into a white RGB document, then convert it to CMYK with the coated profile. | The composite shows the coated profile's pure red. | `pictura-render::cmyk_conversion_maps_an_existing_smart_source` |
| `pcg_profile_change` | Render the CMYK document with a placed red PSD, then remove its CMYK profile and render again. | The second composite shows red through the naive GCR rule, not the cached coated colour. | `pictura-render::a_cmyk_profile_change_rerenders_the_source` |
| pcg_native_match | Open and place a coated CMYK PSD into coated CMYK, then save and reopen twice. | Stored and rendered colours match Open and the payload stays unchanged. | `pictura-render::matching_cmyk_psd_keeps_open_colour` |
| pcg_native_cross | Place untagged CMYK red into coated CMYK and reopen. | The host maps the red to coated red. | `pictura-render::untagged_cmyk_psd_maps_to_coated_host` |
| pcg_native_preview | Decode a coated PSD in a coated host through the cold preview and shared cache. | Both match the opened colour. | `pictura-render::cold_preview_preserves_matching_cmyk` |
