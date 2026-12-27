# Test Plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `paste_cmyk_reopen` | Paste red into coated CMYK, save PSD, reopen without dithering. | Initial, stored and rendered RGB equal the profile conversion. | `pictura-render::pasted_cmyk_colour_survives_reopen` |
| `paste_cmyk_masks` | Paste partially covered red Into and Outside a selection. | Mapped RGB, scaled alpha and corresponding mask remain independent. | `pictura-render::pasted_cmyk_preserves_alpha_and_masks` |
| `paste_cmyk_other` | Paste red into RGB and Lab. | Red remains unchanged with no CMYK encoding. | `pictura-render::pasted_red_outside_cmyk_is_unchanged` |
