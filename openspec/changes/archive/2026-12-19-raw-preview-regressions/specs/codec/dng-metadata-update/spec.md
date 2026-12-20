## ADDED Requirements

### Requirement: Refresh every primary JPEG preview size

Update DNG Previews SHALL refresh each primary JPEG preview size and SHALL preserve alternate rendered previews and unrelated directories.

#### Scenario: Several JPEG variants share the same updated develop [dng_rewrite_multiple_primary_previews]

- **WHEN** a DNG contains primary JPEG variants and an alternate JPEG rendering
- **THEN** the primary JPEGs show the new develop at their respective sizes and the alternate payload is unchanged
