# document/pictura-raw-job Specification

## Purpose
Runs Filter > Pictura Raw… as a cancellable document job off the GUI thread, landing one history state with the same pixels as the synchronous apply.

## Requirements

### Requirement: Pictura Raw applies as a cancellable document job

Filter > Pictura Raw… SHALL apply its settings on a worker as a document job,
whatever the document size, for both an embedded smart object (retained
camera-raw smart filter) and a plain raster layer (destructive filter). The
start call SHALL return without waiting for the filter. The document and
history SHALL change only when the job lands, as exactly one "Pictura Raw"
history state, with the same pixels the synchronous
`apply_pictura_raw_filter` produces. While the job runs the GUI SHALL keep
processing events; after 250 ms the progress window SHALL show with a Cancel
button. Cancelling, a refused target, or a document edited while the job ran
SHALL leave the document and history unchanged. The synchronous
`apply_pictura_raw_filter` used by the API SHALL keep applying at once.

#### Scenario: The start call returns at once and lands the synchronous result [prj_parity]

- **WHEN** the same settings are applied to identical documents, once with `apply_pictura_raw_filter` and once with `start_pictura_raw_job` while the job engine is held, for a smart-object target and for a raster target
- **THEN** the start call returns true with the job still running and no new history state, and after the job lands each document has one "Pictura Raw" state and both composites are identical

#### Scenario: A slow apply shows the progress window [prj_progress]

- **WHEN** the menu command's apply is still running after 250 ms
- **THEN** the progress window is visible, a GUI timer keeps firing, and exactly one "Pictura Raw" state is recorded once the job lands

#### Scenario: Cancel leaves the document unchanged [prj_cancel]

- **WHEN** Cancel is pressed in the progress window while the apply runs on a smart object
- **THEN** the history count, the composite and the layer's stored Pictura Raw settings are unchanged

#### Scenario: An ineligible target starts no job [prj_refusal]

- **WHEN** the job is started on a group
- **THEN** the start call returns false, no job is pending, and no history state is recorded
