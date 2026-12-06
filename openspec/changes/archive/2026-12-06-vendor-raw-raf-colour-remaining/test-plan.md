# Test plan

This plan covers `vendor-raw-raf-colour-remaining` (#1622):
`codec/camera-matrices` (modified: Fujifilm Provia-only fits, regional
names and same-sensor proxies).

**Fixtures.** Synthetic RAFs are written in the test by
`tests/camera_raw/raw/raf_builder.rs`; the fitter's self-check writes its own
JPEG Exif segments. The corpus and fit rows read raw.pixls.us samples,
opt-in and never committed (`~/Downloads/PHOTOSHOP/RAW/FujiFilm/fit-1622-all`
links every sample `camera-jpeg-fits.json` names), and the generator also
needs rawtoaces-data and the CIE D65 table.

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `raf_jpeg_matrices` | Synthetic RAFs naming each of the 45 fitted bodies, and `X-T99` | Lights as listed; X-T30 ≠ X-T4; X-T99 none | `pictura-codec::fujifilm_bodies_take_their_matrices` |
| `raf_regional_names` | Synthetic RAFs naming S5200/S5600, S6000fd/S6500fd, HS30EXR/HS33EXR | Body has matrices; name equals body | `pictura-codec::fujifilm_regional_names_share_their_body` |
| `raf_jpeg_proxies` | Synthetic RAFs naming each of the 17 proxies and its source | Source fitted, proxy not; equal matrices and lights | `pictura-codec::fujifilm_proxies_take_their_sibling_rows` |
| `raf_film_rendering` | `python3 scripts/fit-camera-jpeg-matrices.py --self-check` (gate `camera-fit`) | Film mode and saturation rejected by name; standard, untagged, non-Fujifilm and Exif-less accepted | `fit-camera-jpeg-matrices::self_check` |
| `raf_jpeg_matrices_white` | Each fitted body's matrix responses as the as-shot neutral | Positive; light within 2 % | `pictura-codec::fujifilm_matrices_keep_white_neutral` |
| `raf_known_camera_decodes` | Unchanged X-T3 decode test (now a proxy body) | Decodes; as-shot equals `as_shot_transform`, 2000–12000 K | `pictura-codec::known_fujifilm_raf_decodes` |
| `raf_superccd_decodes` | Unchanged S7000 decode test | Rotated size; 2000–12000 K | `pictura-codec::fitted_superccd_raf_decodes_upright` |
| `raf_colour_corpus` | `PICTURA_RAW_CORPUS=~/Downloads/PHOTOSHOP/RAW/FujiFilm/fit-1622-all cargo test -p pictura-codec --test camera_raw raw_raf_colour::raf_corpus_colour` | Every table body's file decodes at 2000–12000 K | `pictura-codec::raf_corpus_colour_when_present` |
| `raf_jpeg_fits_generated` | Build `raw_jpeg_blocks`, run `fit-camera-jpeg-matrices.py` on `fit-1622-all`, then `gen-camera-matrices.py <rawtoaces-data> <D65 csv>`; `git diff` | No diff | manual: needs the sample raw files and the external datasets, which are not committed |
| `raf_render_matches_camera` | Open the X-T5, X-S10, GFX 100 and X-M1 samples through File ▸ Open at their as-shot white balance; compare beside their embedded JPEGs | Colours follow the camera's Provia rendering (tone and lens corrections aside) | manual: a visual judgement on files that are not committed |
