# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `cr2_sraw2` | Build a 7D sRAW2 CR2 (2 × 1 luma, two slices, ramp luma, constant chroma); sniff, `read_raw`, `read_cr2_sraw`. | Named sRAW; `read_raw` unsupported; every pixel = 7D formula × `sraw_mul`, normalized. | `pictura-codec::sraw2_units_follow_the_7d_formula` |
| `cr2_sraw1` | Build a 40D-ID sRAW1 CR2 (2 × 2 luma) with chroma varying per unit. | Luma at each unit's four pixels; interpolated chroma rounded, edges copied; other formula with −512. | `pictura-codec::sraw1_interpolates_chroma` |
| `cr2_sraw_geometry` | Build a sRAW1 whose frame is taller than wide; one whose ratio is out of range with sensor info. | Swapped size; sensor size cropped to the active area. | `pictura-codec::sraw_geometry_follows_libraw` |
| `cr2_sraw_refused` | sRAW without sRAW white balance; cut at every length; frame beyond the budget. | Errors, no panic. | `pictura-codec::hostile_sraws_fail_cleanly` |
| `cr2_sraw_corpus` | `PICTURA_SRAW_CORPUS` = the 7D owner samples plus 31 raw.pixls.us sRAW/mRAW files (16 bodies). | Each reads, not flat; bodies with colour within the 10 ΔE chroma bound against the embedded JPEG (result: 1.1–9.4 on 9 bodies; 7 bodies without colour refused). | `pictura-codec::sraw_corpus_matches_previews` (opt-in corpus) |
| LibRaw parity | `python3 -P` script comparing `read_cr2_sraw` output (debug dump) with rawpy 0.22.1 `raw_image_visible` on the 33 corpus files. | Bit-exact before normalization on every file (result: 33 of 33 exact, 16 bodies, 2026-12-18). | manual: needs rawpy and the uncommitted corpus; result recorded in the PR |
| `raw_source_sraw` | `decode_raw_source` of a synthetic 7D sRAW2 with colour data; same file as an 1100D. | Camera RGB = `read_cr2_sraw`; as-shot = 7D's; 1100D refused naming camera colour. | `pictura-codec::sraw_decodes_without_demosaic` |
| `raw_save_writes_dng` | Unchanged | File written; dialog stays | `tst_raw_open::saveImageWritesDng` |
| `raw_save_dng_contents` | Unchanged | Mosaic, XMP, preview, original | `pictura-app::saved_mosaic_dng_holds_settings_and_original` |
| `raw_save_dng_linear` | Unchanged | Linear camera RGB | `pictura-app::saved_linear_dng_holds_camera_rgb` |
| `raw_save_superccd_linear` | Unchanged | Upright camera RGB | `pictura-app::superccd_raw_saves_linear` |
| `raw_save_lossy` | Unchanged | Compression 34892, source size | `pictura-app::lossy_save_writes_linear_lossy` |
| `raw_save_cmyg_linear` | Unchanged | Equals demosaiced camera RGB | `pictura-app::cmyg_raw_saves_linear` |
| `raw_save_linear_source` | Unchanged | Compression 7, camera RGB equal | `pictura-app::lossy_source_saves_with_default_options` |
| `raw_save_lossy_dialog` | Unchanged | Written IFD compression 34892 | `tst_raw_open::lossyCheckboxWritesLossyDng` |
| `raw_save_sraw_linear` | Save a pending raw from a synthetic 7D sRAW2 without Convert to Linear Image. | `read_linear_dng` = `read_cr2_sraw` camera RGB. | `pictura-app::sraw_saves_linear` |
| sRAW opens in the app | File > Open the owner's 7D sRAW1 and sRAW2 in the real app; accept Pictura Raw. | Dialog shows the image in natural colour (compare to the camera JPEG); OK opens a 16-bit document of 3888 × 2592 / 2592 × 1728. | manual: visual judgement of colour on a real file (agent GUI walkthrough under Xvfb opened both at the right size, 16-bit, natural colour; owner to confirm) |
