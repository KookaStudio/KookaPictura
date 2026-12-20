# Spec delta

## ADDED Requirements

### Requirement: Write a newly converted external record

The writer SHALL replace only the supported embedded source record selected for conversion with a direct local external record. It SHALL retain the UUID, placed descriptors, and unrelated records and preserve a usable layer preview on every instance. The authored record SHALL use the recognized `liFE` version 4 layout with an empty cache, a losslessly round-trippable local file URL `fullPath`, a document-relative `relPath` when known, and the exported file size and UTC modification time, in a correctly framed PSD or PSB tag. Its exact local path and source revision SHALL survive reopening. If the embedded record or placed descriptors have not yet been materialized, the writer SHALL refuse conversion without changing the document. No raw copy of the external source SHALL be stored in the new record.

#### Scenario: Converted source round-trips without its external file [linked_convert_roundtrip]
- **WHEN** a converted document is written as PSD and PSB and reopened with the target file absent
- **THEN** the stored path, revision, shared identity, saved previews, and unrelated records are preserved, and the converted record contains no source payload
