# codec/preset-libraries Specification

## Purpose

Exchange preset libraries and color settings with supported Photoshop files, and preserve reusable Pictura preset sets in a versioned native format.

## Requirements

### Requirement: Photoshop preset library import

The codec SHALL decode at least one evidenced Photoshop-compatible variant of each listed format into ordered, named entries with usable typed payloads. It SHALL document the supported version, record and field coverage, and available export for each format. Unsupported records or settings SHALL be reported with the available record name, section, or offset. Duplicate names SHALL preserve separate records in file order.

| Format | Required usable payload |
|---|---|
| `.aco` and `.ase` | Named swatches with source color model and components for supported RGB, CMYK, Lab, and Gray encodings |
| `.abr` | Sampled brush tips from versions 6, 7, 9 and 10, subversions 1 and 2, with their linked names and supported tip settings |
| `.grd` | Named solid gradients with color and opacity stops, locations and midpoints, including supported foreground/background references |
| `.asl` | Named layer styles with supported effects and their values |
| `.pat` | Named RGB and Grayscale tiles with a pattern identifier, dimensions and pixels |
| `.shc` | Named contours with control points and supported corner flags |
| `.csh` | Named vector paths with original bounds, subpaths and Bézier controls |
| `.tpl` | Named presets for supported existing tools with a tool identifier and mapped option values |

#### Scenario: Each format decodes usable preset entries [preset_codec_import]

- **WHEN** independently generated libraries using the supported Photoshop encodings are decoded
- **THEN** each format returns entries in file order with intact names and the typed values in its required payload

#### Scenario: Partial import reports skipped or partially mapped entries [preset_codec_partial]

- **WHEN** a library contains both independently decodable entries and unsupported records or fields
- **THEN** the result contains the usable entries and reports the unsupported records or fields, identifying their location when available

#### Scenario: Invalid files fail safely [preset_codec_invalid]

- **WHEN** a probe or import encounters a wrong type, unknown version, invalid length or count, excessive nesting, or a truncated payload
- **THEN** it returns a diagnostic and does not read past a record boundary, panic, or allocate in proportion to an unchecked value

#### Scenario: Every modern brush file version decodes its sampled tips [preset_codec_abr_versions]

- **WHEN** a sampled brush library of version 6, 7, 9 or 10 and subversion 1 or 2 is decoded
- **THEN** each brush keeps its name and its own tip pixels, an empty section is not reported, and any other version is rejected with its number

### Requirement: Native sets and swatch interchange export

The native set SHALL record its version and type, preserve entry order, names, typed values, and imported opaque data with known record boundaries. It SHALL distinguish an empty set from an absent set. `.aco` and `.ase` export SHALL preserve the supported swatches within the target format's numeric precision. Export of a variant or payload the writer cannot represent SHALL report the limitation before replacing the destination.

#### Scenario: Native sets round-trip for every type [preset_codec_native]

- **WHEN** each type is saved with a reordered set containing Unicode names, duplicate display names and any retained opaque data, and an empty set is also saved
- **THEN** reading back yields the same type, order, names, payloads and retained opaque data, and the empty set reads as a valid empty set

#### Scenario: Swatches are portable through exchange files [preset_codec_swatch_export]

- **WHEN** a set of representable named swatches in supported color models is exported as `.aco` and `.ase` and read back
- **THEN** names, supported models, and values agree within the precision of each format

### Requirement: Standalone color settings interchange

The `.csf` codec SHALL read and write an evidenced CS6-compatible Color Settings variant. It SHALL expose its supported working-space references, policies and conversion options as typed values, preserve unresolved profile references as data, and report unsupported fields or variants. Encoding SHALL report values that cannot round-trip through the chosen variant. Codec operations SHALL run independently of the active settings and installed profiles.

#### Scenario: Color settings are exchanged as values [preset_codec_csf]

- **WHEN** a supported `.csf` is decoded and its representable values are written and read back while a referenced profile is unavailable
- **THEN** the supported values and unresolved profile reference survive and the codec does not change active settings

#### Scenario: Claimed Adobe interoperability is checked in CS6 [preset_codec_cs6_oracle]

- **WHEN** user-authored CS6 files are imported for each claimed variant and Pictura's advertised Adobe exports are opened in CS6
- **THEN** names and supported values transfer in the advertised directions, and documented limitations match what the two applications expose

### Requirement: Native tool preset entries retain the full option snapshot

A native Tools preset SHALL preserve the owning tool identifier, the mapped
`.tpl` values, and the complete shell option snapshot as preserved opaque data.
Reading the native set SHALL expose the snapshot without interpreting unknown
fields, and writing the set again SHALL retain those fields unchanged.

#### Scenario: Native tool entries round-trip their snapshot [preset_codec_tool_native]

- **WHEN** a native Tools set containing a tool identifier and an opaque option snapshot is decoded and encoded again
- **THEN** the tool identifier, mapped values, and opaque snapshot are unchanged

#### Scenario: Unknown option fields survive [preset_codec_tool_opaque]

- **WHEN** a native Tools entry carries opaque bytes the codec does not interpret
- **THEN** the bytes are preserved verbatim and a malformed snapshot does not invalidate the entry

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

### Requirement: Pictura's CSF extension tag round-trips as opaque data

The `.csf` codec SHALL expose a Pictura-private `PtCs` extension tag that
preserves its bytes across decode and encode, SHALL not report that tag as an
unsupported field, and SHALL continue to report genuinely unknown tags.

#### Scenario: The private extension survives a round trip [csf_private_extension]

- **WHEN** a decoded `.csf` carrying a `PtCs` extension and an unknown tag is encoded and decoded again
- **THEN** the extension bytes and the unknown tag survive and only the unknown tag is reported as unsupported

### Requirement: Adobe styles library export

The codec SHALL write a Photoshop styles library (`.asl`: version 2, `8BSL`,
patterns sub-version 3) from an ordered set of named layer-style entries. Each
style record SHALL carry a version-16 identity descriptor with the style name
(`Nm  `) and a unique identifier (`Idnt`), and a version-16 `Styl` descriptor
with `documentMode` and the style's `Lefx` effects. Records SHALL be padded to
a multiple of four bytes. The patterns block SHALL hold each pattern that the
written styles carry, once per pattern identifier. A written library SHALL
decode through the `.asl` reader to the same order, names, effects and
patterns. An entry that is not a layer style, or whose retained patterns are
malformed, SHALL be reported by name and no library SHALL be produced.

#### Scenario: Styles round-trip through an Adobe library [asl_codec_export]

- **WHEN** two named styles, one of which references an embedded pattern, are written as an `.asl` library and read back
- **THEN** the library has the same order, names and `Lefx` effects, every style record length is a multiple of four, and the pattern decodes from the patterns block

#### Scenario: Shared patterns are written once [asl_codec_export_shared_patterns]

- **WHEN** two styles that carry the same pattern are written as an `.asl` library
- **THEN** the patterns block holds that pattern once

#### Scenario: A non-style entry is reported [asl_codec_export_limits]

- **WHEN** a styles export contains an entry that is not a layer style
- **THEN** the writer returns a diagnostic naming the entry and produces no library

### Requirement: Style presets carry Blending Options

The codec SHALL read and write a style's `blendOptions` descriptor alongside
its `Lefx` effects in `.asl` libraries and in native style presets. The
`blendOptions` descriptor SHALL be preserved verbatim, including unknown keys,
and a style SHALL be allowed to carry only effects, only Blending Options, or
both. Native style presets SHALL write a `Styl` wrapper descriptor with
optional `Lefx` and `blendOptions` items, and SHALL continue to decode legacy
effects-only native style descriptors.

#### Scenario: ASL blendOptions round-trip [asl_blend_options_round_trip]

- **WHEN** an `.asl` style record carries `Lefx` and a `blendOptions` object with mode, opacity, fill, knockout, Blend If ranges, channel restrictions and an unknown key, and is decoded and written back
- **THEN** the decoded payload holds both descriptors, the unknown key survives, and the re-encoded `.asl` decodes to the same descriptors

#### Scenario: An ASL style may carry only Blending Options [asl_blend_options_only]

- **WHEN** an `.asl` style record carries `blendOptions` with no `Lefx`
- **THEN** the style decodes with no effects and the Blending Options descriptor

#### Scenario: Native style presets carry Blending Options [native_style_blend_round_trip]

- **WHEN** a native style preset with effects and `blendOptions` is encoded and decoded
- **THEN** both descriptors are equal, and a legacy effects-only native style payload still decodes with no Blending Options

### Requirement: ABR bristle tips

The `.abr` decoder SHALL read bristle (`dBrush`) tips into presets that keep the
whole descriptor and expose the shape code, Bristles, Length, Thickness, and
Stiffness as percentages clamped to Photoshop's ranges. It SHALL accept percent
units and bare fractions. A tip with an unknown shape or a missing setting SHALL
be skipped and reported, and a kept setting that is not applied SHALL be
reported. A native set SHALL round-trip these presets. The key names are not
documented by Adobe, so the evidence SHALL be recorded beside the codec.

#### Scenario: Bristle presets decode [preset_codec_bristle]

- **WHEN** a library holds one bristle brush in percent units and one in bare fractions
- **THEN** both decode in order to the same percentages, and a native set preserves them

#### Scenario: Bristle values clamp [preset_codec_bristle_clamp]

- **WHEN** a bristle tip stores values far above Photoshop's ranges
- **THEN** they read as the range maxima

#### Scenario: Unusable bristle tips are reported [preset_codec_bristle_partial]

- **WHEN** a library holds an unknown shape, a missing setting, an erodible tip, and a bristle tip with clumping
- **THEN** only the last is imported and each of the four is named in the report

#### Scenario: Photoshop CS6 bristle files import [preset_codec_bristle_cs6]

- **WHEN** a bristle brush saved from Photoshop CS6 is imported
- **THEN** its shape and settings match what CS6 shows

### Requirement: Native sets compress sampled brush tips

A native brush set SHALL store sampled tip pixels losslessly compressed. It SHALL
still read sets that hold raw tip pixels. Reading and writing SHALL limit the
total uncompressed tip pixels of a set, and reading SHALL check that limit before
it allocates.

#### Scenario: Compressed and raw tips read back equal [preset_codec_tip_compressed]

- **WHEN** a sampled brush is saved to a native set and read back, and a set with raw tip pixels is read
- **THEN** both yield the original pixels and settings, and the saved set is smaller than the raw pixels

#### Scenario: Bad compressed tips are rejected [preset_codec_tip_bounds]

- **WHEN** a set declares a tip whose data is invalid, does not match its size, or exceeds the limit
- **THEN** reading fails with a diagnostic and does not allocate the declared size
