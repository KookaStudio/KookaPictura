# codec/psd-color-sampler-resources Specification

## Purpose
Reads and writes the color-sampler image resources (1073 and the legacy 1038)
so a document's color samplers and their Info readout space and depth
round-trip through PSD/PSB.

## Requirements

### Requirement: Color samplers read from PSD

A PSD/PSB read SHALL decode the color-samplers image resource 1073 at version
3 into the document's color samplers. The resource holds a 32-bit version, a
32-bit record count, and per record a 16-bit field, a big-endian `f32` vertical
position, an `f32` horizontal position, a signed 16-bit readout colour space,
and a 16-bit readout depth. When 1073 is absent or does not decode, the read SHALL decode the
legacy resource 1038 at version 1: per record a signed 32-bit vertical and
horizontal position in 1/32 pixel and a 16-bit colour space, with depth 8. Each
position SHALL floor to the whole pixel that holds it. Colour spaces SHALL map
-1 to Actual Color, 0 to RGB, 1 to HSB, 2 to CMYK, 7 to Lab, 8 to Grayscale, and 12 to Total Ink.
Any other code SHALL read as Actual Color, and a depth other than 16 or 32 SHALL
read as 8. Only the first four records SHALL become document samplers, in record
order. A truncated or unknown-version resource SHALL yield no samplers without
failing the read.

#### Scenario: Version 3 resource [psd_cs_read]
- **WHEN** a PSD whose 1073 resource lists samplers at (40.5, 50.5) with colour space -1 and at (260.5, 350.5) with colour space 2 and depth 16 (vertical, horizontal) is read
- **THEN** the document has sampler #1 at x 50, y 40 reading Actual Color at 8-bit and sampler #2 at x 350, y 260 reading CMYK at 16-bit

#### Scenario: Legacy fallback [psd_cs_legacy]
- **WHEN** a PSD holds only a 1038 resource with a sampler at 1296/32, 1616/32 (vertical, horizontal) and colour space 7
- **THEN** the document has one sampler at x 50, y 40 reading Lab at 8-bit

#### Scenario: Unreadable 1073 beside a valid 1038 [psd_cs_fallback]
- **WHEN** a PSD holds a version 4 1073 resource and a 1038 resource with a sampler at 1296/32, 1616/32 and colour space 7
- **THEN** the document has one sampler at x 50, y 40 reading Lab at 8-bit

#### Scenario: More than four records [psd_cs_cap]
- **WHEN** a PSD's 1073 resource lists ten samplers
- **THEN** the document holds the first four, in record order

#### Scenario: Malformed resource [psd_cs_malformed]
- **WHEN** a PSD's 1073 resource is truncated mid-record or has version 2
- **THEN** the read succeeds with no samplers

### Requirement: Color samplers written to PSD

A PSD/PSB save SHALL write the document's color samplers as resource 1073 at
version 3 and resource 1038 at version 1, in sampler order. Each position SHALL
be the sampler's pixel centre (`x + 0.5`, `y + 0.5`), and each 1073 record's
leading 16-bit field SHALL be 14. Records past the fourth in the stored 1073
resource SHALL follow the document's samplers unchanged in both resources. When
the document's samplers, colour spaces, and depths match the stored resource,
the save SHALL keep the stored bytes unchanged. When no stored resource
decodes, a document with no samplers SHALL keep the stored bytes unchanged, and
a document with samplers SHALL replace both resources with its own. Otherwise a
document with no samplers SHALL write neither resource. Other resources SHALL be
preserved.

#### Scenario: Round trip [psd_cs_round_trip]
- **WHEN** a document with samplers at (2, 3) reading HSB at 32-bit and at (7, 1) reading Grayscale at 8-bit is written and read
- **THEN** the read document has the same samplers, positions, colour spaces, and depths in order

#### Scenario: Unchanged samplers keep their bytes [psd_cs_verbatim]
- **WHEN** a section with a 1073 resource at a sub-pixel position and a 1038 resource is read and re-emitted without a sampler edit
- **THEN** the emitted section is byte-identical to the stored one

#### Scenario: Records past the fourth survive an edit [psd_cs_extras]
- **WHEN** a document read from a six-record 1073 resource moves sampler #1 and is written
- **THEN** both written resources hold the moved sampler, samplers #2 to #4, then the stored records #5 and #6 with their original positions

#### Scenario: Cleared samplers remove the resources [psd_cs_cleared]
- **WHEN** every sampler of a document read from a six-record 1073 resource is cleared and the document is written
- **THEN** the written section holds neither 1073 nor 1038, and another resource survives

#### Scenario: An unreadable resource survives an untouched save [psd_cs_unreadable_kept]
- **WHEN** a PSD whose only 1073 resource is truncated mid-record or has version 2 is read and written without placing a sampler
- **THEN** the written PSD holds the same 1073 bytes

#### Scenario: Placing a sampler replaces an unreadable resource [psd_cs_unreadable_replaced]
- **WHEN** a document read from a section with a version 4 1073 resource and another resource gets a sampler at (5, 6) and is written
- **THEN** the written 1073 is version 3 holding that sampler at (5.5, 6.5), a 1038 is written, and the other resource survives

#### Scenario: psd-tools reads the written resources [psd_cs_oracle]
- **WHEN** the `psd_tools_reads_the_written_sampler_resources` test writes a document with two samplers and reads it with psd-tools
- **THEN** psd-tools lists resources 1073 and 1038 with the payload lengths 36 and 28 and their version words 3 and 1

#### Scenario: Photoshop interoperability [psd_cs_photoshop]
- **WHEN** a PSD with samplers saved by Photoshop is opened in Kooka Pictura, a sampler is moved, and the file is saved and opened in Photoshop
- **THEN** Kooka Pictura shows Photoshop's samplers and readout spaces, and Photoshop shows the moved sampler and the others in place
