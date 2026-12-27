# interop/content-credentials Specification

## Purpose

Define offline source credential status and disclosure before rendered output loses those credentials.

## Requirements

### Requirement: Inspect original raster credentials offline

The application SHALL check embedded C2PA in JPEG and PNG locally, without fetching external resources, and report the input status separately from edited output. Credential errors MUST leave decodable pixels available.

#### Scenario: Signed source and trust
- **WHEN** a signed JPEG or PNG is opened
- **THEN** the application reports verified integrity with signer trust shown separately

#### Scenario: Failed integrity
- **WHEN** the embedded manifest is malformed or the signed bytes have changed
- **THEN** the application reports invalid credentials

#### Scenario: Absent or unsupported
- **WHEN** the input has no credentials, references a remote manifest or uses an unsupported format
- **THEN** absence is distinct from unsupported verification and no remote request occurs

### Requirement: Disclose loss on output

Rendered saves and exports MUST NOT sign or preserve source credentials. Interactive document Save, Save As, Save a Copy, Export As, Quick Export and Save for Web SHALL warn before proceeding when credentials were detected.

#### Scenario: Cancel credential loss
- **WHEN** a user inspects a credential-bearing source, cancels the output warning and then confirms on a second attempt
- **THEN** File Info identifies the source status and only the confirmed attempt writes an unsigned output

#### Scenario: Remote reference on output
- **WHEN** a JPEG with a remote manifest is opened and saved with metadata
- **THEN** the recognized remote credential link is omitted while unrelated XMP is retained

#### Scenario: Interactive output routes
- **WHEN** a user cancels the credential loss warning for any listed interactive output
- **THEN** the operation stops before choosing or writing an output

#### Scenario: Preserve source metadata
- **WHEN** a JPEG contains a provenance property in XMP
- **THEN** opening preserves the source and its live XMP, metadata-preserving output removes only unambiguous C2PA links, and the warning explains that other links may remain
