# interop/jpeg-2000-file-io Specification

## Purpose
Enable standalone JPEG 2000 images to be exchanged through normal file workflows.

## Requirements

### Requirement: Standalone JPEG 2000 import

The application SHALL open Part 1 JP2 containers and raw J2K codestreams with unsigned 8-bit or 16-bit grayscale or RGB components using zero-origin, full-resolution component geometry. Subsampled or nonzero-origin geometry SHALL be refused. JP2 SHALL preserve declared straight alpha, including all 16-bit alpha values, and interpret indexed component mappings, unsigned 1–16-bit indices and palette alpha. Import SHALL retain native depth, colour identity, source indices and palette data where applicable. A supported Gray or RGB ICC profile SHALL be recognised, matched to the image's colour channels, and handled under the existing incoming profile policy. Profile bytes SHALL be available to the normal save path. A container's signature and brand SHALL determine its type regardless of suffix; JP2 content under `.jp2`, `.jpf`, `.jpx` or `.jpm` SHALL be treated as JP2, while actual Part 2 JPX and Part 6 JPM structures SHALL be refused. Unsupported or inconsistent colour, profile, component and channel mappings, malformed or truncated input and inputs over the budget SHALL be refused without constructing a document.

#### Scenario: Open a JP2 image [jp2-open]
- **WHEN** a supported JP2 image is opened
- **THEN** its dimensions and RGBA pixels are imported without a Qt plugin

#### Scenario: Open a J2K codestream [j2k-open]
- **WHEN** a supported raw J2K codestream is opened
- **THEN** its dimensions and pixels are imported without a Qt plugin

#### Scenario: Supported pixel layouts [jp2-layouts]
- **WHEN** supported grayscale, RGB and declared straight-alpha fixtures are opened
- **THEN** their expected RGBA samples are preserved

#### Scenario: Native 16-bit grayscale and alpha [jp2-gray16-alpha]
- **WHEN** an independently encoded Gray+alpha 16-bit JP2 containing distinct low bytes is opened
- **THEN** its grayscale mode, native depth and exact colour and alpha samples are retained

#### Scenario: Native 16-bit RGB and alpha [jp2-rgba16]
- **WHEN** an independently encoded RGBA 16-bit JP2 containing distinct low bytes is opened
- **THEN** its RGB mode, native depth and exact colour and alpha samples are retained

#### Scenario: Native 16-bit codestream [j2k-native16]
- **WHEN** an independently encoded opaque Gray or RGB 16-bit J2K is opened
- **THEN** its mode, depth and native samples are retained

#### Scenario: Indexed palette and alpha [jp2-indexed]
- **WHEN** an indexed JP2 has a valid palette, component mapping and per-entry alpha definition
- **THEN** its indices, palette values and alpha map are interpreted and retained without silently reducing their precision or dropping unused entries

#### Scenario: Extended palettes retain precision [jp2-palette-extended]
- **WHEN** a valid JP2 palette has more than 256 entries or 16-bit colour or alpha entries
- **THEN** its full palette and indices remain available for lossless save while the working document uses a suitable RGB depth without truncation

#### Scenario: Profile channel match [jp2-profile-import]
- **WHEN** a JP2 contains a recognised Gray or RGB ICC profile matching its mapped colour channels
- **THEN** the incoming profile policy handles the profile and native colour data

#### Scenario: Convert Gray16 with alpha [jp2-gray-profile-convert]
- **WHEN** a Gray16+alpha JP2 with a recognised Gray ICC is opened under Convert to Working
- **THEN** Gray is converted to the RGB working space at 16 bits, the 16-bit alpha remains exact and the original profile is retained as provenance; Preserve and Off keep Gray samples

#### Scenario: Content determines container [jp2-alias]
- **WHEN** JP2 content uses a JP2, JPF, JPX or JPM filename suffix
- **THEN** it opens as JP2, and an actual JPX or JPM container is refused

#### Scenario: Native data at application entrypoints [jp2-entrypoints]
- **WHEN** a supported 16-bit Gray or RGB JP2 is opened via normal Open, Place, or the headless decode entrypoint
- **THEN** the document or placed pixels use the correct colour, alpha and available native depth for that operation

#### Scenario: Indexed retention is budgeted [jp2-index-budget]
- **WHEN** an indexed JP2 approaches the document allocation budget
- **THEN** compressed source retention, native expansion and any save-time re-decode are accounted for or safely refused

#### Scenario: Refuse unsafe input [jp2-refusal]
- **WHEN** input is malformed, truncated, unsupported or exceeds the import budget
- **THEN** import fails without constructing a document

#### Scenario: Refuse inconsistent mappings [jp2-map-refusal]
- **WHEN** palette indices, component mappings, alpha declarations or ICC channel counts are inconsistent or malformed
- **THEN** the file is refused without an out-of-bounds access, panic or partial document

### Requirement: Standalone JPEG 2000 save

Save As SHALL offer lossless JP2 and J2K output at the document's supported 8-bit or 16-bit native depth and Gray or RGB colour mode. JP2 SHALL preserve straight alpha at native depth and SHALL re-emit indexed palettes, indices and alpha when the retained mapping still represents the current composite. A stale mapping MUST NOT replace edited pixels; the current composite SHALL be saved instead. The profile option SHALL embed a recognised matching Gray or RGB ICC profile in JP2 when selected. J2K SHALL flatten transparency against white at the native depth because a raw codestream has no colour, alpha, palette or ICC declaration. Indexed sources SHALL resolve their palette to native colour samples before J2K encoding. The JPEG 2000 options dialog SHALL make the omitted palette, profile and transparency flattening visible when applicable and SHALL allow cancellation without writing. The selected Save As format SHALL determine the container; when no format is selected, the suffix SHALL determine it. Failure SHALL leave an existing destination intact. Lossless output does not claim parity with an unconfirmed CS6 quality slider.

#### Scenario: Save JP2 with alpha [jp2-save]
- **WHEN** a document with transparency is saved as JP2 and reopened
- **THEN** dimensions and RGBA pixels survive losslessly

#### Scenario: Save a raw codestream [j2k-save]
- **WHEN** an opaque document is saved as J2K and reopened
- **THEN** dimensions and RGB pixels survive losslessly and the file starts with the codestream signature

#### Scenario: Raw transparency is flattened [j2k-flatten]
- **WHEN** a transparent document is saved as J2K
- **THEN** its colours are composited against white before encoding

#### Scenario: Raw indexed metadata loss [j2k-indexed]
- **WHEN** an indexed or profile-tagged image is saved as J2K
- **THEN** the user is informed that the raw codestream cannot carry the palette or profile, and resolved native colour samples are written

#### Scenario: Save after an unrelated edit [jp2-save-native-edit]
- **WHEN** 16-bit Gray+alpha and RGBA documents are opened, changed without modifying a source pixel, and saved through the application
- **THEN** mode, depth and sub-8-bit colour and alpha values remain exact

#### Scenario: Save an extended indexed palette [jp2-save-extended]
- **WHEN** a current JP2 source with more than 256 entries, a greater-than-8-bit index and 16-bit palette/alpha values is saved
- **THEN** an independent reader observes the exact indices, palette entries and alpha values, including unused entries

#### Scenario: Save an indexed palette [jp2-save-indexed]
- **WHEN** a current indexed document with palette alpha is saved as JP2
- **THEN** an independent reader observes the original indices, palette entries and alpha map

#### Scenario: Save an application-created indexed image [jp2-index-created]
- **WHEN** a current Indexed document created in the application is saved as JP2
- **THEN** a JP2 palette, indices and alpha are synthesized from its current indexed state without requiring imported JP2 bytes

#### Scenario: Edited index mapping is not reused [jp2-index-stale]
- **WHEN** the current composite no longer matches the retained index, palette and alpha mapping
- **THEN** the saved image contains the current pixels rather than stale indexed data

#### Scenario: Indexed profile conversion invalidates reuse [jp2-index-profile]
- **WHEN** an indexed JP2 is converted to a different profile or its profile is omitted on save
- **THEN** no stale ICC or incorrectly interpreted palette is written

#### Scenario: Embed matching profiles [jp2-save-profile]
- **WHEN** the profile option is selected while saving Gray or RGB JP2 with a recognised matching ICC profile
- **THEN** an independent reader observes that profile and the correct Gray or RGB channel declaration, including when alpha is present

#### Scenario: Save format overrides suffix [jp2-selected-format]
- **WHEN** a JP2 filter is selected with a J2K suffix or a J2K filter with a JP2 suffix, or no filter is explicitly selected
- **THEN** the selected format wins when present and the suffix determines the format otherwise, following existing filename normalization

#### Scenario: File workflow offers both formats [jp2-workflow]
- **WHEN** the user chooses each JPEG 2000 Save As filter and suffix
- **THEN** the selected container is written and can be reopened

#### Scenario: Cancel raw transparency loss [j2k-alpha-notice]
- **WHEN** a transparent image is saved as J2K and the user cancels the transparency-flattening notice
- **THEN** the destination and document remain unchanged

#### Scenario: A failed save preserves the destination [jp2-save-failure]
- **WHEN** JPEG 2000 encoding or the final write guard fails
- **THEN** an existing destination remains unchanged

#### Scenario: PDF compression remains available [jp2-pdf]
- **WHEN** a PDF is exported with JPEG 2000 compression
- **THEN** its image remains a JPEG 2000 codestream under JPXDecode

### Requirement: JPEG 2000 save options preview

After the destination picker, the application SHALL offer a resizable window-modal JPEG 2000 options dialog covering the owner application's available window area for JP2 and J2K Save As and Save a Copy. The dialog SHALL show a bounded non-destructive preview, zoom and panning controls, and the supported settings without inventing encoder features. JP2 SHALL offer its existing profile embedding choice in the dialog using the existing default. J2K SHALL show applicable palette, profile and transparency loss inside the options dialog before writing. The JP2 preview SHALL show a checkerboard when transparency is included and a white matte when it is omitted. The J2K preview SHALL show the white matte. Reduced previews SHALL be identified when zoomed beyond their source detail. Cancellation SHALL leave document and destination unchanged, and the selected format SHALL continue to take precedence over a conflicting suffix.

#### Scenario: Application-sized preview [jp2-preview-layout]
- **WHEN** a JPEG 2000 destination is chosen
- **THEN** a resizable window-modal dialog opens over the application window with a large preview and adjacent settings

#### Scenario: Preview zoom is bounded [jp2-preview-zoom]
- **WHEN** the user zooms or pans a small, thin or large document preview
- **THEN** the preview remains responsive, allocates no zoom-sized raster and does not change the document

#### Scenario: Embed profile choice [jp2-preview-profile]
- **WHEN** JP2 is selected and the user accepts a profile embedding choice
- **THEN** the existing save path uses that choice without a second profile dialog

#### Scenario: Raw metadata warning [jp2-preview-raw]
- **WHEN** J2K is selected for a document with transparency, palette or profile metadata
- **THEN** the options dialog displays the applicable loss notice and remains cancellable before any destination write

#### Scenario: Cancel either save route [jp2-preview-cancel]
- **WHEN** the user cancels the JPEG 2000 dialog from Save As or Save a Copy
- **THEN** no destination bytes, document pixels or save state are changed

#### Scenario: Selected format wins [jp2-preview-format]
- **WHEN** the selected JPEG 2000 format conflicts with the typed suffix
- **THEN** the dialog and output use the selected format

#### Scenario: Target changes during the dialog [jp2-preview-target]
- **WHEN** another application window closes or changes the active document while the options dialog is open
- **THEN** accepting does not save or change a different document

#### Scenario: Visual smoke [jp2-preview-visual]
- **WHEN** a user opens the dialog on a normal application window
- **THEN** preview, zoom and settings remain usable as the dialog is resized

### Requirement: Interactive JPEG 2000 pyramid preview
The JPEG 2000 options dialog SHALL show a source preview using bounded visible-region reads from the composite display pyramid. The preview SHALL support fit, actual pixels, zoom presets, wheel zoom anchored at the cursor and panning.

#### Scenario: Select a preview zoom level
- **WHEN** the user chooses a preset or zooms with the wheel
- **THEN** the percentage updates and the viewport preserves its anchor where the image bounds allow

#### Scenario: Inspect a large document at actual pixels
- **WHEN** the user pans a magnified view across a large document
- **THEN** visible pixels come from the appropriate detail level and no full-frame display allocation is required

### Requirement: Configurable JPEG 2000 output
The writer SHALL route lossless, quality or target size, wavelet, tile size, progression, and supported boxed metadata and transparency selections through both interactive save flows. Missing settings SHALL retain the existing lossless behavior.

#### Scenario: Save with custom encoder settings
- **WHEN** the user chooses a wavelet, tile size and packet order or a lossy rate and saves the document
- **THEN** the encoded stream reflects the applicable values

#### Scenario: Choose JP2 inclusion options
- **WHEN** the user changes transparency protection, XMP, or Exif inclusion for a boxed save
- **THEN** only permitted and selected data is present and a disabled transparency choice composites against white

#### Scenario: Cancel JPEG 2000 options
- **WHEN** the user cancels or changes the save target
- **THEN** the proposed settings are discarded and the destination is unaffected

### Requirement: JPEG 2000 accepted-input ceilings

The application SHALL refuse JPEG 2000 input whose grid geometry, component
geometry, sample signedness or colour space is outside the accepted set, and it
SHALL NOT construct a document from it. A nonzero whole-image origin and a
nonzero per-component origin SHALL be refused rather than sampled with a
saturating shift. A component with XRsiz or YRsiz greater than one (subsampled
4:2:2 or 4:2:0 geometry) SHALL be refused rather than point-sampled. A signed
colour or alpha component SHALL be refused. Enumerated colour other than sRGB
(16) or grayscale (17) and ICC colour other than a matching Gray or RGB profile
SHALL be refused, including SYCC (18), CMYK (12) and CIELab (14). Actual Part 2
JPX and Part 6 JPM containers SHALL be refused, while JP2-branded content under
a JPX or JPM suffix SHALL still be treated as JP2. Each refusal SHALL be pinned
by a regression test so the ceiling cannot be removed silently.

#### Scenario: Refuse nonzero origin and subsampled geometry [jp2-geometry-ceiling]
- **WHEN** a JP2 or J2K declares a nonzero whole-image or per-component origin, or a component with XRsiz or YRsiz greater than one
- **THEN** import is refused and no pixel-shifted or chroma-replicated document is constructed

#### Scenario: Refuse signed samples [jp2-signed-ceiling]
- **WHEN** a JP2 or J2K declares a signed colour or alpha component
- **THEN** import is refused instead of interpreting the samples as unsigned

#### Scenario: Refuse non-Gray/RGB colour [jp2-colour-ceiling]
- **WHEN** a JP2 declares enumerated SYCC, CMYK or CIELab colour, or ICC colour that is not a matching Gray or RGB profile
- **THEN** import is refused instead of mapping the samples to RGB

### Requirement: JPEG 2000 transform selection

The JPEG 2000 writer SHALL let the reversible 5/3 and irreversible 9/7 wavelet
transforms be selected independently of the lossless or lossy rate. An explicit
Reversible choice SHALL use the 5/3 transform at any rate, an explicit
Irreversible choice SHALL use the 9/7 transform at any rate, and an Automatic
choice SHALL use the reversible transform when the output is lossless and the
irreversible transform when it is lossy. The options dialog SHALL offer the
irreversible transform while Lossless is selected instead of forcing the choice
back to Automatic, and the encoded codestream SHALL record the selected
transform.

#### Scenario: Transform is independent of lossless [jp2-transform]
- **WHEN** a document is saved with Lossless selected and the Irreversible transform, and again with Lossless cleared and the Reversible transform
- **THEN** each codestream records the chosen transform, the irreversible one is not bit-exact, and the reversible lossless one round-trips exactly
