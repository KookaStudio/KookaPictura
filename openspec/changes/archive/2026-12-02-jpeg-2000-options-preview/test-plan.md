# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| jp2-preview-layout | Open the real Save As path and inspect dialog/owner geometry and modality | Resizable window-modal dialog covers owner and includes preview/settings | `tst_jpeg2000_options::jpeg2000PreviewLayout` |
| jp2-preview-zoom | Open small, thin and large transparent documents; use zoom, fit and scroll controls; inspect JP2 checkerboard and J2K white matte | Bounded preview size, zoom changes, reduced-detail notice, document unchanged | `tst_jpeg2000_options::jpeg2000PreviewZoom`, `tst_jpeg2000_options::jpeg2000PreviewMatte` |
| jp2-preview-profile | Choose both profile settings through the dialog and save JP2 | Existing output profile policy follows the choice without a duplicate prompt | `tst_jpeg2000_options::jpeg2000PreviewProfile` |
| jp2-preview-raw | Save J2K with metadata, inspect its loss notice in the options modal and cancel | Notice appears and destination stays unchanged | `tst_jpeg2000_options::jpeg2000PreviewRaw`, `tst_image_import::jpeg2000RawMetadataNotice`, `tst_image_import::jpeg2000RawAlphaCancel` |
| jp2-preview-cancel | Cancel Save As and Save a Copy over a pre-existing destination | No writes, pixel changes or save-state changes | `tst_jpeg2000_options::jpeg2000PreviewCancel` |
| jp2-preview-format | Choose a format with a conflicting suffix | Correct options and container win | `tst_jpeg2000_options::jpeg2000PreviewFormat` |
| jp2-preview-target | Change the active document while the options modal is open, then accept | Save is cancelled without affecting either document | `tst_jpeg2000_options::jpeg2000PreviewTargetChange` |
| jp2-preview-visual | Inspect the live modal at ordinary and resized app-window sizes | Image and controls remain legible and usable | manual: visual appearance and interactive usability require a human display |

| jp2-save | Save and reopen transparent composite | Exact pixels | `pictura-codec::jp2_lossless_round_trip` |
| j2k-save | Save and reopen opaque RGB | Exact pixels and signature | `pictura-codec::j2k_lossless_round_trip`, `pictura-codec::jpeg2000_native16_raw_write` |
| j2k-flatten | Save transparent input to J2K | White composite | `pictura-codec::j2k_flattens_alpha`, `pictura-codec::jpeg2000_native16_raw_write` |
| j2k-indexed | Save indexed and profile-tagged images as J2K | Notice appears; resolved native colours are written without palette or ICC | `tst_image_import::jpeg2000RawMetadataNotice`, `tst_jpeg2000_options::jpeg2000PreviewRaw`, `pictura-codec::jpeg2000_raw_indexed_resolves_color` |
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
