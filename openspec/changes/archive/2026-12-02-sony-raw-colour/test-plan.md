| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| sony_matrices_lookup | Read synthetic files from seeded models, aliases, the ILCE-6300 and an unknown model. | Measured rows and aliases are kept, the ILCE-6300 takes its qualified daylight and tungsten matrices, and the unknown model has no matrix. | `pictura-codec::known_sony_models_take_fitted_matrices` |
| arw_known_camera_decodes | Decode seeded synthetic ARW with known as-shot multipliers. | Recorded neutral and plausible temperature. | `pictura-codec::known_camera_arw_decodes` |
| arw_colour_corpus | Develop a synthetic ARW with one matrix, then run the corpus test with representative one-matrix, two-matrix and unsupported-model files. | Known models develop, unknown colour is refused. | `pictura-codec::arw_corpus_colour_when_present`, `pictura-codec::single_matrix_arw_develops` |
| sony_fit_holdout | Score both a matching holdout and a different colour response and insufficient chroma against one training matrix. | Matching holdout passes. Biased and low-colour holdouts fail. | `sony-raw-calibration::check_holdout` |
| sony_fit_input | Exercise oversize manifest, invalid license, repeated hashes or dates, wrong model, unsupported preview metadata and creative style; run the raw_jpeg_blocks example test for partly clipped blocks. | No colour matrix for each inadmissible input. | `sony-raw-calibration::check_admission`, `pictura-codec::sony_jpeg_clipping_counts_pixels` |
| sony_source_priority | Supply a measured key, a complete fit, and a fit missing evidence to the selector. | Measured wins, a qualified fit is eligible, incomplete fit is refused. | `gen-camera-matrices::check_sony_jpeg_selection` |
| sony_corpus_review | Compare license and checksum with the catalog, inspect both captures side by side, reconcile results with the issue list. | Each promotion has a reusable and independent pair. Every uncovered body is listed. | manual: scene independence and provenance require human review |

Reviewer smoke. Open either licensed ILCE-6300 pilot ARW through File > Open and confirm the RAW preview and resulting RGB document render in colour.
