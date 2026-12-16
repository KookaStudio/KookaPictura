# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `cs_working_spaces` | Open Color Settings with defaults | RGB sRGB, Gray Gamma 2.2, Spot Dot Gain 20%, Gray policy Preserve | `tst_color_settings::workingSpaces`, `pictura-color::gray_builtin_profiles_parse` |
| `cs_working_spaces_persist` | Set Gray Gamma 1.8, Dot Gain 30%, Gray Convert; accept; save and reload preferences | Preferences and reopened dialog report those values | `tst_color_settings::workingSpacesPersist` |
| `cs_installed_profiles` | Place a bidirectional CMYK ICC and a wrong-space/non-bidirectional ICC in XDG data; open Color Settings and More Options | Matching profile appears in CMYK picker; invalid ones do not | `tst_color_settings::installedProfiles`, `pictura-app::installed_profiles_filter_space_and_bidirectionality` |
| `cs_csf_round_trip` | Save a custom configuration to `.csf`, load into a fresh dialog, accept | All controls match and preferences persist | `tst_color_settings::csfRoundTrip`, `pictura-app::csf_save_load_round_trips_private_settings` |
| `cs_csf_invalid` | Load a malformed `.csf` | Error reported; dialog values unchanged | `tst_color_settings::csfInvalid` |
| `cs_csf_missing_profile` | Load a valid `.csf` without `wGry` | Gray defaults to Gray Gamma 2.2 and missing field is reported | `pictura-app::csf_load_missing_profile_uses_placeholder` |
| `csf_private_extension` | Round-trip a CSF with `PtCs` extension and an unknown tag | Extension and unknown tag survive; only unknown tag reported | `pictura-codec::csf_extension_round_trips` |
