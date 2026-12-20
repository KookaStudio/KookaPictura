# codec/dng-metadata-update Specification

## Purpose
Update metadata and developed previews in an existing DNG while preserving its raw data and unrelated TIFF data.

## Requirements

### Requirement: DNG edits preserve the original raw data and unrelated tags

A DNG metadata or preview update SHALL leave raw image byte payloads, embedded originals, and unrelated TIFF tags byte-exact. The update SHALL retain the existing TIFF byte order and offset width. A damaged directory graph or a file that cannot represent the updated offsets SHALL be refused before publishing a replacement.

#### Scenario: Settings-only update preserves file data [dng_rewrite_metadata]

- **WHEN** a settings packet is inserted or replaced in a readable DNG
- **THEN** its XMP reads back with those settings, source pixels and unknown tag values are unchanged, and the original preview data is retained

#### Scenario: Preview update preserves file data [dng_rewrite_previews]

- **WHEN** a DNG's previews are updated from a different develop, including a DNG without an existing preview
- **THEN** the thumbnail and JPEG reflect the new develop, while the raw data, XMP, and unrelated tags are unchanged

#### Scenario: Byte order and directory placement are retained [dng_rewrite_container_layout]

- **WHEN** a big-endian classic DNG or a BigTIFF DNG is updated and read back
- **THEN** its layout is retained and retained directory entries still resolve their original values

#### Scenario: An invalid update is rejected before publication [dng_rewrite_invalid]

- **WHEN** a DNG update encounters a malformed directory reference
- **THEN** it reports an error and does not publish an update

### Requirement: Refresh every primary JPEG preview size

Update DNG Previews SHALL refresh each primary JPEG preview size and SHALL preserve alternate rendered previews and unrelated directories.

#### Scenario: Several JPEG variants share the same updated develop [dng_rewrite_multiple_primary_previews]

- **WHEN** a DNG contains primary JPEG variants and an alternate JPEG rendering
- **THEN** the primary JPEGs show the new develop at their respective sizes and the alternate payload is unchanged
