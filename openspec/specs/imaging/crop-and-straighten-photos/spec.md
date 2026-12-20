# Crop and Straighten Photos Specification

## Purpose

Separate photos on a scanned sheet into individual straightened image documents.

## Requirements

### Requirement: Split scanned photos

File > Automate > Crop And Straighten Photos SHALL run without a dialog and split a scan with separated photos on a uniform background into separate straightened documents when the photos have connected, contrasting outlines. The source SHALL have at most one simple pixel layer without masks, effects, advanced blending or extra layer blocks; other stacks SHALL be refused before rendering. This approximation does not cover every scan. Detection and straightening are approximations, not verified Adobe parity. Outputs SHALL be flattened composite documents and SHALL be staged before publication. Failure SHALL leave the source and open-document list unchanged.

#### Scenario: Separated tilted photos [cs_split]
- **WHEN** the command runs on a scan of two tilted, distinct photographs with connected contrasting outlines and asymmetric textured interiors separated by at least 8 pixels of uniform background
- **THEN** it creates one document per photograph, with recovered angle within 2 degrees, dimensions within 3 pixels and interior markers preserved in their correct relative positions

### Requirement: Split the selected image

Invoking the command with Alt/Option SHALL separate only the selected image when the selection intersects exactly one detected photo; absent or ambiguous selections SHALL report failure without output.

#### Scenario: Select one photo [cs_selected]
- **WHEN** a user selects one photo on a multi-photo scan and invokes the command with Alt/Option
- **THEN** only that photo is separated

#### Scenario: Ambiguous selection [cs_ambiguous]
- **WHEN** Alt/Option is used with a selection intersecting multiple photos
- **THEN** the command reports failure and opens no documents

#### Scenario: No candidates [cs_failure]
- **WHEN** no candidate photo can be detected
- **THEN** the command reports failure and leaves the source and open-document list unchanged

#### Scenario: No selection or no intersection [cs_no_selection]
- **WHEN** Alt/Option is used without a selection or with a selection intersecting no candidate
- **THEN** the command reports failure and opens no documents

#### Scenario: Staged output failure [cs_rollback]
- **WHEN** producing one of several detected outputs fails
- **THEN** no output is opened and the source and open-document list remain unchanged

#### Scenario: Memory admission refusal [cs_memory]
- **WHEN** the scan composite, detector or staged outputs cannot be admitted under the memory governor
- **THEN** the command reports failure and opens no documents, leaving the source unchanged

#### Scenario: Complex stack is refused [cs_complex_stack]
- **WHEN** a scan contains nested groups or another unsupported complex layer stack, even under constrained memory
- **THEN** the command reports that the source must be flattened before processing and opens no documents

#### Scenario: Excessive candidate count [cs_candidate_limit]
- **WHEN** more than 256 foreground components meet the photo candidate threshold
- **THEN** the command reports failure without opening documents or changing the source
