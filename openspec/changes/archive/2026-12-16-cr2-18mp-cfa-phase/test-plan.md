# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `cr2_levels` | Read a 12-bit CR2 with a masked border of a different level per 2 × 2 position. | Active size; each sample normalized by its position's black. | `pictura-codec::masked_border_sets_the_black` |
| `cr2_tags` | Read a tagged CR2 with even and odd active corners. | Tags reported; RGGB at an even corner, shifted at odd ones; demosaic accepts it. | `pictura-codec::cr2_reports_camera_tags` |
| `cr2_18mp_phase` | Read synthetic CR2s: 5344 × 3516 planes with active corners (152, 56) and (153, 56), and a 5280 × 3528 plane at (84, 64); the phase function for the same geometries. | GBRG, BGGR, RGGB. | `pictura-codec::cr2_18mp_plane_takes_its_phase`, `pictura-codec::phase_by_plane_geometry` |
| `cr2_hostile` | Cut a CR2 at every length; bad slices; active area outside the plane; frame over budget. | Errors, no panic. | `pictura-codec::hostile_cr2s_fail_cleanly` |
| `cr2_corpus` | `PICTURA_RAW_CORPUS` = a directory of one CR2 per body: 550D, 600D, Rebel T3i, 60D, 1200D, Rebel T5, 1100D, 650D, 760D (raw.pixls.us). | Each reads, not flat, greens agree, and the reported phase scores best against the preview. | `pictura-codec::cr2_corpus_reads_when_present` (opt-in corpus) |
| `cr2_white_ceiling` | Read a CR2 with and without version-15 colour data that records white levels. | Identical samples at the 14-bit white. | `pictura-codec::colour_data_white_levels_leave_cr2_samples` |
| `camera_matrices_lookup` | Read synthetic CR2s that name the 5DS, 5DS R, the three 400D names, 1Ds Mark III and the three 600D names. | Both matrices for each; the 600D names share one pair. | `pictura-codec::known_canon_models_take_fitted_matrices` |
| `camera_matrices_unknown` | Read a 450D, a Nikon-make "EOS 5DS" and no make/model. | No matrices; the 450D is refused naming camera colour. | `pictura-codec::unknown_cameras_keep_no_matrices` |
| `camera_matrices_white` | Build each table camera's as-shot transform for its matrices' white responses, the 600D included. | 6504 K and 2856 K within 2 %. | `pictura-codec::fitted_matrices_keep_white_neutral` |
| `camera_matrices_generated` | Clone rawtoaces-data at the pinned commit, download the CIE D65 CSV, run `python3 scripts/gen-camera-matrices.py <data> <csv>`, `git diff` | No diff in the generated tables | manual: needs the external datasets, which are not vendored |
| 600D opens in colour | Open the 600D sample in the real app (Pictura Raw dialog). | No magenta cast; neutral greys look neutral. | manual: visual judgement of colour on a real file |
