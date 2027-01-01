## RENAMED Requirements

- FROM: `### Requirement: The main image opens and omissions are reported`
- TO: `### Requirement: Every image opens as a layer and omissions are reported`

## MODIFIED Requirements

### Requirement: OpenEXR images open as 32-bit documents

The engine SHALL decode OpenEXR files, identified by the bytes `76 2F 31 01`
and not by name, without a Qt plugin. It SHALL accept scanline and tiled parts,
half, float and uint channels, and None, RLE, ZIPS, ZIP, PIZ, PXR24, B44, B44A,
DWAA and DWAB compression, reading only the full-resolution level of a
multi-resolution part. `R`, `G`, `B` SHALL open as RGB and `Y` without `RY` or
`BY` as Grayscale, each with transparency when `A` is present, in a 32-bit document.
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

### Requirement: Every image opens as a layer and omissions are reported

When a file holds several images, the engine SHALL open each as its own 32-bit
pixel layer, placed by its data window. An image is a part's unprefixed RGB or
luminance channels, or a named layer's `R`, `G` and `B`, or its `Y`, with `A`
when present. A `Y` beside an `X` is part of a vector and not an image, except
that a file with no image SHALL open its first unprefixed `Y`. At most 8000
images SHALL be opened. A layer SHALL be named after its part, or after
its channel prefix led by the part's name when the file has several parts, or
after the file when it has neither.

The main image, which is the first unprefixed one or the first of all when
there is none, SHALL be the bottom layer, visible and active. The others SHALL
be above it in file order, hidden. The document SHALL be RGB when any opened
image is in colour. A single opaque image that covers the canvas SHALL open as
a locked Background. Place SHALL bring in the main image alone.

The application SHALL tell the user which layers and channels were left out, on
Open and on Revert. File > Save of a document with several layers SHALL open
Save As instead of replacing the file, and a save without a user SHALL refuse.

#### Scenario: Parts [exr-layers-parts]

- **WHEN** a file with RGB, luminance and luminance/chroma parts of different sizes and a depth part is opened
- **THEN** each image SHALL be a named layer at its data window with the stored samples, only the main one visible, and the depth channel SHALL be reported

#### Scenario: Channel groups [exr-layers-groups]

- **WHEN** a single-part file with an unprefixed image, two named layers, a vector and a depth channel is opened
- **THEN** the three images SHALL be layers with the unprefixed one at the bottom, and the vector and depth channels SHALL be reported

#### Scenario: Vector parts [exr-layers-vector]

- **WHEN** a file with a part of unprefixed `X`, `Y` and `Z` channels and an RGB part is opened, and then a file with the vector alone
- **THEN** the first SHALL open the RGB image and report the vector's channels, and the second SHALL open its `Y`

#### Scenario: Only named layers [exr-open-layer]

- **WHEN** every colour channel in a file has a layer prefix
- **THEN** the first layer SHALL be the visible bottom one

#### Scenario: Luminance and colour [exr-layers-mixed]

- **WHEN** a file's main image is luminance and another is RGB
- **THEN** the document SHALL be RGB and the luminance layer SHALL be neutral with the stored values

#### Scenario: Several parts and extra channels [exr-open-multipart]

- **WHEN** a file with a depth part and a colour part with extra channels is opened
- **THEN** the colour image SHALL open and the status bar SHALL name the channels left out

#### Scenario: Layers in the application [exr-layers-open]

- **WHEN** a file with several parts is opened, a hidden layer is shown, and the file is placed in another document
- **THEN** the canvas SHALL show the main image, then the shown layer, and Place SHALL add one layer with the main image

#### Scenario: Native save [exr-layers-psd]

- **WHEN** an opened file with several layers is saved as PSD and reopened
- **THEN** the layers' names, positions, visibility and samples SHALL be the same

#### Scenario: Save over a file with layers [exr-layers-save]

- **WHEN** a file with two named layers is opened and saved with File > Save
- **THEN** Save As SHALL open with Photoshop chosen, cancelling SHALL leave the file unchanged, and choosing the same file SHALL warn before it is flattened

#### Scenario: Damaged files with layers [exr-layers-damaged]

- **WHEN** a file with several images is truncated at any byte or has any byte corrupted
- **THEN** decoding SHALL NOT panic, and every truncated file SHALL be refused

#### Scenario: Revert [exr-revert-report]

- **WHEN** a file with a depth part is reverted, and then reverted after it was replaced by one that cannot be opened
- **THEN** the status bar SHALL name what was left out, and then the reason for the refusal

### Requirement: Unsupported and malformed files are refused safely

The engine SHALL refuse deep data, subsampling other than half-resolution `RY`
and `BY`, a data window that is not a multiple of the subsampling, files with
no RGB or luminance image, truncated or damaged files, and files over the import budget,
without panicking and before allocating planes for an over-budget image. An
image other than the main one that has such a subsampling or data window, does
not fit the budget beside the images opened before it, or is in another part
whose blocks are damaged, SHALL be left out and reported with the reason
instead. An image that is left out SHALL NOT count against the budget. The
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

#### Scenario: Another image that cannot be opened [exr-layers-unopenable]

- **WHEN** another image of a file has a subsampled colour channel or an odd luminance/chroma data window, does not fit the budget, is past the 8000th, or is in a part with a repeated block
- **THEN** the main image SHALL open, and the user SHALL be told which layer was left out and why

#### Scenario: Refused by Place [exr-refuse-place]

- **WHEN** a file with a subsampled colour channel and a deep file are placed
- **THEN** the summary SHALL name each file with its reason
