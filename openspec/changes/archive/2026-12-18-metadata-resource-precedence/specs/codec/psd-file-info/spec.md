## ADDED Requirements

### Requirement: Duplicate metadata resources resolve by one precedence rule

When a document's image-resource section carries more than one EXIF (1058 or
1059), IPTC-IIM (1028), or XMP (1060) block, `pictura-codec` SHALL pick the
block of each kind by one rule: the first block whose data is parseable, else
the first block with non-empty data, else the first block present. EXIF and
IPTC data SHALL count as parseable when they decode to at least one entry; XMP
SHALL count as parseable when it is valid UTF-8 and a well-formed packet that
carries an `rdf:Description`. `read_metadata`, `xmp_properties`, `photoshop_rows`, the IPTC
Extension rows, `raster_metadata`, `set_iptc_fields`, `set_iptc_values`,
`set_xmp_packet`, and `set_xmp_values` SHALL all use the picked block. A setter
SHALL replace only the picked block and SHALL preserve every other block of the
same kind byte-for-byte.

#### Scenario: An empty first XMP packet yields to a valid second one [metadata-precedence-xmp-empty-first]

- **WHEN** a document carries an empty XMP block followed by a well-formed packet with a title
- **THEN** `read_metadata`, `xmp_properties`, `photoshop_rows`, the IPTC Extension rows, and `raster_metadata` all read the second packet
- **AND** `set_xmp_values` and `set_xmp_packet` rewrite the second block and leave the first block's bytes unchanged

#### Scenario: A malformed first EXIF block yields to a valid second one [metadata-precedence-exif-malformed-first]

- **WHEN** a document carries a non-empty EXIF block that decodes to nothing followed by an EXIF block with a Make tag
- **THEN** `read_metadata` decodes the Make tag
- **AND** `raster_metadata` embeds the second block's bytes

#### Scenario: A malformed first IPTC block yields to a valid second one [metadata-precedence-iptc-malformed-first]

- **WHEN** a document carries a non-empty IPTC block that decodes to nothing followed by an IPTC block with an object name
- **THEN** `read_metadata` and `raster_metadata` use the second block
- **AND** `set_iptc_fields` rewrites the second block and leaves the first block's bytes unchanged

#### Scenario: Without a parseable block the first non-empty block is used [metadata-precedence-fallback]

- **WHEN** every block of a kind is empty or unparseable
- **THEN** the first non-empty block is picked, and with only empty blocks the first block present is picked
- **AND** `raster_metadata` embeds nothing for empty data

#### Scenario: A single block of each kind behaves as before [metadata-precedence-single]

- **WHEN** a document carries one EXIF, one IPTC, and one XMP block
- **THEN** every reader and setter uses that block, as before this rule
