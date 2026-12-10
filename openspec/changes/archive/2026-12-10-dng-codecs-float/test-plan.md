# Test plan

This plan covers `dng-codecs-float` (#1796): changes to `codec/dng-raw-reader`,
`codec/raw-demosaic`, `codec/dng-writer` and `document/raw-save-image`.

**Fixtures.** Reader tests build synthetic DNGs with
`tests/camera_raw/dng/builder.rs`. The builder gains deflate (flate2),
PackBits, float (its own half/FP24 converters) and baseline-JPEG (`image`)
chunk encoders that do not share code with the reader. Writer tests run in
`dng/write/tests.rs` and inspect output with the codec's TIFF parser. The
corpus test reads files downloaded from raw.pixls.us (CC0) under
`PICTURA_RAW_CORPUS` (locally `~/Downloads/PHOTOSHOP/RAW/DNG-1796`) and
skips each file that is absent. Its spot
values come from a separate Python parse (`zlib` + `struct` + NumPy for
float, Pillow for lossy JPEG tiles, each plane's `MapPolynomial` applied). The reference-tool test skips without
`rawpy`.

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `dng_unsupported` | Read compression 5, a lossy-JPEG CFA, linear via `read_dng`, signed samples, a two-colour pattern, CMYG without a matrix, no `DNGVersion` | Each the typed error | `pictura-codec::deferred_features_are_refused` |
| `dng_hostile` | Huge size, offset past end, truncated LJPEG, oversize frame, every prefix | Errors, no panic | `pictura-codec::hostile_dngs_fail_cleanly` |
| `dng_hostile_codecs` | Deflate tile inflating short, short PackBits strip, truncated deflate, oversize lossy frame, every prefix of a deflate DNG | Errors, no panic | `pictura-codec::hostile_compressed_chunks_fail_cleanly` |
| `dng_chunk_rows` | 2 × 30000 DNG declaring one 30000² tile over 100 deflated / PackBits zero bytes | `Truncated` at the first short row (decode buffers one row) | `pictura-codec::oversized_tiles_fail_on_their_data` |
| `dng_lossy_frame_budget` | 16 × 8 lossy linear DNG in one 256² tile, default budget and `max_alloc_bytes` 100000 | Reads; then `Invalid` naming the budget | `pictura-codec::lossy_frame_is_charged_to_the_budget` |
| `dng_linear_read` | 12 × 8 uncompressed linear with levels and active area | Per-sample formula | `pictura-codec::linear_dng_normalizes_per_sample` |
| `dng_linear_read_ljpeg` | 20 × 10 linear LJPEG tiles | Samples equal | `pictura-codec::linear_dng_reads_ljpeg_tiles` |
| `dng_linear_refuses` | 4 spp, `BlackLevelDeltaV`, CFA via linear reader, linear via `read_dng` | `Unsupported` | `pictura-codec::linear_dng_refuses_unsupported_forms` |
| `dng_deflate` | 16-bit noise CFA as deflate tiles with predictors 1/2/34892/34893; 8-bit deflate strips with predictor 2 | Same plane as uncompressed | `pictura-codec::deflate_predictors_match_uncompressed` |
| `dng_packbits` | PackBits strips at 16 bits LE and BE, at 12 bits packed | Same plane as uncompressed | `pictura-codec::packbits_strips_match_uncompressed` |
| `dng_jpeg_predictor_ignored` | Lossless JPEG CFA with and without `Predictor` 2 | Same samples | `pictura-codec::stray_predictor_on_lossless_jpeg_is_ignored` |
| `dng_linear_deflate` | Linear deflate tiles predictor 2, linear PackBits strips | Same camera RGB as uncompressed | `pictura-codec::linear_deflate_and_packbits_match` |
| `dng_float` | Ramp 0–1 as f32 uncompressed LE/BE, deflate pred 3 and 34894; f16 and f24 deflate pred 34895; linear f32 deflate pred 3 | f32 → `round(v·65535)`; f16/f24 → test-rounded value | `pictura-codec::float_depths_and_predictors_decode` |
| `dng_float_clip` | −0.5, 0.25, 1, 3, NaN without and with white 4 / black 1 | 0,16384,65535,65535,0 and 0,0,0,43690,0 | `pictura-codec::float_values_clip_at_white` |
| `dng_lossy_jpeg` | 300 × 200 smooth linear, 256² baseline JPEG tiles q95 + 256-entry table | 300 × 200, mean abs diff < 1 % | `pictura-codec::lossy_jpeg_linear_tiles_decode` |
| `dng_cfa_cmyg` | 2 × 2 CMYG (3,4,5,1), 4 × 3 CM1 illuminant 21, 4-entry neutral | colors indices; reduction = test's R, each channel's weights summing to 1; CM1 = R·CM diagonal; no FM | `pictura-codec::cmyg_pattern_is_reduced` |
| `dng_cfa_rgb_order` | Planes 2,1,0, pattern 0,1,1,2 | colors 2,1,1,0; no reduction | `pictura-codec::permuted_rgb_planes_keep_direct_path` |
| `dng_opcode_maps` | 4 × 2 linear DNG with `MapPolynomial` x² (red) and 0.6 + 0.5x (blue); 16 × 12 CFA with x² on plane 0 | Each sample = polynomial of its levelled value, blue clipped, green unmapped | `pictura-codec::map_polynomials_apply_after_the_levels` |
| `dng_codec_corpus` | Read the four downloaded 5D III samples (float deflate X2, float uncompressed, two lossy) | Size and spot values from the Python parse; lossy spots through their `MapPolynomial` opcodes (LibRaw within one code) | `pictura-codec::downloaded_codec_samples_decode` |
| `demosaic_refused` | RG-only pattern; four-colour pattern with 3-column reduction; small budget | `Invalid` each | `pictura-codec::invalid_patterns_and_budgets_are_refused` |
| `demosaic_cmyg_flat` | Constant four-colour CMYG field with reduction, AHD | Every pixel = reduction · value | `pictura-codec::cmyg_flat_field_projects` |
| `dng_write_encodings` | 300 × 270 mosaic and 37 × 21 RGB with Deflate, PackBits, Float32 | Exact round trip; compression/predictor/SampleFormat tags | `pictura-codec::exact_encodings_round_trip` |
| `dng_write_float16` | Mosaic with Float16 | Within 65535·2⁻¹¹ | `pictura-codec::half_floats_round_trip_within_precision` |
| `dng_write_lossy` | 300 × 200 smooth RGB with LossyJpeg | 34892, 8-bit, table; mean abs diff < 1 % | `pictura-codec::lossy_linear_round_trips_approximately` |
| `dng_write_encoding_refuses` | Deflate at 5.4; LossyJpeg mosaic; mosaic with reduction | `Invalid` each | `pictura-codec::refused_encoding_combinations` |
| `dng_write_encodings_reference` | 300 × 270 Deflate/PackBits/Float32 mosaics + LossyJpeg linear | LibRaw opens Float32 and LossyJpeg at 300 × 270; Python's independent decode of Deflate/PackBits sums to the samples | `pictura-codec::rawpy_reads_new_encodings` |
| `raw_save_default_path` | Default path for taken and free names | `shot-2.dng`, `frame.dng` | `pictura-app::default_dng_path_skips_taken_names` |
| `raw_save_options_defaults` | Open Save Options | Folder, name, 6.6, Medium, three boxes off | `tst_raw_open::saveOptionsDefaults` |
| `raw_save_lossy_compatibility` | Check lossy, switch to 5.4, back to 6.6 | Unchecked + disabled, then enabled unchecked | `tst_raw_open::lossyNeedsCameraRaw66` |
| `raw_save_writes_dng` | Save with linear, cancel dialog | File, status, no document, empty DB | `tst_raw_open::saveImageWritesDng` |
| `raw_save_dng_contents` | Mosaic save with exposure, preview, original | Equal read, XMP, preview, original | `pictura-app::saved_mosaic_dng_holds_settings_and_original` |
| `raw_save_dng_linear` | Linear save, no preview | Equal camera RGB, no preview | `pictura-app::saved_linear_dng_holds_camera_rgb` |
| `raw_save_superccd_linear` | SuperCCD save without linear | Upright camera RGB | `pictura-app::superccd_raw_saves_linear` |
| `raw_save_lossy` | Save with lossy, no linear | Compression 34892, source size | `pictura-app::lossy_save_writes_linear_lossy` |
| `raw_save_cmyg_linear` | CMYG DNG save without linear | Equals demosaiced camera RGB | `pictura-app::cmyg_raw_saves_linear` |
| `raw_save_linear_source` | Save a lossy DNG, reopen it, save with every box off | Written, compression 7, camera RGB equals the lossy DNG's | `pictura-app::lossy_source_saves_with_default_options` |
| `raw_save_lossy_dialog` | Accept Save Options with lossy checked | Written IFD compression 34892 | `tst_raw_open::lossyCheckboxWritesLossyDng` |
