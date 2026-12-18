# psd-file-info Specification

## Purpose
Decodes EXIF, IPTC-IIM, and XMP image resources into typed metadata and edits IPTC core fields.

## Requirements

### Requirement: EXIF image resources are decoded into ordered typed tags

`pictura-codec` SHALL expose `parse_exif(data: &[u8]) -> Exif` that decodes a
PSD EXIF image resource into ordered `(tag, value)` entries. The input MAY carry
the 6-byte `Exif\0\0` header or be a bare TIFF stream; both SHALL be accepted. The
decoder SHALL read the `II`/`MM` byte order
and the TIFF magic, SHALL walk IFD0 and the Exif sub-IFD (`0x8769`), and SHALL
decode the TIFF value types ASCII (`2`), SHORT (`3`), LONG (`4`), RATIONAL
(`5`), and UNDEFINED (`7`), reading values longer than four bytes from their
offset. A SHORT, LONG, or RATIONAL tag whose `count` exceeds 1 SHALL be exposed
as its raw `Undefined` bytes rather than as a component list. The returned
`Exif` SHALL expose `get(tag: u16) -> Option<&ExifValue>`
and iterate entries in tag order. The decoder SHALL bound the entry count per
IFD and the total value bytes cloned to the resource size, SHALL NOT recurse,
and SHALL NOT panic: a truncated or malformed blob
SHALL yield the entries decoded so far.

#### Scenario: The fixture's EXIF decodes to its stored tags

- **WHEN** `parse_exif` decodes the fixture's EXIF resource
- **THEN** `get` returns the Make, Model, Software, and DateTime from IFD0 and the ExposureTime, FNumber, ISO, DateTimeOriginal, and FocalLength from the Exif sub-IFD

#### Scenario: Both the Exif-prefixed and bare-TIFF forms are accepted

- **WHEN** the same TIFF stream is passed with and without the `Exif\0\0` prefix
- **THEN** both decode to the same entries

#### Scenario: A big-endian stream is decoded

- **WHEN** the TIFF header is `MM` (big-endian)
- **THEN** tags and values are decoded big-endian

#### Scenario: A truncated EXIF blob does not panic

- **WHEN** the blob is cut short inside an IFD or an offset value
- **THEN** `parse_exif` returns the entries decoded so far and does not panic

### Requirement: IPTC-IIM image resources are decoded into ordered records

`pictura-codec` SHALL expose `parse_iptc(data: &[u8]) -> Iptc` that decodes a
PSD IPTC-NAA image resource (id 1028) into ordered records. A record SHALL be
read as the `0x1C` marker, a record number, a dataset number, a big-endian
`u16` length, and that many value bytes, per the IPTC-IIM stream format. The
returned `Iptc` SHALL expose `get(record: u8, dataset: u8) -> Option<&[u8]>`
and a text accessor that decodes a value as UTF-8 (lossy). The decoder SHALL
stop at the first malformed or truncated record and return the records decoded
so far, SHALL bound the record count, and SHALL NOT panic.

#### Scenario: The fixture's IPTC decodes to its core fields

- **WHEN** `parse_iptc` decodes the fixture's IPTC resource
- **THEN** the Object Name (`2:5`), By-line (`2:80`), Copyright Notice (`2:116`), and Caption-Abstract (`2:120`) values are present in record order

#### Scenario: A truncated record stops parsing without panicking

- **WHEN** a record's declared length exceeds the remaining bytes
- **THEN** `parse_iptc` returns the records decoded before it and does not panic

### Requirement: The XMP packet is exposed as raw text

`read_metadata` SHALL expose the document's XMP image resource (id 1060) as a
UTF-8 (lossy) string, without resolving XML entities, so XXE and entity-expansion
payloads have no effect. `pictura-codec` SHALL additionally expose the packet's
typed managed properties (title, creator, description, subject, rights, credit,
source, headline, marked, city, state, country, instructions, authors position,
caption writer, web statement, and usage terms) parsed from the same resource,
per `psd-xmp-metadata`. The raw string is unchanged by the addition.

#### Scenario: The fixture's XMP packet is returned as text

- **WHEN** `read_metadata` reads the fixture
- **THEN** its XMP string equals the stored resource 1060 bytes decoded as text

#### Scenario: The parsed properties accompany the raw string

- **WHEN** the fixture's XMP is read
- **THEN** the parsed title, creator, description, rights, city, and usage terms are available alongside the raw string

### Requirement: Metadata is gathered from a document's image resources

`pictura-codec` SHALL expose `read_metadata(document: &Document) ->
DocumentMetadata` that gathers the decoded EXIF (resource 1058 or 1059), IPTC
(1028), and XMP (1060) from the document's preserved image-resource section. A
missing resource SHALL yield an empty value, not an error.

#### Scenario: The fixture yields EXIF, IPTC, and XMP

- **WHEN** `read_metadata` reads the metadata fixture
- **THEN** its EXIF and IPTC are non-empty and its XMP string is non-empty

#### Scenario: A document with no metadata resources yields empty metadata

- **WHEN** `read_metadata` reads a document whose image-resource section carries no EXIF, IPTC, or XMP block
- **THEN** its EXIF and IPTC are empty and its XMP string is empty

### Requirement: The metadata fixture is proven by an independent decoder

The system SHALL commit the fixture
`crates/pictura-codec/tests/fixtures/metadata.psd`, regenerated byte-stably by
`scripts/generate-fixtures.py`, carrying a real EXIF IFD with a GPS sub-IFD, an
IPTC-IIM block with Origin and Keywords records, and an XMP packet with the
Description, Origin, IPTC Extension, and Photoshop properties, and a test SHALL
verify that `read_metadata`'s decoded EXIF, GPS, IPTC, and extension values agree
with the independent `exiftool` decoder for the same file. The oracle SHALL
self-skip with a clear message when `exiftool` is unavailable and SHALL NOT fail
the suite in that case.

#### Scenario: read_metadata agrees with exiftool

- **WHEN** `read_metadata` decodes `metadata.psd` and `exiftool` decodes the same file
- **THEN** the decoded Make, Model, Software, ExposureTime, FNumber, ISO, DateTimeOriginal, FocalLength, GPS latitude and longitude, and the IPTC Object Name, By-line, Copyright Notice, Caption-Abstract, City, and Keywords match

#### Scenario: The fixture's extension fields agree with exiftool

- **WHEN** the fixture's XMP is read and `exiftool` reads the same XMP
- **THEN** the person shown, event, location city, and rights usage terms match, and the engine-side image rating is 4

#### Scenario: The oracle self-skips without exiftool

- **WHEN** the `exiftool` binary is not available
- **THEN** the oracle reports a skip and the suite passes

### Requirement: The application presents and edits File Info metadata

The application SHALL enable `File > File Info…` when a document is open and
SHALL open a dialog listing the metadata under the categories Description,
Camera Data, IPTC, IPTC Extension, GPS Data, Origin, Photoshop, and Raw Data.
Video Data, Audio Data, and DICOM categories SHALL NOT be shown, because the
project has no video/audio layer kind or DICOM import and records them as not
planned.

The Description category SHALL present Document Title, Author, Author Title,
Description, Description Writer, Keywords, Copyright Status, Copyright Notice,
and Copyright Info URL as editable fields prefilled from the active document.
Copyright Status SHALL offer Unknown, Copyrighted, and Public Domain: Unknown
SHALL leave the rights-marked property absent, Copyrighted SHALL set it true,
and Public Domain SHALL set it false.

The Camera Data and GPS Data categories SHALL list the decoded EXIF and GPS
values read-only. The Photoshop category SHALL list the document's `photoshop:`,
`xmp:`, and `xmpMM:` properties read-only.

The IPTC category SHALL present Object Name, By-line, Copyright Notice,
Caption/Abstract, Credit, and Source as editable fields plus a read-only list of
the remaining IIM records. The Origin category SHALL present City,
State/Province, Country, Headline, Credit, Source, and Instructions as editable
fields. The IPTC Extension category SHALL present the supported extension fields
from `iptc-extension` as editable controls prefilled from the document, plus
Rights Usage Terms (`xmpRights:UsageTerms`) from the managed XMP set and a
read-only list of the remaining extension leaves. Every supported editable field
SHALL have a control even when the document has no value for it, so the user can
add the property.

Editing a field that maps to a shared IIM/XMP property in any category SHALL
update the same underlying value, so two categories that show the same property
never hold different values.

The Raw Data category SHALL present the XMP packet in an editable text area. On
OK an edited packet SHALL replace image resource 1060 only when it is
well-formed; an ill-formed packet SHALL apply nothing and keep the dialog open.

On OK the application SHALL apply only the fields the user changed (so an
untouched value is never rewritten), write each changed shared field to both the
XMP packet and the IIM record so the two never conflict, write each changed
XMP-only or extension field to the XMP packet, record exactly one undo state
labelled for the edit, and mark the document dirty; OK with no changed fields
SHALL apply nothing and record no state; on Cancel it SHALL apply nothing. A raw
packet edit SHALL be applied before the field edits, and the whole accept SHALL
remain one undo state.

The bridge SHALL expose read-only rows as `"Section\tLabel\tValue"`, editable
rows as `"Section\tid\tLabel\tValue"`, the raw packet, and an apply method taking
`"id\tValue"` rows and the raw packet row.

#### Scenario: File Info is disabled without a document

- **WHEN** no document is open
- **THEN** the `File > File Info…` command is disabled

#### Scenario: Opening File Info shows the editable categories

- **WHEN** the metadata fixture is open and `File > File Info…` is invoked
- **THEN** the dialog shows the Description, Camera Data, IPTC, IPTC Extension, GPS Data, Origin, Photoshop, and Raw Data categories; Camera Data lists the EXIF Make and GPS Data lists the decoded latitude; and no Video Data, Audio Data, or DICOM category exists

#### Scenario: Editing a field and accepting applies one undo state

- **WHEN** the Author field is changed and the dialog is accepted
- **THEN** the document's parsed XMP creator and IIM By-line are both the new value, the document is dirty, and one Undo restores both

#### Scenario: Editing an Origin field writes both channels

- **WHEN** the City field is changed and the dialog is accepted
- **THEN** the document's decoded IIM City and parsed XMP city are both the new value

#### Scenario: Editing an IPTC Extension field writes XMP only

- **WHEN** a person is added to Person Shown and the dialog is accepted
- **THEN** the packet carries the new bag item, the IIM resource is unchanged, and one Undo restores the previous extension state

#### Scenario: A shared field is mirrored across categories

- **WHEN** Object Name is changed in the IPTC category
- **THEN** the Description category's Document Title field holds the same text before the dialog is accepted

#### Scenario: Editing Raw Data and a field is one undo state

- **WHEN** the raw packet and a Description field are both changed and the dialog is accepted
- **THEN** the document carries both edits, exactly one undo state was added, and one Undo restores both

#### Scenario: An ill-formed raw packet applies nothing

- **WHEN** the Raw Data text is not well-formed and the dialog is accepted
- **THEN** no edit is applied, no undo state is recorded, and the dialog remains open

#### Scenario: A missing value still shows an editable control

- **WHEN** a supported field has no value in the document and File Info is opened
- **THEN** the field's control is present and empty so it can be filled in

#### Scenario: An unwritable extension field is refused and reported

- **WHEN** a requested extension field uses a packet shape the writer cannot safely rewrite and the dialog is accepted
- **THEN** the XMP resource is unchanged, no undo state is recorded for that group, and the dialog remains open

#### Scenario: Cancelling applies nothing

- **WHEN** any field is changed and the dialog is rejected
- **THEN** the document's metadata is unchanged and the document is not dirtied by the dialog

#### Scenario: Accepting with no changes records nothing

- **WHEN** the dialog is accepted without changing any field or the raw packet
- **THEN** no edit is applied, no undo state is recorded, and the document is not dirtied by the dialog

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
