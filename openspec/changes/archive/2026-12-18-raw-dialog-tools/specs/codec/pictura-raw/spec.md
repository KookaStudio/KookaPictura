## ADDED Requirements

### Requirement: Raw tool state in settings

`PicturaRawSettings` SHALL carry a `RawTools` value serialized as `PkOp` in the
Fltr/text codec and as `crs:PicturaTools` in Camera Raw XMP, omitting the key
when the state is empty.

#### Scenario: Raw tools round-trip [raw_tools_pk_op_round_trip]

- **WHEN** settings carry rotation, crop/straighten, spots, red-eye regions and local adjustments
- **THEN** the text format and Fltr codec decode the same tool state and XMP reads/writes it
