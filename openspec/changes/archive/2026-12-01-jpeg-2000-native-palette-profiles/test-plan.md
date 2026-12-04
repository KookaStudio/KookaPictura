# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| jp2-open | Decode independent RGB JP2 | Exact pixels and size | `pictura-codec::jp2_fixture_decodes` |
| j2k-open | Decode independent RGB codestream | Exact pixels and size | `pictura-codec::j2k_fixture_decodes` |
| jp2-layouts | Decode gray, RGB and alpha fixtures | Correct RGBA | `pictura-codec::jpeg2000_supported_layouts` |
| jp2-gray16-alpha | Open independent Gray16+alpha fixture with differing low bytes | Exact native Gray and alpha samples | `pictura-app::jpeg2000_gray16_alpha_import` |
| jp2-rgba16 | Open independent RGBA16 fixture with differing low bytes | Exact native RGB and alpha samples | `pictura-app::jpeg2000_rgba16_import` |
| j2k-native16 | Open independent 16-bit Gray and RGB codestreams | Exact native mode and samples | `pictura-app::jpeg2000_raw16_import` |
| jp2-indexed | Decode independent indexed/alpha fixture with unused entries | Correct indices, table, alpha | `pictura-codec::jpeg2000_indexed_fixture` |
| jp2-palette-extended | Decode palettes above 256 entries, greater-than-8-bit indices and 16-bit columns | Full palette, precision and indices retained | `pictura-codec::jpeg2000_extended_palette`, `pictura-codec::jpeg2000_indexed_rgb8_direct_alpha16` |
| jp2-profile-import | Open independent Gray/RGB ICC fixtures under each incoming policy | Matching profile and native data handled | `pictura-app::jpeg2000_profile_policy` |
| jp2-gray-profile-convert | Open Gray16+alpha under Convert, Preserve and Off; compare with independent lcms reference | Convert is native 16-bit RGB, alpha unchanged; Preserve/Off remain Gray | `pictura-color::gray16_to_rgb16_preserves_low_bytes`, `pictura-app::jpeg2000_gray16_profile_policies` |
| jp2-alias | Open JP2 bytes under aliases and try actual JPX/JPM | Aliases accepted; distinct containers refused | `pictura-codec::jpeg2000_container_brands`, `tst_image_import::jpeg2000Aliases` |
| jp2-entrypoints | Open through app, Place and headless decode | Correct pixels, colour and applicable depth | `tst_image_import::jpeg2000NativeEntryPoints`, `tst_image_import::jpeg2000HeadlessOpen` |
| jp2-index-budget | Decode and save indexed files at and over bounded budgets | Retention and re-decode are charged or safely refused | `pictura-codec::jpeg2000_indexed_budget`, `pictura-app::jpeg2000_retained_source_is_charged_at_save` |
| jp2-refusal | Decode malformed, truncated and over-budget files | No document or panic | `pictura-codec::jpeg2000_refuses_invalid` |
| jp2-map-refusal | Alter index, CMAP, CDEF and ICC channel declarations | Safe refusal | `pictura-codec::jpeg2000_invalid_mappings`, `pictura-codec::jpeg2000_metadata_bounds_and_consistency`, `pictura-codec::jpeg2000_permuted_cdef` |
| jp2-save | Save and reopen transparent composite | Exact pixels | `pictura-codec::jp2_lossless_round_trip` |
| j2k-save | Save and reopen opaque RGB | Exact pixels and signature | `pictura-codec::j2k_lossless_round_trip`, `pictura-codec::jpeg2000_native16_raw_write` |
| j2k-flatten | Save transparent input to J2K | White composite | `pictura-codec::j2k_flattens_alpha`, `pictura-codec::jpeg2000_native16_raw_write` |
| j2k-indexed | Save indexed and profile-tagged images as J2K | Notice appears; resolved native colours are written without palette or ICC | `tst_image_import::jpeg2000RawMetadataNotice`, `pictura-codec::jpeg2000_raw_indexed_resolves_color` |
| jp2-save-native-edit | Open 16-bit Gray+alpha and RGBA, make unrelated edit, Save As, inspect independently | Exact low bytes, mode and alpha | `tst_image_import::jpeg2000NativeSaveAfterEdit` |
| jp2-save-extended | Save extended palette fixture and inspect with an independent reader | Exact >8-bit indices and 16-bit palette/alpha including unused entries | `pictura-codec::jpeg2000_extended_palette_write_oracle` |
| jp2-save-indexed | Save current indexed JP2 and inspect with OpenJPEG and metadata reader | Palette, indices, alpha and unused entries retained | `pictura-codec::jpeg2000_indexed_write_oracle` |
| jp2-index-created | Create Indexed state in app and save JP2 | Independent reader observes table, indices and transparency | `pictura-codec::jpeg2000_created_indexed_write_oracle` |
| jp2-index-stale | Edit 8-bit and 16-bit current pixels after indexed import and save | Current pixels and depth win over stale index map | `pictura-codec::jpeg2000_stale_index_falls_back`, `pictura-codec::jpeg2000_extended_palette_stale_low_byte` |
| jp2-index-profile | Convert indexed profile or omit it at save | No stale profile or changed colour meaning | `pictura-codec::jpeg2000_indexed_profile_invalidation`, `pictura-codec::jpeg2000_extended_palette_profile_omission`, `pictura-codec::jpeg2000_extended_palette_embed_srgb`, `pictura-app::jpeg2000_indexed_profile_off_keeps_palette` |
| jp2-save-profile | Save matching Gray and RGB ICC profiles with alpha, inspect independently | Profile and channel/alpha metadata correct | `pictura-codec::jpeg2000_profile_write_oracle` |
| jp2-selected-format | Exercise mismatched selected filters and typed suffixes plus suffix-only selection | Existing selected-format and filename rules choose correct output | `tst_image_import::jpeg2000SelectedFormatWins` |
| jp2-workflow | Select JP2/J2K Save As filters and reopen | Correct signature and pixels | `tst_image_import::jpeg2000SaveAndOpen` |
| j2k-alpha-notice | Cancel J2K save of transparent input | Notice names flattening and destination is unchanged | `tst_image_import::jpeg2000RawAlphaCancel` |
| jp2-save-failure | Abort guarded save over an existing destination | Existing bytes unchanged | `pictura-codec::jpeg2000_guard_preserves_destination` |
| jp2-pdf | Export PDF using JPEG 2000 | JPXDecode codestream | `pictura-codec::pdf_jpeg2000_writes_codestream` |
