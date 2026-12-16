# Test plan

This plan covers `vendor-raw-canon-cr2-colour-18mp` (#1865):
`codec/camera-matrices` (modified: the 18 MP Canon proxies of the EOS 600D,
and the CR2 camera-JPEG fit's colour-data layouts and review rejections) and
`codec/vendor-raw-containers` (modified: the EOS 7D's 5360 × 3516 plane takes
the 18 MP sensor's phase).

**Fixtures.** Synthetic CR2s and NEFs are written in the test by
`tests/camera_raw/raw/cr2_builder.rs` and `tests/camera_raw/raw/nef_builder.rs`.
The fit and render rows need the raw.pixls.us and owner samples and the
external datasets, none of which are committed.

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `camera_matrices_proxies` | Synthetic NEFs naming the three Nikon proxies; synthetic CR2s naming the 550D, Rebel T2i, Kiss X4, 60D, 1200D, Rebel T5, Kiss X70, 7D, 600D, 7D Mark II, 1100D, Rebel T3 and Kiss X50 | Nikon proxies equal their siblings; each 18 MP name equals the 600D (matrices and illuminants); the 7D Mark II and 1100D names have none | `pictura-codec::proxy_bodies_take_their_siblings_matrices` |
| `cr2_18mp_camera_decodes` | Synthetic 60D (version 9) and 7D (version 7) CR2s with multipliers (2189, 1024, 1024, 1574) at entry 63, through `decode_raw_source` | Each decodes; as-shot equals `as_shot_transform`, 2000–12000 K | `pictura-codec::canon_18mp_cr2_decodes` |
| `cr2_18mp_render_matches_camera` | Open the 550D, 60D, Rebel T5 and 1200D samples through File ▸ Open at their as-shot white balance; compare beside their embedded JPEGs | Hues follow the camera's rendering (tone, saturation and lens corrections aside) | manual: a visual judgement on files that are not committed |
| `cr2_levels` | Unchanged masked-border test | Active size; each sample normalized by its position's black | `pictura-codec::masked_border_sets_the_black` |
| `cr2_tags` | Unchanged tags test | Tags reported; RGGB at an even corner, shifted at odd ones; demosaic accepts it | `pictura-codec::cr2_reports_camera_tags` |
| `cr2_18mp_phase` | Synthetic CR2s: 5344 × 3516 planes at (152, 56) and (153, 56), a 5360 × 3516 plane at (168, 56) (the EOS 7D's), and a 5280 × 3528 plane at (84, 64); the phase function for the same geometries | GBRG, BGGR, GBRG, RGGB | `pictura-codec::cr2_18mp_plane_takes_its_phase`, `pictura-codec::phase_by_plane_geometry` |
| `cr2_hostile` | Unchanged hostile-file test | Errors, no panic | `pictura-codec::hostile_cr2s_fail_cleanly` |
| `cr2_corpus` | `PICTURA_RAW_CORPUS` = the #1476 corpus plus two full-size EOS 7D CR2s from raw.pixls.us (`RAW_CANON_EOS_7D-raw.CR2`, `_MG_0001.CR2`) | Each reads, not flat, greens agree, and the reported phase scores best against the preview; before the fix the 7D's greens disagreed | `pictura-codec::cr2_corpus_reads_when_present` (opt-in corpus) |
| `cr2_white_ceiling` | Unchanged white-ceiling test | Identical samples at the 14-bit white | `pictura-codec::colour_data_white_levels_leave_cr2_samples` |
| `cr2_jpeg_matrices` | Unchanged G1 X Mark III lookup | One matrix, under 20; second illuminant and matrix empty | `pictura-codec::g1_x_mark_iii_takes_its_matrix` |
| `cr2_jpeg_matrices_white` | Unchanged G1 X Mark III white test | Neutral positive; 5503 K within 2 % | `pictura-codec::g1_x_mark_iii_matrix_keeps_white_neutral` |
| `cr2_jpeg_camera_decodes` | Unchanged G1 X Mark III decode test | Decodes; as-shot equals `as_shot_transform`, 2000–12000 K | `pictura-codec::g1_x_mark_iii_cr2_decodes` |
| `cr2_jpeg_fits_generated` | Build `raw_jpeg_blocks`; run `fit-camera-jpeg-matrices.py` on copies of the CR2 samples `camera-jpeg-fits.json` names (raw.pixls.us 550D, 60D, 1200D, Rebel T5, 1100D, Rebel T3; owner `RAW_CANON_EOS_1100D.CR2`; `canon_g1_x_mk3*.cr2`), then `gen-camera-matrices.py <rawtoaces-data> <D65 csv>`; `git diff` | No diff | manual: needs the sample raw files and the external datasets, which are not committed |
| `cr2_render_matches_camera` | Unchanged: open `canon_g1_x_mk3_pic2.cr2` through File ▸ Open at its as-shot white balance; compare beside its embedded JPEG | Colours follow the camera's rendering (tone, lens corrections and clipped highlights aside) | manual: a visual judgement on a file that is not committed |
