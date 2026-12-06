# Test plan

This plan covers `vendor-raw-raf-provia-gaps` (#1739):
`codec/vendor-raw-containers` (modified: packed data past its last row, the
HS10's BGGR plane) and `codec/camera-matrices` (modified: four new fits and
nine new same-sensor proxies).

**Fixtures.** Synthetic RAFs are written in the test by
`tests/camera_raw/raw/raf_builder.rs`. Corpus rows and the fit row read
sample files that are never committed. `~/Downloads/PHOTOSHOP/RAW/FujiFilm/fit-1739-all`
links every Fujifilm sample `camera-jpeg-fits.json` names. The generator
also needs rawtoaces-data and the CIE D65 table.

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `raf_words` | Unchanged | Words decode exactly | `pictura-codec::raf_words_decode_exactly` |
| `raf_packed` | Unchanged | Packed rows decode exactly | `pictura-codec::packed_rafs_decode_exactly` |
| `raf_packed_tail` | 12-bit LSB and `0xF006` = 1 planes whose `0xF008` counts a row less 4 bytes extra | Samples normalized as without the tail | `pictura-codec::packed_data_counted_past_its_last_row_decodes` |
| `raf_compressed` | Unchanged | Refused naming the compressed-data header | `pictura-codec::headerless_short_rafs_are_refused` |
| `raf_unsupported` | Rows of 15 words with data a row over, and two rows and 4 bytes over | Unsupported, naming the layout | `pictura-codec::raf_variants_are_refused` |
| `raf_word_section` | Unchanged | Word sections decode | `pictura-codec::word_section_rafs_decode_exactly` |
| `raf_second_frame` | Unchanged | Same image | `pictura-codec::second_directory_reads_the_primary_frame` |
| `raf_short_header` | Unchanged | Width once | `pictura-codec::short_header_names_no_second_directory` |
| `raf_xtrans` | Unchanged | Pattern, black, crop, neutral | `pictura-codec::xtrans_raf_takes_its_pattern_and_levels` |
| `raf_exposure_bias` | Unchanged | 0.72, 1.72, 0, 0 | `pictura-codec::xtrans_raf_takes_its_pattern_and_levels` |
| `raf_bayer` | Unchanged | RGGB | `pictura-codec::bayer_raf_is_rggb` |
| `raf_exr_layout` | Unchanged | Layouts read last first | `pictura-codec::upright_layouts_read_last_first` |
| `raf_hs10_cfa` | Bayer `0A 0B 09 08` RAFs: 3664 wide without `0xC000`, 3664 with it, 3666 without | BGGR, RGGB, RGGB | `pictura-codec::hs10_plane_reads_as_bggr` |
| `raf_word_levels` | Unchanged | Levels by colour | `pictura-codec::word_section_levels_come_from_the_directory` |
| `raf_tags` | Unchanged | Camera tags | `pictura-codec::raf_reports_camera_tags` |
| `raf_hostile` | Unchanged | No panic | `pictura-codec::hostile_rafs_fail_cleanly` |
| `raf_dng_pair` | Unchanged, opt-in corpus | Matches the DNG | `pictura-codec::raf_matches_its_dng_when_present` |
| `raf_corpus` | `PICTURA_RAW_CORPUS=…/fit-1739-all`, HS10 included | Every file reads | `pictura-codec::raf_corpus_reads_when_present` |
| `raf_upright_libraw` | `PICTURA_RAW_CORPUS=…/fit-1739-all` with rawpy | HS10 CFA BGGR and samples equal LibRaw's | `pictura-codec::upright_rafs_match_libraw_when_present` |
| `raf_jpeg_matrices` | Synthetic RAFs naming each fitted body (HS10, X20, S2 Pro, X-T2 added) and `X-T99` | Lights as listed; X-T99 none | `pictura-codec::fujifilm_bodies_take_their_matrices` |
| `raf_regional_names` | Unchanged | Names share their body | `pictura-codec::fujifilm_regional_names_share_their_body` |
| `raf_jpeg_proxies` | Synthetic RAFs naming each of the 26 proxies and its source | Source fitted, proxy not; equal rows | `pictura-codec::fujifilm_proxies_take_their_sibling_rows` |
| `raf_film_rendering` | `python3 scripts/fit-camera-jpeg-matrices.py --self-check` | Unchanged | `fit-camera-jpeg-matrices::self_check` |
| `raf_jpeg_matrices_white` | Each fitted body's matrix responses as the neutral | Positive; light within 2 % | `pictura-codec::fujifilm_matrices_keep_white_neutral` |
| `raf_known_camera_decodes` | Unchanged | Decodes at 2000–12000 K | `pictura-codec::known_fujifilm_raf_decodes` |
| `raf_superccd_decodes` | Unchanged | Rotated size | `pictura-codec::fitted_superccd_raf_decodes_upright` |
| `raf_colour_corpus` | `PICTURA_RAW_CORPUS=…/fit-1739-all cargo test -p pictura-codec --test camera_raw raw_raf_colour::` | Every table body's file at 2000–12000 K | `pictura-codec::raf_corpus_colour_when_present` |
| `raf_jpeg_fits_generated` | Build `raw_jpeg_blocks`, run the fitter on `fit-1739-all`, then `gen-camera-matrices.py <rawtoaces-data> <D65 csv>`; `git diff` | No diff | manual: needs the sample raw files and the external datasets, which are not committed |
| `raf_render_matches_camera` | Open the HS10, X20, S2 Pro and X-T2 samples through File ▸ Open at their as-shot white balance; compare with their embedded JPEGs | Colours follow the camera's Provia rendering | manual: a visual judgement on files that are not committed |
