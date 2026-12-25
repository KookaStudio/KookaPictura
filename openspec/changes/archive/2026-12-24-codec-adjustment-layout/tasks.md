# Tasks

## 1. Capture the editor contract

- [x] 1.1 Write schema_covers_every_editable_adjustment with independent expectations for all editable kinds and layout variants.
- [x] 1.2 Write schema_edits_address_each_field and schema_rejects_invalid_edits to check decoded targets, preservation, clamping and rejected changes.
- [x] 1.3 Write schema_preserves_special_operations covering each dedicated operation in the plan.

## 2. Share parameter definitions

- [x] 2.1 Add documented typed codec metadata and accessors for binary and descriptor fields. Share their definitions with decoders and check against schema_edits_address_each_field.
- [x] 2.2 Resolve mode, version, group and dedicated operation metadata in the codec. Check availability with schema_covers_every_editable_adjustment.
- [x] 2.3 Adapt render pages, edits and resets to consume the schema. Remove raw field handling from adjustment_params.rs and check rejection and dedicated operation tests.

## 3. Integration

- [x] 3.1 Run the codec and render editor, decoder and round-trip suites and confirm all planned scenarios pass.
