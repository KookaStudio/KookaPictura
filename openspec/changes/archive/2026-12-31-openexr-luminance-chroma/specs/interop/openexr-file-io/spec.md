## ADDED Requirements

### Requirement: Luminance/chroma images open as RGB

The engine SHALL open a `Y`, `RY`, `BY` image, unprefixed or in a named layer,
as a 32-bit RGB document in linear light, with transparency when `A` is
present. Chroma SHALL be accepted at half resolution in both directions and at
full resolution, in every supported compression. An absent `RY` or `BY` SHALL
read as 0. A subsampled PIZ, PXR24, DWAA or DWAB image in which exactly one of
`RY` and `BY` is a half-float channel SHALL be refused with a message naming the
subsampling and compression. Missing chroma samples SHALL
be reconstructed, and the result converted with the luminance weights of the
file's chromaticities, or of Rec. 709 when they are absent or unusable. Pixels
whose chroma is 0 SHALL be neutral with the stored luminance.

#### Scenario: Colours match another decoder [exr-yc-colour]

- **WHEN** subsampled files in each supported compression are opened
- **THEN** the document SHALL be 32-bit RGB and its samples SHALL match the OpenEXR library's decode within half-float rounding

#### Scenario: Primaries and alpha [exr-yc-primaries]

- **WHEN** a subsampled file with Rec. 2020 chromaticities and an `A` channel is opened
- **THEN** its colours SHALL match the OpenEXR library's decode, the alpha SHALL equal the stored one, and the profile SHALL be linear with those primaries

#### Scenario: Odd sizes [exr-yc-sizes]

- **WHEN** a subsampled file with an odd display window, an offset data window and an odd number of chroma samples is opened
- **THEN** the canvas SHALL be the display window and every pixel SHALL have the stored colour

#### Scenario: Full-resolution chroma [exr-yc-full]

- **WHEN** a named luminance/chroma layer without subsampling is opened
- **THEN** each pixel SHALL be converted from its own chroma

#### Scenario: One chroma channel [exr-yc-single]

- **WHEN** a subsampled ZIP file with `Y` and `RY` but no `BY` is opened, and the same channels are declared in PIZ, PXR24, DWAA and DWAB files
- **THEN** the ZIP file SHALL open with `BY` as 0, and the others SHALL be refused by name

#### Scenario: Damaged files [exr-yc-damaged]

- **WHEN** a subsampled file is truncated at any byte, has bytes corrupted in any compression, has a B44 or B44A block with bytes left over, or is over the import budget
- **THEN** decoding SHALL NOT panic, and every truncated file, over-budget file and block with bytes left over SHALL be refused

#### Scenario: File > Open [exr-yc-open]

- **WHEN** a subsampled file is opened with File > Open
- **THEN** the canvas SHALL show its colours

## MODIFIED Requirements

### Requirement: OpenEXR images open as 32-bit documents

The engine SHALL decode OpenEXR files, identified by the bytes `76 2F 31 01`
and not by name, without a Qt plugin. It SHALL accept scanline and tiled parts,
half, float and uint channels, and None, RLE, ZIPS, ZIP, PIZ, PXR24, B44, B44A,
DWAA and DWAB compression, reading only the full-resolution level of a
multi-resolution part. `R`, `G`, `B` SHALL open as RGB and `Y` without `RY` or
`BY` as Grayscale, each with transparency when `A` is present, as one layer in a 32-bit document.
A missing colour channel SHALL read as 0. Sample values SHALL be unchanged
except that NaN SHALL open as 0, infinities as ±65504, and premultiplied
colour SHALL be divided by its alpha.

#### Scenario: Half and float RGB [exr-open-rgb]

- **WHEN** a half or float RGB file with values below 0 and above 1 is opened
- **THEN** the document SHALL be 32-bit RGB and every sample SHALL equal the stored one

#### Scenario: Every compression [exr-open-compression]

- **WHEN** the same image is opened from files in each supported compression
- **THEN** the lossless ones SHALL match exactly and the lossy ones within their tolerance

#### Scenario: Tiled and multi-resolution files [exr-open-tiled]

- **WHEN** a tiled file or a mip-mapped tiled file is opened
- **THEN** the document SHALL hold the full-resolution image

#### Scenario: Alpha [exr-open-alpha]

- **WHEN** a premultiplied RGBA file is opened
- **THEN** the layer SHALL hold straight colour and alpha, and an RGBA file whose alpha is 1 everywhere SHALL open as a locked Background

#### Scenario: Luminance [exr-open-gray]

- **WHEN** a file with only a `Y` channel is opened
- **THEN** the document SHALL be 32-bit Grayscale

#### Scenario: Data window [exr-open-window]

- **WHEN** a file's data window differs from its display window
- **THEN** the canvas SHALL be the display window and the layer SHALL be placed at the data window, transparent outside it

#### Scenario: Non-finite samples [exr-open-nonfinite]

- **WHEN** a file with NaN and infinite samples is opened
- **THEN** they SHALL read as 0 and ±65504

### Requirement: Unsupported and malformed files are refused safely

The engine SHALL refuse deep data, subsampling other than half-resolution `RY`
and `BY`, a data window that is not a multiple of the subsampling, files with
no RGB or luminance image, truncated or damaged files, and files over the import budget,
without panicking and before allocating planes for an over-budget image. The
application SHALL show the reason and open no document. Place SHALL name the
reason with the file it could not place.

#### Scenario: Malformed input [exr-refuse-malformed]

- **WHEN** a file is truncated at any byte or has bytes corrupted
- **THEN** decoding SHALL return an error or a document and SHALL NOT panic, and every truncation SHALL be an error

#### Scenario: Over budget [exr-refuse-budget]

- **WHEN** a header declares an image or a tile over the budget
- **THEN** the file SHALL be refused before its pixels are read

#### Scenario: Unsupported features [exr-refuse-unsupported]

- **WHEN** a file with a subsampled colour channel, a luminance/chroma file with an odd data window, a deep file or a file with only a depth channel is opened
- **THEN** no document SHALL open and the message SHALL name the feature

#### Scenario: Refused by Place [exr-refuse-place]

- **WHEN** a file with a subsampled colour channel and a deep file are placed
- **THEN** the summary SHALL name each file with its reason
