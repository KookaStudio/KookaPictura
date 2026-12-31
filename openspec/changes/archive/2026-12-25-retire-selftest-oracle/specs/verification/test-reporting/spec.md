## MODIFIED Requirements

### Requirement: One in-process self-test capture preserves the unique check set

The unified report SHALL launch one application smoke process with `two_layers.psd` and report every migrated GUI and document check through Qt Test JUnit. The smoke process SHALL retain platform, image, GPU, white scratch and layered composition checks with stable failure codes, and SHALL emit a single SUMMARY. Qt Test SHALL preserve ordering and distinguish failures from unavailable facilities.

#### Scenario: One process produces one summary [tr_single_document_capture]

- **WHEN** the headless application smoke runs with the two-layer fixture
- **THEN** the capture ends with exactly one SUMMARY and includes both scratch and composition results

#### Scenario: The combined capture keeps the legacy unique checks [tr_unique_checks_preserved]

- **WHEN** the full offscreen suite runs
- **THEN** each migrated check is identified by its name in Qt Test, including a failure discovered after preliminary diagnostics

#### Scenario: Mode-specific checks stay mutually exclusive [tr_mode_conditional_checks]

- **WHEN** the application runs without a fixture
- **THEN** it checks the scratch image and omits the layered checks
