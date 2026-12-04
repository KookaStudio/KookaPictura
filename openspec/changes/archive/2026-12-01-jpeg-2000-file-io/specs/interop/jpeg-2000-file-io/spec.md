# Spec Delta

## Purpose

Enable standalone JPEG 2000 images to be exchanged through normal file workflows.

## ADDED Requirements

### Requirement: Standalone JPEG 2000 import

The application SHALL open JP2 containers and raw J2K codestreams with 8-bit unsigned, full-resolution grayscale or RGB components at zero origin, provided the nominal tile area fits the import budget. JP2 images with a declared straight alpha component SHALL preserve transparency. Unsupported component layouts, color spaces and precision SHALL be refused. Import SHALL enforce the image budget and reject malformed or truncated input without constructing a document.

#### Scenario: Open a JP2 image [jp2-open]
- **WHEN** a supported JP2 image is opened
- **THEN** its dimensions and RGBA pixels are imported without a Qt plugin

#### Scenario: Open a J2K codestream [j2k-open]
- **WHEN** a supported raw J2K codestream is opened
- **THEN** its dimensions and pixels are imported without a Qt plugin

#### Scenario: Supported pixel layouts [jp2-layouts]
- **WHEN** supported grayscale, RGB and declared straight-alpha fixtures are opened
- **THEN** their expected RGBA samples are preserved

#### Scenario: Refuse unsafe input [jp2-refusal]
- **WHEN** input is malformed, truncated, unsupported or exceeds the import budget
- **THEN** import fails without constructing a document

### Requirement: Standalone JPEG 2000 save

Save As SHALL offer JP2 and J2K output with a lossless 8-bit RGB composite. JP2 SHALL preserve straight alpha; J2K SHALL flatten transparency against white because a raw codestream has no colour or alpha declaration. The selected Save As format SHALL determine the container; when no format is selected, the suffix SHALL determine it. Failure SHALL leave an existing destination intact.

#### Scenario: Save JP2 with alpha [jp2-save]
- **WHEN** a document with transparency is saved as JP2 and reopened
- **THEN** dimensions and RGBA pixels survive losslessly

#### Scenario: Save a raw codestream [j2k-save]
- **WHEN** an opaque document is saved as J2K and reopened
- **THEN** dimensions and RGB pixels survive losslessly and the file starts with the codestream signature

#### Scenario: Raw transparency is flattened [j2k-flatten]
- **WHEN** a transparent document is saved as J2K
- **THEN** its colours are composited against white before encoding

#### Scenario: File workflow offers both formats [jp2-workflow]
- **WHEN** the user chooses each JPEG 2000 Save As filter and suffix
- **THEN** the selected container is written and can be reopened

#### Scenario: A failed save preserves the destination [jp2-save-failure]
- **WHEN** JPEG 2000 encoding or the final write guard fails
- **THEN** an existing destination remains unchanged

#### Scenario: PDF compression remains available [jp2-pdf]
- **WHEN** a PDF is exported with JPEG 2000 compression
- **THEN** its image remains a JPEG 2000 codestream under JPXDecode
