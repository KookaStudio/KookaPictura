## MODIFIED Requirements

### Requirement: The matrix table seeds Sony bodies

The generated table SHALL retain the pinned rawtoaces Sony bodies and aliases. Lawfully reusable camera-specific measured calibration SHALL take precedence over a JPEG fit. A Sony JPEG fit SHALL be labelled approximate and admitted only with per-file provenance and successful validation on an independent capture from the same model. Detectable creative processing, unsuitable clipped or low-colour samples and a failing holdout SHALL keep a fit out of the table. An ARW's as-shot neutral SHALL come from the multipliers of `codec/vendor-raw-containers`. Sony models without a qualified source SHALL keep no matrices. The issue's model inventory SHALL record uncovered bodies.

#### Scenario: Sony models get both matrices [sony_matrices_lookup]

- **WHEN** synthetic ARWs name the seeded Sony bodies, aliases, the ILCE-6300, and a model absent from the table
- **THEN** the seeded bodies keep both measured illuminants, alias and distinct-model relationships hold, the ILCE-6300 takes the qualified approximate matrices under illuminants 9 and 24, and the unknown body has no matrix

#### Scenario: A known camera's ARW decodes [arw_known_camera_decodes]

- **WHEN** a synthetic seeded ARW records valid as-shot multipliers
- **THEN** it develops using the recorded neutral and produces a temperature in 2000 K to 12000 K

#### Scenario: Real ARW files take colour [arw_colour_corpus]

- **WHEN** `PICTURA_RAW_CORPUS` names a directory of user-supplied ARWs
- **THEN** readable files with one or two matrices develop and give a plausible as-shot temperature, and readable files without a matrix are refused as unsupported camera colour

#### Scenario: A JPEG fit qualifies only after holdout validation [sony_fit_holdout]

- **WHEN** a qualified training capture yields an acceptable fit
- **THEN** the fit is rejected if the independent held-out capture exceeds the fixed error thresholds or lacks adequate usable colour

#### Scenario: Unsuitable or unlicensed input does not produce a fit [sony_fit_input]

- **WHEN** the local manifest is over its limit, lacks per-file evidence or repeats a capture, or a sample shows detectable creative processing or insufficient unclipped blocks
- **THEN** the tool refuses the invalid input or records a rejection before emitting matrices

#### Scenario: Measured calibration takes precedence [sony_source_priority]

- **WHEN** the matrix generator receives candidates for a Sony body
- **THEN** a measured entry takes precedence and an incomplete JPEG fit cannot become a shipped row

#### Scenario: Independent captures and coverage are reviewed [sony_corpus_review]

- **WHEN** the explicitly bounded calibration batch is prepared
- **THEN** each used file's license and capture independence are checked, and every issue model is accounted for as covered or uncovered
