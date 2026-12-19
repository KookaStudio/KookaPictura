# codec/iff-format Specification

## Purpose
Read and write Amiga IFF ILBM raster images, including indexed and Amiga display modes, safely and deterministically.

## Requirements

### Requirement: IFF ILBM reader decodes supported variants

The decoder SHALL read `FORM ILBM` containers with `BMHD` and `BODY` chunks, optional `CMAP` and `CAMG` chunks, and ignore unknown chunks. It SHALL support 1-8 bitplane indexed images, uncompressed and ByteRun1-compressed scanlines, mask-plane and transparent-color masking, Extra Half-Brite (`CAMG` bit `0x80`), and HAM6/HAM8 (`CAMG` bit `0x800`). Planar rows SHALL be read most-significant bit first, with each scanline's planes in order and the mask plane after them. HAM SHALL treat the top two bits of each pixel as 00 palette index, 01 blue replacement, 10 red replacement and 11 green replacement, expanding 4-bit HAM6 values as `n * 0x11` and 6-bit HAM8 values as `(n << 2) | (n >> 4)`. Missing `CMAP` entries SHALL use a monochrome or grayscale default; opaque plain indexed and EHB images SHALL retain their indices, palette and color count.

#### Scenario: Indexed ILBM images decode [iff-read-indexed]

- **WHEN** uncompressed and ByteRun1-compressed indexed ILBM fixtures with padded rows, varying bitplane counts and CMAP entries are decoded
- **THEN** their dimensions and colors match the independently established expected pixels

#### Scenario: Amiga display modes decode [iff-read-amiga-modes]

- **WHEN** EHB, HAM6 and HAM8 ILBM fixtures are decoded
- **THEN** their colors match the palette, half-bright and hold-and-modify rules

#### Scenario: Mask and transparent color produce alpha [iff-read-alpha]

- **WHEN** an ILBM file has a mask plane or transparent-color masking
- **THEN** mask-zero and transparent-color pixels have zero alpha and other pixels are opaque

#### Scenario: Default palette applies when CMAP is absent [iff-read-default-palette]

- **WHEN** an ILBM file omits CMAP
- **THEN** monochrome and grayscale default palettes produce the expected colors

### Requirement: IFF rejects unsafe or unsupported input

The decoder SHALL validate container bounds, chunk lengths, dimensions, plane count, masking, compression and allocation against the image budget before allocating and while decoding. It SHALL return a safe error for truncated or inconsistent data and an unsupported error for lasso masks, unsupported compression, non-ILBM form types, HAM plane counts other than 6 or 8, and deep images over 8 bitplanes. It SHALL NOT panic or allocate from declared dimensions over budget.

#### Scenario: Malformed data is refused [iff-refuse-malformed]

- **WHEN** a header, chunk, palette, row or ByteRun1 packet is truncated or invalid, or the image exceeds its budget
- **THEN** decoding fails without panic or an excessive allocation

#### Scenario: Unsupported variants are refused [iff-refuse-unsupported]

- **WHEN** a file uses a lasso mask, unsupported compression, another form type, an invalid HAM plane count or more than eight bitplanes
- **THEN** decoding reports unsupported rather than guessing an interpretation

### Requirement: IFF writer preserves representable color

The writer SHALL produce deterministic `FORM ILBM` with a 20-byte `BMHD`, a `CMAP` and a ByteRun1-compressed `BODY`. It SHALL preserve a current indexed palette and indices, use an 8-bit grayscale palette for grayscale content, and otherwise build an exact palette when at most 256 colors are present or an adaptive 256-color palette. Transparency SHALL be composited over white. Non-sRGB working colors SHALL be converted to sRGB and the profile omitted. The application SHALL disclose these conversions before writing. The writer SHALL choose 1-8 bitplanes covering the used indices and preserved palette entries, and SHALL refuse dimensions outside the 16-bit `BMHD` range without replacing the destination.

#### Scenario: Indexed and grayscale output round trips [iff-write-indexed]

- **WHEN** representable indexed and grayscale images are saved and decoded independently
- **THEN** their dimensions and colors match the source

#### Scenario: RGB and transparency conversion [iff-write-rgb]

- **WHEN** an RGB image with transparency or more than 256 colors is saved and independently decoded
- **THEN** its pixels match the white composite or the adaptive palette output and the file has no alpha plane

#### Scenario: Invalid output is refused [iff-write-limits]

- **WHEN** output dimensions or source data exceed ILBM representation limits
- **THEN** saving fails without replacing the destination

#### Scenario: Encoding is deterministic [iff-write-deterministic]

- **WHEN** the same source is encoded twice
- **THEN** both files are byte-identical

### Requirement: IFF application workflows are integrated

The application SHALL expose IFF in Open, Open As, Place and save format selection and route supported IFF through the engine in each workflow. Opening an opaque indexed ILBM SHALL retain its decoded palette and samples as native source data for a lossless later save while they remain current. It SHALL use the existing save routing and preserve atomic destination replacement on failure or cancellation. Before a save that discards transparency or otherwise changes unrepresentable source content, it SHALL disclose the conversion and allow cancellation without modifying the document or destination.

#### Scenario: IFF opens and places [iff-workflow-import]

- **WHEN** a supported IFF is selected through Open, Open As or Place
- **THEN** the application creates the requested document or placed content with the expected pixels without requiring a Qt IFF plugin

#### Scenario: IFF saves through application routes [iff-workflow-save]

- **WHEN** representable content is saved as IFF through each applicable Save, Save As and Save a Copy route
- **THEN** the destination contains an ILBM whose independently decoded pixels match the source

#### Scenario: Lossy conversion is disclosed and can be cancelled [iff-workflow-conversion]

- **WHEN** saving content requiring conversion, including RGB quantization, transparency composited over white or a non-sRGB profile
- **THEN** the application discloses the conversion before writing and cancellation leaves the document and existing destination unchanged

#### Scenario: Failed application save preserves destination [iff-workflow-atomic]

- **WHEN** an IFF save fails after a destination has been selected
- **THEN** any existing destination remains unchanged and the application reports the failure

#### Scenario: An independent desktop application opens saved IFF [iff-external-interop]

- **WHEN** a representative indexed ILBM saved by the application is opened in an independent desktop image editor
- **THEN** the dimensions and visible colors match the source image
