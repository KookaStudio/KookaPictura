## ADDED Requirements

### Requirement: Adobe pattern library import coverage

The `.pat` decoder SHALL read standalone (`8BPT` version 1) and embedded
pattern records in Bitmap, Grayscale, Indexed, RGB, CMYK, Multichannel, Duotone
and Lab modes at 1-, 8-, 16- and 32-bit precision, normalizing supported
channels to the existing RGBA8 tile model. Indexed records SHALL resolve through
their 256-entry interleaved palette and SHALL apply the standalone transparent
palette index when no alpha plane is present. Raw and PackBits channel
encodings SHALL decode at every supported precision; ZIP remains available for
8-bit channels. Records whose rectangle, slot count, precision or plane set the
decoder cannot use SHALL be skipped with a diagnostic, leaving earlier records
in place. A trailing hierarchy block SHALL be reported rather than decoded.

#### Scenario: Every documented mode decodes to an RGBA tile [pat_codec_modes]

- **WHEN** independently generated `.pat` records use Bitmap, Grayscale, Indexed, RGB, CMYK, Multichannel, Duotone and Lab modes
- **THEN** each record yields a tile with the expected dimensions and pixels in the RGBA8 model, and an unsupported record does not discard the usable ones

#### Scenario: Every documented precision decodes to 8-bit samples [pat_codec_depths]

- **WHEN** a pattern record stores its channels at 1, 8, 16 or 32 bits, using raw or PackBits encoding
- **THEN** the decoded tile contains the normalized 8-bit samples and the same dimensions as the source

#### Scenario: Indexed palettes and transparency are honored [pat_codec_indexed]

- **WHEN** an Indexed record carries an interleaved palette and a transparent palette index with no alpha plane
- **THEN** each pixel resolves to its palette colour and the transparent index decodes with zero alpha

### Requirement: Adobe pattern library export

The codec SHALL write a standalone Adobe `.pat` library (`8BPT` version 1) from
an ordered set of named pattern entries. It SHALL preserve entry order, names,
dimensions, pixels and alpha, write RGB tiles as RGB and colour-equal tiles as
Grayscale, and use Photoshop's 24-colour-slot plus two-alpha Virtual Memory
Array layout. Exported records SHALL decode back through the `.pat` reader to
the same names, dimensions and pixels. An entry the writer cannot represent
SHALL be reported before the destination is replaced.

#### Scenario: Patterns round-trip through an Adobe library [pat_codec_export]

- **WHEN** an RGB tile and a grayscale tile, each with alpha, are written as a `.pat` library and read back
- **THEN** the library has the same order, names, dimensions, pixels and alpha, and the records use RGB and Grayscale modes respectively

#### Scenario: An unrepresentable entry is reported [pat_codec_export_limits]

- **WHEN** a pattern export contains an entry that is not a usable pattern tile
- **THEN** the writer returns a diagnostic naming the entry and does not produce a partial library
