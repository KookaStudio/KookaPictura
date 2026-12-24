# codec/adjustment-parameters Specification

## Purpose

Give adjustment editors typed access to PSD parameters while preserving data outside the edited field.

## Requirements

### Requirement: Codec parameter descriptions

The codec SHALL expose a typed schema for each editable adjustment block. Properties SHALL obtain the ordered control keys, labels, groups, kinds, bounds, precision, units, defaults, values and edit operations from this schema without interpreting PSD offsets or scalar encodings.

#### Scenario: Every editable kind retains its controls

- **WHEN** a caller describes each editable block for the applicable document mode and version
- **THEN** the resulting page matches the existing controls and reset values, including conditional fields, grouped channels, preset choices and the dedicated Curves editor

### Requirement: Typed adjustment edits

The codec SHALL share field definitions between decoding and parameter access. A field patch MUST clamp to its declared range, preserve unrelated bytes or descriptor items and reject an undecodable result. The schema SHALL distinguish operations requiring a dedicated encoder.

#### Scenario: Edits address the requested parameter

- **WHEN** each patchable parameter is changed independently and the block is decoded
- **THEN** the selected value reflects the declared representation and range, and neighboring records and unknown data survive

#### Scenario: Invalid edits leave the source intact

- **WHEN** a caller requests an unavailable field or crosses Levels input black past white
- **THEN** the edit fails without changing the source block

#### Scenario: Dedicated operations retain their semantics

- **WHEN** a caller switches Use Legacy or RGB Monochrome, selects a Color Lookup preset, edits curve points or resets Hue/Saturation
- **THEN** the resulting block decodes with the same mode, preset, channel points or neutral settings as the existing editor operation
