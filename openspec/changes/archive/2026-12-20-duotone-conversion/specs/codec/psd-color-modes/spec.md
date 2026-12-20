## MODIFIED Requirements

### Requirement: Non-RGB color modes open by normalizing to the working mode

`read_psd` SHALL accept header color modes Bitmap (0), Grayscale (1), Indexed
(2), RGB (3), CMYK (4), Multichannel (7), Duotone (8), and Lab (9). It SHALL convert a non-RGB mode's color
planes into the engine's working mode (RGB for Bitmap/Indexed/CMYK/Lab,
Grayscale unchanged) and SHALL set the returned document's `mode` to `Rgb` or
`Grayscale` and its `depth` to `Eight`, except for channel-owned Multichannel as specified below. For CMYK, the conversion SHALL use the
embedded resource `1039` profile when it parses as a CMYK profile; otherwise the
working CMYK profile supplied by the caller when one is available; otherwise the
documented profile-free fallback. An 8-bit Duotone SHALL retain its gray plate and mode data and use the working RGB preview defined by Duotone color-mode data is decoded. An unnamed Multichannel header at depth 8 with one or three channels SHALL retain the legacy grayscale or profile-free CMY-to-RGB normalization. A mode-7 file at depth 8 or 16 with valid DisplayInfo or channel names SHALL instead open as channel-owned Multichannel with its stored planes and metadata. Unnamed Multichannel files outside the legacy subset, other unknown modes, and unsupported depths SHALL return `PsdError::Unsupported`. A header channel count
below the mode's color-channel count SHALL return `PsdError::Invalid`.

#### Scenario: An Indexed document opens as RGB with palette colors

- **WHEN** an 8-bit Indexed PSD whose indices select distinct palette entries is read
- **THEN** `read_psd` returns a document whose `mode` is `Rgb` and whose composite pixels are the palette colors for those indices

#### Scenario: A CMYK document opens as RGB

- **WHEN** an 8-bit CMYK PSD carrying a decodable CMYK resource `1039` is read
- **THEN** `read_psd` returns a document whose `mode` is `Rgb`, whose `depth` is `Eight`, and whose composite is the lcms2 CMYK-to-RGB conversion of the stored planes through that profile

#### Scenario: An untagged CMYK document opens through the working profile

- **WHEN** an 8-bit CMYK PSD with no resource `1039` is opened by the application with a working CMYK profile
- **THEN** the composite is the lcms2 conversion through the working CMYK profile

#### Scenario: An untagged CMYK document with no working profile uses the fallback

- **WHEN** an untagged CMYK PSD is read by the library convenience with no working CMYK profile
- **THEN** the composite uses the documented profile-free formula

#### Scenario: A Lab document opens as RGB

- **WHEN** an 8-bit Lab PSD is read
- **THEN** `read_psd` returns a document whose `mode` is `Rgb` and whose composite is the profile-free CIELAB-to-sRGB conversion of the stored planes

#### Scenario: A Bitmap document opens as black and white RGB

- **WHEN** a depth-1 Bitmap PSD is read
- **THEN** `read_psd` returns an RGB document whose pixels are black where the bit is set and white where it is clear

#### Scenario: Grayscale and RGB are unchanged

- **WHEN** an 8-bit Grayscale or RGB PSD is read
- **THEN** `read_psd` returns a document whose mode is `Grayscale` or `Rgb` respectively, exactly as before this change

#### Scenario: Duotone opens as grayscale-normalized RGB

- **WHEN** the header color mode is Duotone (8) at depth 8 with one channel and opaque or unsupported settings
- **THEN** `read_psd` succeeds, `mode` is `Rgb`, `source_mode` is `Some(Duotone)`,
  and `color_mode_data` is preserved

#### Scenario: One-channel Multichannel opens as grayscale-normalized RGB

- **WHEN** an unnamed header color mode is Multichannel (7) at depth 8 with header channel count 1
- **THEN** `read_psd` succeeds and normalizes like grayscale with `source_mode` `Some(Multichannel)`

#### Scenario: Three-channel Multichannel opens as CMY-normalized RGB

- **WHEN** an unnamed header color mode is Multichannel (7) at depth 8 with header channel count 3
- **THEN** `read_psd` succeeds and the composite is the profile-free CMY→RGB map of the three plates with `source_mode` `Some(Multichannel)`

#### Scenario: Other Multichannel channel counts stay unsupported

- **WHEN** an unnamed Multichannel (7) file has a channel count not in {1, 3}
- **THEN** `read_psd` returns `PsdError::Unsupported` and does not panic

#### Scenario: Unknown mode codes stay unsupported

- **WHEN** the header color mode is any code other than 0,1,2,3,4,7,8,9
- **THEN** `read_psd` returns `PsdError::Unsupported` and does not panic

#### Scenario: Depth 16 and 32 are normalized with the mode

- **WHEN** a 16- or 32-bit CMYK or Lab document is read
- **THEN** the samples are narrowed to 8-bit and the color planes are converted to the working mode per this requirement and `psd-bit-depth`

### Requirement: Duotone color-mode data is decoded

The system SHALL provide
`pictura_codec::duotone::parse_duotone(data: &[u8]) -> Option<DuotoneSpec>`
decoding the PSD Duotone Options block (the color-mode-data section of a Duotone
document) into a typed view: a `version`, a plate count, up to four `DuotoneInk`
records (each an ink color, a Pascal-string name, a 13-point transfer curve with
`-1` sentinels preserved, and an override flag), the dot-gain value, and the
overprint colors. The parser SHALL return `None` when the block is shorter than
524 bytes or the plate count is not 1, 2, 3, or 4, and MUST NOT panic. The
reader SHALL preserve the raw block. Flat, merged 8-bit mode-8 documents with
supported version 1 settings SHALL show a deterministic ink preview derived
from their retained gray plate. Unsupported settings or layered legacy inputs
SHALL keep the grayscale normalization and opaque write-back path.

#### Scenario: A two-plate spec parses

- **WHEN** a 524-byte Duotone Options block with plate count 2 and known ink colors, names, curves, dot gain, and one overprint color is parsed
- **THEN** `parse_duotone` returns a spec with those values and two inks

#### Scenario: A short or invalid block is rejected

- **WHEN** the block is shorter than 524 bytes, or its plate count is 0 or 5
- **THEN** `parse_duotone` returns `None` and does not panic

#### Scenario: The open path is unchanged
- **WHEN** a Duotone document carries legacy or unsupported options
- **THEN** it retains grayscale-normalized RGB, the source mode, and its original color-mode data

#### Scenario: A supported Duotone PSD retains its gray and settings [duo_psd_roundtrip]
- **WHEN** a flat mode-8 document with supported settings is written and read
- **THEN** its header remains mode 8 at 8 bits, the gray plate and settings bytes are retained, and its ink preview matches

#### Scenario: Unsupported ink data stays opaque [duo_opaque_roundtrip]
- **WHEN** a flat mode-8 document with an unsupported or malformed settings block is opened and written unchanged
- **THEN** it continues to show grayscale-normalized RGB and the settings block is preserved byte-for-byte

## ADDED Requirements

### Requirement: Version 1 Duotone Options files preserve editable settings

The codec SHALL encode and decode the documented 524-byte .ADO v1 layout for
one to four inks. It SHALL preserve the supported typed ink names and color
records, transfer values and overprint colors. It SHALL reject short, oversized
or malformed presets and unsupported ink-color encodings before replacing
current settings.

#### Scenario: All ink counts round-trip as .ADO v1 [duo_ado_roundtrip]
- **WHEN** presets with one, two, three and four named inks, nondefault curves and every applicable overprint are written and read
- **THEN** each typed settings record matches and the payload is exactly 524 bytes

#### Scenario: Invalid preset input is refused [duo_ado_invalid]
- **WHEN** loading invalid versions, lengths, plate counts, names, curves or unsupported ink color spaces
- **THEN** the preset is rejected and the active options remain unchanged
