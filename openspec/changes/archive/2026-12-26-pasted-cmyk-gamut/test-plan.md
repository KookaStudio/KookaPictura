# Test Plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `paste_cmyk_reopen` | Paste red into coated CMYK, save PSD, reopen without dithering. | Initial, stored and rendered RGB equal the profile conversion. | `pictura-render::pasted_cmyk_colour_survives_reopen` |
| `paste_cmyk_masks` | Paste partially covered red Into and Outside a selection. | Mapped RGB, scaled alpha and corresponding mask remain independent. | `pictura-render::pasted_cmyk_preserves_alpha_and_masks` |
| `paste_cmyk_other` | Paste red into RGB and Lab. | Red remains unchanged with no CMYK encoding. | `pictura-render::pasted_red_outside_cmyk_is_unchanged` |
| `paste_cmyk_same` | Repeat layer and merged copies in coated CMYK, transfer to another matching document and crop a reopened layer. | Working RGB and recorded or retained plates survive paste and PSD reopen. | `pictura-render::matching_cmyk_copies_keep_colour_and_plates`, `pictura-render::matching_cmyk_copy_crops_retained_plates` |
| `paste_cmyk_cross` | Copy red from profile-free CMYK into coated CMYK. | RGB and plates follow the coated conversion. | `pictura-render::different_cmyk_profiles_map_to_destination` |
