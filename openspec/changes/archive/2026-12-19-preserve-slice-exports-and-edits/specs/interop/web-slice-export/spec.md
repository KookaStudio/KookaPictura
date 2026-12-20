## ADDED Requirements

### Requirement: Slice export preserves existing files

The exporter SHALL derive each image filename by resolving naming collisions across the complete export layout before filtering to Selected Slices. The exporter SHALL obtain confirmation before replacing any existing output file and SHALL leave every output file untouched when the replacement is declined.

#### Scenario: Subset exports preserve duplicate names without overwrites [sfw_share_export_folder]
- **WHEN** two selected-slice exports in a shared destination select different slices with the same custom name and format
- **THEN** each HTML file refers to a distinct image and exporting the second slice preserves the first image

#### Scenario: Declining a replacement preserves the destination [sfw_decline_replacement]
- **WHEN** any planned output file exists and the user declines replacement
- **THEN** existing files remain intact and the export creates no additional files
