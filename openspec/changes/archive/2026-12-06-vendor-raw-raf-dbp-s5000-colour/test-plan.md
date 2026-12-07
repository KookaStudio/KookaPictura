# Test plan

This plan covers `vendor-raw-raf-dbp-s5000-colour` (#1742):
`codec/vendor-raw-containers` (modified: the DBP for GX680's tiles and
active area, the S6000fd's and S6500fd's area, word sections read as RGGB,
LibRaw's white-balance correction)
and `codec/camera-matrices` (modified: the presets take the same correction;
new fits for the DBP for GX680 and S5000, refits of the S5500, F700, S7000,
S2 Pro and S6500fd).

**Fixtures.** Synthetic RAFs are written in the test by
`tests/camera_raw/raw/raf_builder.rs`. Corpus rows and the fit row read
sample files that are never committed. `~/Downloads/PHOTOSHOP/RAW/FujiFilm/fit-1739-all`
links every Fujifilm sample `camera-jpeg-fits.json` names. The generator
also needs rawtoaces-data and the CIE D65 table.

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `raf_words` | Unchanged | Words decode exactly | `pictura-codec::raf_words_decode_exactly` |
| `raf_packed` | Unchanged | Packed rows decode exactly | `pictura-codec::packed_rafs_decode_exactly` |
| `raf_packed_tail` | Unchanged | Samples normalized as without the tail | `pictura-codec::packed_data_counted_past_its_last_row_decodes` |
| `raf_compressed` | Unchanged | Refused naming the compressed-data header | `pictura-codec::headerless_short_rafs_are_refused` |
| `raf_unsupported` | Unchanged | Unsupported, naming the layout | `pictura-codec::raf_variants_are_refused` |
| `raf_word_section` | Little- and big-endian word sections and paired rows; the paired file's `80 0B 09 0A` layout now reads RGGB | Word sections decode | `pictura-codec::word_section_rafs_decode_exactly` |
| `raf_second_frame` | Unchanged | Same image | `pictura-codec::second_directory_reads_the_primary_frame` |
| `raf_short_header` | Unchanged | Width once | `pictura-codec::short_header_names_no_second_directory` |
| `raf_dbp_tiles` | A big-endian Bayer word section 5504 wide stored as eight 688-wide tiles, without and with `0xC000` | The plane; the stored rows | `pictura-codec::dbp_word_section_is_stored_in_eight_tiles` |
| `raf_xtrans` | Unchanged | Pattern, black, crop, neutral | `pictura-codec::xtrans_raf_takes_its_pattern_and_levels` |
| `raf_exposure_bias` | Unchanged | 0.72, 1.72, 0, 0 | `pictura-codec::xtrans_raf_takes_its_pattern_and_levels` |
| `raf_bayer` | Unchanged | RGGB | `pictura-codec::bayer_raf_is_rggb` |
| `raf_exr_layout` | Unchanged (TIFF sections) | Layouts read last first | `pictura-codec::upright_layouts_read_last_first` |
| `raf_hs10_cfa` | Unchanged | BGGR, RGGB, RGGB | `pictura-codec::hs10_plane_reads_as_bggr` |
| `raf_word_levels` | Unchanged | Levels by colour | `pictura-codec::word_section_levels_come_from_the_directory` |
| `raf_word_section_cfa` | Bayer word sections naming `0A 0B 09 08`, `08 09 0B 0A`, `09 0A 08 0B` | RGGB, normalized by position, demosaics | `pictura-codec::word_sections_are_rggb_whatever_their_layout` |
| `raf_wb_correction` | Word sections with `0x2FF0` 80/167/80/119 naming S5000, S2Pro, DBP, S5500, X-S20 | Red/blue 150/105, 150/105, 127/102, 167/119, 167/119 | `pictura-codec::word_section_white_balance_takes_libraw_correction` |
| `raf_tags` | Unchanged | Camera tags | `pictura-codec::raf_reports_camera_tags` |
| `raf_hostile` | Unchanged | No panic | `pictura-codec::hostile_rafs_fail_cleanly` |
| `raf_dng_pair` | Unchanged, opt-in corpus | Matches the DNG | `pictura-codec::raf_matches_its_dng_when_present` |
| `raf_corpus` | `PICTURA_RAW_CORPUS=…/fit-1739-all` | Every file reads | `pictura-codec::raf_corpus_reads_when_present` |
| `raf_upright_libraw` | `PICTURA_RAW_CORPUS=…/fit-1739-all` with rawpy, S5500 included | S5500 CFA RGGB and samples equal LibRaw's | `pictura-codec::upright_rafs_match_libraw_when_present` |
| `raf_superccd_repack` | Unchanged | LibRaw's cells | `pictura-codec::superccd_rafs_repack_onto_the_grid` |
| `raf_superccd_area` | Unchanged | Inset, `0x0121`, S2 Pro areas | `pictura-codec::superccd_active_area_follows_libraw` |
| `raf_superccd_libraw` | `PICTURA_RAW_CORPUS=…/fit-1739-all` with rawpy, DBP, S6000fd and S6500fd included | Every grid equal to LibRaw's (DBP 6560 × 6559, S6000fd 3592 × 3591) | `pictura-codec::superccd_rafs_match_libraw_when_present` |
| `raf_s6000_area` | SuperCCD word sections with a fitting inset and a smaller `0x0121` naming S6000fd, S6500fd (without and with `0xC000`) and S5600 | `0x0121` area for the first two, inset for the others | `pictura-codec::s6000_area_ignores_the_inset` |
| `raf_dbp_area` | A tiled SuperCCD word section 5504 × 3856 with an oversized inset and `0x0121` 2720 × 7680 | 6560 × 6559 grid, `fuji_width` 2720, orientation 6, LibRaw's cells | `pictura-codec::dbp_area_follows_libraw` |
| `raf_jpeg_matrices` | Synthetic RAFs naming each fitted body (DBP for GX680 and S5000 added; S5500, S7000 now paired) and `X-T99` | Lights as listed; X-T99 none | `pictura-codec::fujifilm_bodies_take_their_matrices` |
| `raf_regional_names` | Unchanged | Names share their body | `pictura-codec::fujifilm_regional_names_share_their_body` |
| `raf_jpeg_proxies` | Unchanged | Source fitted, proxy not; equal rows | `pictura-codec::fujifilm_proxies_take_their_sibling_rows` |
| `raf_film_rendering` | `python3 scripts/fit-camera-jpeg-matrices.py --self-check` | Unchanged | `fit-camera-jpeg-matrices::self_check` |
| `raf_preset_correction` | `python3 scripts/fit-camera-jpeg-matrices.py --self-check` | 150/105, 150/105, 127/102, 167/119, 167/119 | `fit-camera-jpeg-matrices::self_check` |
| `raf_jpeg_matrices_white` | Each fitted body's matrix responses as the neutral | Positive; light within 2 % | `pictura-codec::fujifilm_matrices_keep_white_neutral` |
| `raf_known_camera_decodes` | Unchanged | Decodes at 2000–12000 K | `pictura-codec::known_fujifilm_raf_decodes` |
| `raf_superccd_decodes` | Unchanged | Rotated size | `pictura-codec::fitted_superccd_raf_decodes_upright` |
| `raf_colour_corpus` | `PICTURA_RAW_CORPUS=…/fit-1739-all cargo test -p pictura-codec --test camera_raw raw_raf_colour::` | Every table body's file at 2000–12000 K | `pictura-codec::raf_corpus_colour_when_present` |
| `raf_jpeg_fits_generated` | Build `raw_jpeg_blocks`, run the fitter on `fit-1739-all`, then `gen-camera-matrices.py <rawtoaces-data> <D65 csv>`; `git diff` | No diff | manual: needs the sample raw files and the external datasets, which are not committed |
| `raf_render_matches_camera` | Open the DBP for GX680, S5000, S5500, F700, S7000, S2 Pro, S6000fd and S6500fd samples through File ▸ Open at their as-shot white balance; compare with their embedded JPEGs | Colours follow the camera's Provia rendering | manual: a visual judgement on files that are not committed |
