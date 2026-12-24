## ADDED Requirements

### Requirement: Save settings share a typed schema

The app SHALL use Rust defaults and validation for restored and submitted save fields. The bridge SHALL exchange typed values and separate transient controls from persistent settings.

#### Scenario: Bounds apply before conversion [save-schema-bounds]

- **WHEN** a session or typed submission supplies out-of-range values
- **THEN** TGA depth clamps to 16 through 32, PICT resolution becomes 16 for values up to 16 and 32 otherwise, JPEG 2000 tile size clamps to 0 through 32768 and target KiB to 0 through 1048576

#### Scenario: Restore old settings [save-schema-restore]

- **WHEN** a legacy session supplies TIFF compression 1 and omits other settings
- **THEN** TIFF uses LZW and missing fields use the dialog defaults

#### Scenario: One-shot controls stay local [save-schema-once]

- **WHEN** JPEG 2000 is staged for a copy or single save with a profile override
- **THEN** only that operation sees the override and ordinary settings remain independent

### Requirement: Save rows follow codec facts

The shell SHALL derive format order, identity, kind, aliases and canonical suffix from the codec and supply translated labels and filter presentation.

#### Scenario: Every codec format appears [save-schema-catalog]

- **WHEN** the Save As filters are constructed
- **THEN** each codec ordinal has one matching row including DCS with its shared EPS suffix
