# Test plan

This plan covers `dng-remaining-opcodes` (#1814): changes to
`codec/dng-raw-reader`, `codec/raw-demosaic`, `codec/dng-writer`,
`document/raw-save-image` and `codec/pictura-raw`.

**Fixtures.** Reader tests build synthetic DNGs with
`tests/camera_raw/dng/builder.rs` and put opcode lists in `raw_tags`. The
lists are encoded by `tests/camera_raw/dng_opcodes.rs`'s own big-endian
writer, and the expected values are computed in the test from the
specification's formulas, not through the reader's code. Parser limits and
hostile lists are unit tests in `dng/opcodes/tests.rs`.

**Oracle.** No reference tool applies these opcodes. LibRaw and rawpy skip
them, and Adobe's DNG SDK is not built here (owner decision). The corpus
test reads the raw.pixls.us samples (CC0) under `PICTURA_RAW_CORPUS`
(locally `~/Downloads/PHOTOSHOP/RAW/DNG-1814`) and skips each file that is
absent. It compares each develop with the camera's own embedded preview,
with and without the opcode list tags. This checks direction, not exact
values, so parity stays marked approximate.

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `dng_opcode_maps` | Unchanged | Polynomials of levelled values | `pictura-codec::map_polynomials_apply_after_the_levels` |
| `dng_opcode_list1` | 16 × 12 CFA, stored 20000, black 1000, white 61000, list 1 `ScalePerRow` 2.0 | `round(39000 / 60000 · 65535)` everywhere | `pictura-codec::list1_runs_on_stored_values` |
| `dng_opcode_list3_mosaic` | Flat 16 × 12 CFA with list 3 `ScalePerColumn` 0.5 on plane 2; same without | Samples equal; demosaic blue halved, red and green equal | `pictura-codec::list3_runs_after_the_demosaic` |
| `dng_opcode_list3_linear` | 4 × 2 linear, list 2 x² red, list 3 `ScalePerRow` 0.5 red | `round(x² · 0.5 · 65535)` | `pictura-codec::linear_dng_applies_list3` |
| `dng_opcode_delta_scale` | Flat 4 × 4 linear 0.5; `DeltaPerRow` pitch 2 red, `ScalePerColumn` green; bad count | Red 0.6, 0.5, 0.4, 0.5 by row; green 1.0/0.25; `Invalid` | `pictura-codec::deltas_and_scales_per_row_and_column` |
| `dng_opcode_gain_map` | Flat 8 × 8 linear 0.25, 2 × 2 map 1, 2, 2, 4 | `0.25 · g` per pixel within one code | `pictura-codec::gain_map_lifts_the_corners` |
| `dng_opcode_bad_constant` | RGGB ramp, stored 0 at R, G, B sites, list 1 constant 0 | Means of same-colour neighbours; others unchanged | `pictura-codec::dead_pixels_by_constant_are_fixed` |
| `dng_opcode_bad_list` | Flat-per-colour BGGR, a point and a 3 × 3 rect at 65535, list 2 | Colour's flat value; others unchanged | `pictura-codec::listed_bad_pixels_are_fixed` |
| `dng_opcode_vignette` | Flat 9 × 9 linear 0.25, k0 = 1 | `0.25 · (1 + r²)` | `pictura-codec::radial_vignette_scales_by_radius` |
| `dng_opcode_warp_rectilinear` | 16 × 16 ramp, kr0 = 1, then kr0 = 0.5 | Unchanged; test's bilinear sample at `c + 0.5 (p − c)` | `pictura-codec::rectilinear_warps_resample` |
| `dng_opcode_warp_fisheye` | 16 × 16 ramp, fisheye kr0 = 1 | Test's bilinear sample at `c + m (atan r / r) d` | `pictura-codec::fisheye_warp_resamples` |
| `dng_opcode_warp_planes` | Warp with 2 planes; 64 × 64 warp under `max_document_bytes` 60000 | `Invalid` each; reads without the warp | `pictura-codec::warp_planes_and_budget_are_checked` |
| `dng_opcode_trim` | 20 × 16, active area 2, 2, 14, 18, list 1 and list 3 trims | Crop 2, 2, 10 × 8; samples as without opcodes; `list3_trimmed` | `pictura-codec::trims_narrow_the_default_crop` |
| `dng_opcode_skipped` | List 2 ids 14, 99 (optional), 14; list 3 id 40 | `WarpRectilinear2`, `opcode 40` in image and `RawSource` | `pictura-codec::unknown_opcodes_are_reported` |
| `dng_opcode_hostile` | Every prefix of a 13-opcode list; lists over each limit, rectangles covering the image five times | Typed errors, no panic | `pictura-codec::hostile_opcode_lists_fail_cleanly` |
| `dng_opcode_optional_malformed` | `TrimBounds` with three words, flags 1 and 0 | Optional skipped silently; plain one fails | `pictura-codec::hostile_opcode_lists_fail_cleanly` |
| `dng_opcode_corpus` | Develop the 6 downloaded samples with and without their opcode tags | No skipped opcode; none farther from the camera preview, all together ≥ 20 % closer (locally 27.5 vs 48.4) | `pictura-codec::downloaded_opcode_samples_match_their_previews` |
| `demosaic_opcode_budget` | 64 × 64 CFA with a list 3 warp, document budget for one output | `Invalid`; demosaics without the list | `pictura-codec::list3_warp_is_charged_to_the_budget` |
| `dng_write_opcode_list3` | 40 × 30 mosaic with list 3 vignette at 6.6, then 4.6 | Tag 51022 byte for byte, round trip, demosaic equal; `Invalid` | `pictura-codec::mosaic_write_carries_list3` |
| `raw_save_writes_dng` | Unchanged | File written; dialog stays | `tst_raw_open::saveImageWritesDng` |
| `raw_save_dng_contents` | Unchanged | Mosaic, XMP, preview, original | `pictura-app::saved_mosaic_dng_holds_settings_and_original` |
| `raw_save_dng_linear` | Unchanged | Linear camera RGB | `pictura-app::saved_linear_dng_holds_camera_rgb` |
| `raw_save_superccd_linear` | Unchanged | Upright camera RGB | `pictura-app::superccd_raw_saves_linear` |
| `raw_save_lossy` | Unchanged | Compression 34892, source size | `pictura-app::lossy_save_writes_linear_lossy` |
| `raw_save_cmyg_linear` | Unchanged | Equals demosaiced camera RGB | `pictura-app::cmyg_raw_saves_linear` |
| `raw_save_linear_source` | Unchanged | Compression 7, camera RGB equal | `pictura-app::lossy_source_saves_with_default_options` |
| `raw_save_lossy_dialog` | Unchanged | Written IFD compression 34892 | `tst_raw_open::lossyCheckboxWritesLossyDng` |
| `raw_save_sraw_linear` | Unchanged | `read_cr2_sraw` camera RGB | `pictura-app::sraw_saves_linear` |
| `raw_save_opcode_list3` | Synthetic DNG with list 2 gain map and list 3 vignette, mosaic save at 6.6 | List 3 bytes, no list 2, `read_dng` = `read_raw` of source | `pictura-app::mosaic_save_keeps_list3` |
| `raw_save_opcode_list3_old` | Same at 4.6 | Linear, list 3 applied, no opcode list | `pictura-app::old_compatibility_applies_list3` |
| `raw_save_opcode_list3_trimmed` | Same with a list 2 trim of two columns, mosaic save at 6.6 | Linear, list 3 applied on its bounds, no list 3 | `pictura-app::trimmed_list3_saves_applied` |
| `rb_opcode_warning` | Open a DNG with a non-optional id 14, then one without opcodes | Label visible naming `WarpRectilinear2`; then hidden | `tst_raw_open::opcodeWarningNamesSkippedOpcodes` |
| `rb_opcode_row` | Photo info with skipped `WarpRectilinear2`, `opcode 40`; and without | Row `WarpRectilinear2, opcode 40`; no row | `pictura-app::photo_info_lists_skipped_opcodes` |
