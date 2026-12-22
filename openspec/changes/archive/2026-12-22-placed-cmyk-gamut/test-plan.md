# Test Plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `pcg_cmyk_mapped` | Convert a white document to CMYK with the coated profile; map an opaque pure-red raster and place it as an embedded smart object. | The composite equals red's profile decode, not `(255, 0, 0)`; alpha 255. | `pictura-render::placed_red_in_cmyk_shows_the_profile_colour`, `pictura_app::place_file_maps_a_raster_through_the_cmyk_profile` |
| `pcg_cmyk_reopen` | Save that document as PSD and reopen it. | A fresh composite equals the pre-save colour; the stored composite is within 8 per channel. | `pictura-render::placed_cmyk_colour_survives_reopen` |
| `pcg_other_modes` | Map an opaque pure-red raster for an RGB and a Lab document. | The pixels are unchanged. | `pictura-render::placed_rgba_outside_cmyk_is_unchanged` |
| GUI walkthrough | New 200×150 RGB, Image > Mode > CMYK Color, Place a pure-red PNG, commit; grab the screen; save, close, reopen; grab again. | Both grabs show the same gamut-mapped red (about 228, 30, 22). | manual: needs the real window under Xvfb and a screen grab |
