# Test Plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `pcg_cmyk_reopen` | Convert a red document to CMYK with the coated profile, place opaque pure red, save as PSD, reopen. | A fresh composite and the stored composite both equal the pre-save colour, byte for byte. | `pictura-render::placed_cmyk_colour_survives_reopen` |
| `pcg_cmyk_resave` | Save the reopened document as PSD and reopen it again. | The stored composite still equals the colour shown before the first save. | `pictura-render::placed_cmyk_colour_survives_a_second_save` |
| `pcg_cmyk_untouched` | Read the CMYK fixture, change one working composite pixel, emit the composite plates. | Every other pixel is its retained CMYK; the changed one is re-encoded. | `pictura-codec::untouched_composite_pixels_keep_their_plates` |
| `pcg_cmyk_stale` | Record an encoding for a colour that does not decode to it through the document profile, then emit the composite plates. | The colour is re-encoded, not written with the recorded numbers; a valid recorded encoding is written as recorded. | `pictura-codec::only_encodings_that_decode_to_their_colour_are_emitted` |
| GUI walkthrough | New 200×150 RGB, Image > Mode > CMYK Color, Place a pure-red PNG, commit; sample the colour; save, close, reopen; sample again. | Both samples read the same gamut-mapped red (about 228, 30, 22). | manual: needs the real window under Xvfb and a screen grab |
