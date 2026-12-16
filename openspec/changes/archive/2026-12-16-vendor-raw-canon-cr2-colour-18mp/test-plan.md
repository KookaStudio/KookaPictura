# Test plan

This plan covers `vendor-raw-canon-cr2-colour-18mp` (#1865):
`codec/camera-matrices` (modified: the 18 MP Canon proxies of the EOS 600D,
and the CR2 camera-JPEG fit's colour-data layouts and review rejections).

**Fixtures.** Synthetic CR2s and NEFs are written in the test by
`tests/camera_raw/raw/cr2_builder.rs` and `tests/camera_raw/raw/nef_builder.rs`.
The fit and render rows need the raw.pixls.us and owner samples and the
external datasets, none of which are committed.

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `camera_matrices_proxies` | Synthetic NEFs naming the three Nikon proxies; synthetic CR2s naming the 550D, Rebel T2i, Kiss X4, 60D, 1200D, Rebel T5, Kiss X70, 7D, 600D, 7D Mark II, 1100D, Rebel T3 and Kiss X50 | Nikon proxies equal their siblings; each 18 MP name equals the 600D (matrices and illuminants); the 7D Mark II and 1100D names have none | `pictura-codec::proxy_bodies_take_their_siblings_matrices` |
| `cr2_18mp_camera_decodes` | Synthetic 60D (version 9) and 7D (version 7) CR2s with multipliers (2189, 1024, 1024, 1574) at entry 63, through `decode_raw_source` | Each decodes; as-shot equals `as_shot_transform`, 2000–12000 K | `pictura-codec::canon_18mp_cr2_decodes` |
| `cr2_18mp_render_matches_camera` | Open the 550D, 60D, Rebel T5 and 1200D samples through File ▸ Open at their as-shot white balance; compare beside their embedded JPEGs | Hues follow the camera's rendering (tone, saturation and lens corrections aside) | manual: a visual judgement on files that are not committed |
| `cr2_jpeg_matrices` | Unchanged G1 X Mark III lookup | One matrix, under 20; second illuminant and matrix empty | `pictura-codec::g1_x_mark_iii_takes_its_matrix` |
| `cr2_jpeg_matrices_white` | Unchanged G1 X Mark III white test | Neutral positive; 5503 K within 2 % | `pictura-codec::g1_x_mark_iii_matrix_keeps_white_neutral` |
| `cr2_jpeg_camera_decodes` | Unchanged G1 X Mark III decode test | Decodes; as-shot equals `as_shot_transform`, 2000–12000 K | `pictura-codec::g1_x_mark_iii_cr2_decodes` |
| `cr2_jpeg_fits_generated` | Build `raw_jpeg_blocks`; run `fit-camera-jpeg-matrices.py` on copies of the CR2 samples `camera-jpeg-fits.json` names (raw.pixls.us 550D, 60D, 1200D, Rebel T5, 1100D, Rebel T3; owner `RAW_CANON_EOS_1100D.CR2`; `canon_g1_x_mk3*.cr2`), then `gen-camera-matrices.py <rawtoaces-data> <D65 csv>`; `git diff` | No diff | manual: needs the sample raw files and the external datasets, which are not committed |
| `cr2_render_matches_camera` | Unchanged: open `canon_g1_x_mk3_pic2.cr2` through File ▸ Open at its as-shot white balance; compare beside its embedded JPEG | Colours follow the camera's rendering (tone, lens corrections and clipped highlights aside) | manual: a visual judgement on a file that is not committed |
