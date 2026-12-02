# codec/pcx-format Specification

## Purpose
Read and write PCX raster images, including historical indexed and truecolor layouts, safely and deterministically.

## Requirements

### Requirement: PCX reader decodes standard image layouts

The decoder SHALL read PCX versions 0, 2, 3, 4 and 5, with one to four planes of 1-, 2- or 4-bit indexed samples whose total depth is at most 8, 8-bit single-plane indexed or grayscale samples, and 8-bit three-plane RGB. It SHALL use the specified scanline stride and preserve pixel order for nonzero origins and padded planes. It SHALL decode raw and RLE scanlines, including runs crossing plane boundaries within a scanline. Indexed samples SHALL be unpacked most-significant first within each byte and assembled with the first plane as the least significant group. Version 2 and 5 indexed images of at most 16 colors SHALL use the header palette, including an all-black palette. For palette-free versions 0, 3 and 4, monochrome SHALL use black and white, two-bit images SHALL use the CGA selector, and other images of at most 16 colors SHALL use the standard EGA palette. Indexed images over four bits SHALL use a marked 256-color trailer when present; absent that trailer a grayscale declaration SHALL use a grayscale ramp, otherwise the decoder SHALL report malformed data. An explicit trailer SHALL take precedence over a grayscale declaration.

#### Scenario: Packed and planar images decode [pcx-read-indexed]

- **WHEN** supported packed and planar indexed fixtures, including 2×2, 2×4 and 4×2 layouts, with padding, asymmetric plane values and independently established palette indices are decoded
- **THEN** their dimensions and colors match the independently established expected pixels

#### Scenario: Legacy palettes decode [pcx-read-legacy-palettes]

- **WHEN** CGA, EGA and palette-free version 3 fixtures are decoded
- **THEN** their palette selection produces the expected colors

#### Scenario: VGA and grayscale images decode [pcx-read-vga-gray]

- **WHEN** 8-bit indexed and grayscale fixtures are decoded
- **THEN** the decoded samples and colors match their declared palette or grayscale interpretation

#### Scenario: Truecolor scanlines decode [pcx-read-rgb]

- **WHEN** a three-plane RGB fixture has nonzero origins, padded rows and a run crossing a plane boundary
- **THEN** decoded dimensions and channel values match the fixture

### Requirement: PCX rejects unsafe or ambiguous input

The decoder SHALL validate dimensions, stride, layout, palette, and compressed input against the image budget before allocating and while decoding. It SHALL return a safe error for truncated or inconsistent data and an unsupported error for 8-bit four-plane files: this change identifies no reliable marker that distinguishes vendor alpha, intensity or other conventions. It SHALL NOT infer a convention from the plane data.

#### Scenario: Malformed data is refused [pcx-refuse-malformed]

- **WHEN** a header, palette, row or RLE packet is truncated or invalid, or the image exceeds its budget
- **THEN** decoding fails without panic or an excessive allocation

#### Scenario: Ambiguous fourth plane is refused [pcx-refuse-fourth-plane]

- **WHEN** an 8-bit four-plane file has no reliably identified convention
- **THEN** decoding reports unsupported rather than interpreting the fourth plane as alpha, and the application does not retry the file using a Qt decoder

### Requirement: PCX writer preserves representable color

The writer SHALL produce deterministic PCX with legal row stride and RLE. It SHALL preserve a current indexed palette and indices, choosing lossless packed 1-bit black-and-white, standard CGA 2-bit, 4-bit indexed, or 8-bit indexed output according to the palette and indices. It SHALL preserve grayscale as 8-bit grayscale and otherwise write three-plane 8-bit RGB. Transparency SHALL be composited over white. Non-sRGB working colors SHALL be converted to sRGB and the profile omitted. The application SHALL disclose these conversions before writing. Width limits SHALL follow the chosen layout's representable padded stride. Invalid or unrepresentable output SHALL be refused without replacing the destination.

#### Scenario: Indexed and grayscale output round trips [pcx-write-indexed]

- **WHEN** representable indexed and grayscale images are saved and decoded independently
- **THEN** their dimensions and colors match the source

#### Scenario: RGB and transparency conversion [pcx-write-rgb]

- **WHEN** an RGB image with transparency is saved and independently decoded
- **THEN** its pixels match the composite over white and the output has no alpha plane

#### Scenario: Invalid output is refused [pcx-write-limits]

- **WHEN** output dimensions or source data exceed PCX representation limits
- **THEN** saving fails without replacing the destination

#### Scenario: Encoding is deterministic [pcx-write-deterministic]

- **WHEN** the same source is encoded twice
- **THEN** both files are byte-identical

### Requirement: PCX application workflows are integrated

The application SHALL expose PCX in Open, Open As, Place and save format selection and route supported PCX through the engine in each workflow. Opening an indexed or grayscale PCX SHALL retain its decoded palette and samples as native source data for a lossless later save while they remain current. It SHALL use the existing save routing, and preserve atomic destination replacement on failure or cancellation. Before a save that discards transparency or otherwise changes unrepresentable source content, it SHALL disclose the conversion and allow cancellation without modifying the document or destination.

#### Scenario: PCX opens and places [pcx-workflow-import]

- **WHEN** a supported PCX is selected through Open or Place
- **THEN** the application creates the requested document or placed content with the expected pixels without requiring a Qt PCX plugin

#### Scenario: PCX saves through application routes [pcx-workflow-save]

- **WHEN** representable content is saved as PCX through each applicable Save, Save As and Save a Copy route
- **THEN** the destination contains a PCX whose independently decoded pixels match the source

#### Scenario: Lossy conversion is disclosed and can be cancelled [pcx-workflow-conversion]

- **WHEN** saving content requiring conversion, including transparency composited over white
- **THEN** the application discloses the conversion before writing and cancellation leaves the document and existing destination unchanged

#### Scenario: Failed application save preserves destination [pcx-workflow-atomic]

- **WHEN** a PCX save fails after a destination has been selected
- **THEN** any existing destination remains unchanged and the application reports the failure

#### Scenario: An independent desktop application opens saved PCX [pcx-external-interop]

- **WHEN** a representative indexed and RGB PCX saved by the application is opened in an independent desktop image editor
- **THEN** the dimensions and visible colors match the source images
