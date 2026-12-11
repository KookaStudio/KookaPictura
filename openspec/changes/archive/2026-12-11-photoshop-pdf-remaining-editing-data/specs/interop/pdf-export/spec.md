# Spec Delta: interop/pdf-export

## MODIFIED Requirements

### Requirement: Preserve Photoshop Editing Capabilities

With Preserve Photoshop Editing Capabilities on, the page SHALL carry the
document's PSD serialization in a private `/PieceInfo /Pictura` stream, and
`File > Open` of that PDF SHALL restore the layered document. The payload SHALL
honour the Layers (off: flattened), Alpha Channels, Spot Colors, and Notes
options. Spot channels SHALL be told apart from alpha channels by the
document's stored channel display information, not by channel order. Alpha
Channels off SHALL drop only non-spot extra channels; Spot Colors off SHALL drop
only spot extra channels; the two options SHALL keep the other kind. The
payload's channel-name and channel-display resources SHALL describe exactly the
channels the payload carries. A layered document saved with the option off SHALL
warn that the format cannot hold its features.

For a Gray, RGB, CMYK, or Lab payload at 8 or 16 bits, the page SHALL also
carry the editing data in the layout Photoshop writes, split from the same PSD
serialization:

- a `/PieceInfo /AdobePhotoshop` dictionary with `/LastModified` and a
  `/Private` dictionary;
- `/Private` SHALL hold an `/ImageResources` stream (the image-resources
  section), a `/StandardImageFileData` stream (the layer information as an
  `8BIM` `Layr` block, the global layer mask as `LMsk`, then each additional
  layer information block, each padded to 4 bytes, ending with an `FMsk`
  block), and its inflated length as `/StandardImageFileLength`;
- a payload without a global layer mask SHALL get Photoshop's default (RGB red
  overlay at 50% opacity, kind 128) in `LMsk`, and `/ImageResources` SHALL
  carry a ResolutionInfo resource (the page resolution when the document
  stores none, added to this copy only), because Photoshop failed to open
  editing data with either empty;
- `/Private` SHALL also hold a `/CompositeImage` image of the payload's colour
  channels, Flate-compressed with TIFF predictor 2, in the payload's mode and
  depth, CMYK written as ink amount;
- `/Private` SHALL carry `/RoundTrip`, `/EmbedFonts`, `/SaveTransparency`, and
  `/ExportCrispy` true and `/UseTextOutlines` false.

Rebuilding a PSD from that data alone SHALL give the payload's layers and
composite. Bitmap, Indexed, and Duotone payloads, and the extra channels of an
8-bit payload, SHALL also carry Photoshop's data as the requirements
"Photoshop editing data for Bitmap, Indexed, and Duotone" and "Photoshop
editing data for alpha and spot channels" state. The extra channels of a
16-bit payload SHALL be carried only by the `/Pictura` stream, and Photoshop
PDF SHALL stay refused for Multichannel. Photoshop reopening is claimed only
for the Adobe subset and only once checked in Photoshop.

#### Scenario: Photoshop's editing data is written [pdf_photoshop_piece_info]

- **WHEN** a two-layer RGB document is written with Preserve Editing on
- **THEN** the page's `/PieceInfo` holds both `/Pictura` and `/AdobePhotoshop`, whose `/Private` dictionary holds the three streams, the inflated length, and the five flags
- **AND** a document without a resolution or global layer mask still gets a 14-byte default `LMsk` block and a ResolutionInfo resource in the Photoshop data, while its `/Pictura` PSD stays without a resolution

#### Scenario: Photoshop's data alone rebuilds the layers [pdf_photoshop_data_rebuilds]

- **WHEN** a PSD is rebuilt from only the `/AdobePhotoshop` data of a written document with a pixel layer and a type layer
- **THEN** it has the same layer names, layer pixels, type layer text, resolution, and composite as the embedded `/Pictura` PSD

#### Scenario: psd-tools reads the rebuilt PSD [pdf_photoshop_data_psd_tools]

- **WHEN** the rebuilt PSD is read by psd-tools
- **THEN** it reports the document's size, mode, and layer names

#### Scenario: Gray, CMYK, Lab, and 16-bit rebuild [pdf_photoshop_data_modes]

- **WHEN** Gray, CMYK, and Lab documents at 8 bits, and an RGB document at 16 bits, are written with Preserve Editing on and rebuilt from the `/AdobePhotoshop` data
- **THEN** each rebuilt PSD has the source's mode, depth, and composite samples

#### Scenario: Data outside the subset stays in Pictura's payload [pdf_photoshop_data_ceiling]

- **WHEN** a 16-bit RGB document with an alpha channel is written with Preserve Editing on and 16-bit output kept
- **THEN** its `/AdobePhotoshop` rebuild has no extra channel, while its `/Pictura` PSD keeps the alpha channel

#### Scenario: Encrypted files carry the data [pdf_photoshop_data_encrypted]

- **WHEN** a two-layer document is written with Preserve Editing on and an open password, then decrypted with that password
- **THEN** the `/AdobePhotoshop` data rebuilds the two layers

#### Scenario: The layout matches Photoshop's own [pdf_photoshop_matches_reference]

- **WHEN** each Photoshop-saved reference PDF in the corpus is compared with a file Pictura writes for a document of the same mode
- **THEN** both have the same `/Private` keys apart from `/SpotChannels`, the same composite filter and colour-space family, and the same first `StandardImageFileData` block; each reference has an `FMsk` block and rebuilds to a PSD, with layers when its mode has them, and a Bitmap reference decodes to both black and white

#### Scenario: Photoshop reopens the file with its layers [pdf_photoshop_opens_in_photoshop]

- **WHEN** a Pictura PDF of a document with a pixel layer, a type layer, and a hidden layer, saved with Preserve Editing on, is opened in Adobe Photoshop
- **THEN** Photoshop shows the layers with their names and visibility, the type layer is editable, and Save keeps the file a Photoshop PDF

#### Scenario: The PSD is embedded [pdf_embeds_psd]

- **WHEN** a two-layer document is written with Preserve Editing on
- **THEN** the page's `/PieceInfo /Pictura /Private /PSD` stream decodes to a PSD with two layers

#### Scenario: Reopening restores the layers [pdf_reopen_layers]

- **WHEN** that PDF is opened with `File > Open`
- **THEN** the document has the same two layers and composite

#### Scenario: Layers off embeds a flattened PSD [pdf_layers_off]

- **WHEN** the two-layer document is written with Preserve Editing on and Layers off
- **THEN** the embedded PSD has no layer tree beyond the background

#### Scenario: Spot Channels are kept [pdf_spot_colors]

- **WHEN** a document with one spot channel and one alpha channel is written with Preserve Editing on, Alpha Channels on, and Spot Colors on
- **THEN** the embedded PSD carries both extra channels and both stored names

#### Scenario: Spot Colors off drops only the spot [pdf_spot_colors_off]

- **WHEN** the same document is written with Spot Colors off and Alpha Channels on
- **THEN** the embedded PSD carries the alpha channel but not the spot channel, and the remaining channel keeps its name

#### Scenario: Alpha Channels off keeps the spot [pdf_alpha_off_keeps_spot]

- **WHEN** the same document is written with Alpha Channels off and Spot Colors on
- **THEN** the embedded PSD carries the spot channel under the spot's name and not the alpha channel

#### Scenario: Preserve Editing off warns for a layered document [pdf_flat_warns]

- **WHEN** a two-layer document is confirmed in the PDF dialog with Preserve Editing off
- **THEN** the format-features warning is shown before writing

#### Scenario: A PDF without the payload is refused on open [pdf_open_foreign_refused]

- **WHEN** a PDF with no Pictura payload is opened
- **THEN** the open fails without replacing the document

## ADDED Requirements

### Requirement: Photoshop XMP layer properties

When the page carries the `/AdobePhotoshop` editing data, the document's XMP
packet SHALL carry the `photoshop:` properties Photoshop writes beside it:
`ColorMode` (the PSD colour-mode number), `ICCProfile` (the description of the
embedded ICC profile, when there is one), and `TextLayers`. `TextLayers` SHALL
be an `rdf:Bag` with one entry per type layer of the payload, bottom-first and
depth-first. Each entry SHALL hold `LayerName`, the layer's name, and
`LayerText`, the layer's text. The bag SHALL be left out when the payload has no
type layer. A file without `/AdobePhotoshop` data, and a PDF/A-1b file, SHALL
carry no `photoshop:` properties.

#### Scenario: Type layers are listed in the XMP [pdf_photoshop_xmp_text_layers]

- **WHEN** an RGB document with a pixel layer and two type layers is written with Preserve Editing on
- **THEN** the XMP has `photoshop:ColorMode` 3 and a `photoshop:TextLayers` bag with the two type layers' names and texts, bottom first, and no entry for the pixel layer

#### Scenario: No Adobe data, no photoshop properties [pdf_photoshop_xmp_absent]

- **WHEN** the same document is written with Preserve Editing off, with Layers off, and as PDF/A-1b, and a Duotone document whose options do not parse is written with Preserve Editing on
- **THEN** the Preserve-off, PDF/A-1b, and Duotone files' XMP has no `photoshop:` property, and the Layers-off file has `photoshop:ColorMode` but no `photoshop:TextLayers`

#### Scenario: The profile is named [pdf_photoshop_xmp_icc]

- **WHEN** a document with an embedded ICC profile is written with Preserve Editing on
- **THEN** `photoshop:ICCProfile` is the profile's description

#### Scenario: The XMP matches Photoshop's own [pdf_photoshop_xmp_reference]

- **WHEN** each Photoshop-saved reference PDF in the corpus is read
- **THEN** its `photoshop:TextLayers` has one entry per type layer of its rebuilt PSD, with the same texts in the same order, and a written file uses the same property names and nesting

### Requirement: Photoshop editing data for Bitmap, Indexed, and Duotone

With Preserve Photoshop Editing Capabilities on, a Bitmap (1-bit), Indexed
(8-bit), or Duotone (8-bit) payload SHALL also carry `/PieceInfo
/AdobePhotoshop` in the layout Photoshop writes for that mode:

- for Bitmap and Indexed, `/StandardImageFileData` SHALL hold no `Layr` or
  `LMsk` block;
- in every mode, `/StandardImageFileData` SHALL end with an `FMsk` block, the
  payload's own or Photoshop's default;
- a Bitmap `/CompositeImage` SHALL be a 1-bit `DeviceGray` image, CCITT Group 4
  (`/K -1`, `/BlackIs1 false`);
- an Indexed `/CompositeImage` SHALL be `/Indexed` over the palette's base space
  with the 256-entry palette, and `/Private` SHALL carry `/TransparentIndex`,
  the document's transparency index or 255;
- a Duotone `/CompositeImage` SHALL be `/Indexed` over a `DeviceN` space of the
  inks plus three `None` components, whose lookup holds each ink's amount and an
  approximate RGB preview, and `/ImageResources` SHALL carry the Duotone
  Options as resource 1018, without the colour-mode-data section's leading
  2-byte version.

A PSD rebuilt from that data alone SHALL have the payload's mode, depth,
colour-mode data, and composite. A Duotone payload whose options do not parse
SHALL carry only `/Pictura`. Photoshop PDF SHALL stay refused for Multichannel,
as Photoshop refuses it.

#### Scenario: Indexed data has the palette and no layers [pdf_photoshop_data_indexed]

- **WHEN** an Indexed document is written with Preserve Editing on
- **THEN** `/Private` holds `/TransparentIndex` 255 beside the usual keys, the blocks are `FMsk` alone, the composite is `/Indexed`, and the rebuilt PSD is Indexed with the same palette and indices

#### Scenario: Bitmap data is Group 4 [pdf_photoshop_data_bitmap]

- **WHEN** a Bitmap document is written with Preserve Editing on
- **THEN** the composite is 1-bit CCITT with `/K -1` and `/BlackIs1 false`, the blocks are `FMsk` alone, and the rebuilt 1-bit Bitmap PSD has the same pixels

#### Scenario: Duotone data carries its inks [pdf_photoshop_data_duotone]

- **WHEN** a flat Duotone document with a Black and a red ink is written with Preserve Editing on
- **THEN** `/ImageResources` holds the Duotone Options without their version as resource 1018, the composite is `/Indexed` over `DeviceN [Black, Red Ink, None, None, None]` with a 1280-byte lookup that starts with full ink and ends with paper, and the rebuilt PSD is Duotone with the same options and samples

#### Scenario: Group 4 decodes what it encodes [pdf_ccitt_g4_roundtrip]

- **WHEN** rows with long runs, alternating pixels, and noise are encoded as Group 4 and decoded
- **THEN** the decoded pixels equal the input, and a truncated stream is refused

#### Scenario: Unsupported modes stay in Pictura's payload [pdf_photoshop_data_flat_ceiling]

- **WHEN** a Duotone document whose options do not parse is written with Preserve Editing on, and a Multichannel document is written as Photoshop PDF
- **THEN** the first carries `/Pictura` and no `/AdobePhotoshop`, and the second is refused

### Requirement: Photoshop editing data for alpha and spot channels

With Preserve Photoshop Editing Capabilities on, the extra channels of an 8-bit
Gray, RGB, CMYK, Lab, or Duotone payload SHALL be carried in Photoshop's
editing data as Photoshop writes them:

- `/StandardImageFileData` SHALL end with an `8BIM` `Alph` block: the total
  and extra channel counts, then one record per extra channel in the payload's
  channel order. Each record SHALL hold its index, a word that is 0 for a
  Masked Areas alpha and -1 otherwise, and tagged items. The items SHALL be
  `name` (Unicode), `kind` (`prot` Masked Areas, `sele` Selected Areas, `spot`),
  `opac` (the display opacity or solidity as a byte), `colr` (the display
  colour), `id  ` (the channel's identifier), and, for an alpha, `data` (a
  rect, compression 3, and the plane zipped with prediction);
- `/ImageResources` SHALL then carry none of the alpha-name, alpha-identifier,
  and display-information resources (1006, 1045, 1053, 1077);
- `/Private` SHALL carry `/SpotChannels << /N n /XObject … >>` with one image
  per spot channel, in channel order: the plane's stored values as an 8-bit
  `/Indexed` image over a `Separation` named for the channel, whose lookup maps
  a stored value to its ink amount.

The Alpha Channels and Spot Colors options SHALL apply as they do to the
payload. The merged transparency of a payload SHALL NOT be carried as a
channel. Rebuilding a PSD from Photoshop's data SHALL give the payload's
extra channels with their pixels, names, and display information.

#### Scenario: Alpha and spot channels are carried [pdf_photoshop_data_channels]

- **WHEN** an RGB document with a Masked Areas alpha "Hair" and a spot channel "PANTONE 185 C" is written with Preserve Editing, Alpha Channels, and Spot Colors on
- **THEN** the blocks end `FMsk`, `Alph` with 5 total and 2 extra channels, `/ImageResources` lacks 1006, 1045, 1053, and 1077, `/SpotChannels` holds one `/Indexed` image over `Separation /PANTONE 185 C` with a lookup from 255 down to 0, and the rebuilt PSD has both channels with the payload's pixels, names, and display information

#### Scenario: The channel options apply [pdf_photoshop_data_channels_options]

- **WHEN** the same document is written with Alpha Channels off, with Spot Colors off, and with both off
- **THEN** the rebuilt channels are the spot alone, the alpha alone, and none, and `/SpotChannels` is present only while Spot Colors is on

#### Scenario: Merged transparency is no channel [pdf_photoshop_data_merged_transparency]

- **WHEN** an RGB document with a transparent pixel and no extra channel is written with Preserve Editing on
- **THEN** its blocks have no `Alph`, and the rebuilt PSD has no extra channel

#### Scenario: The rebuild matches Photoshop's own PSD [pdf_photoshop_data_matches_photoshop_psd]

- **WHEN** a Photoshop-saved reference PDF has the PSD Photoshop saved of the same document beside it in the corpus
- **THEN** the PSD rebuilt from the PDF has the same mode, colour-mode data, extra-channel pixels, names, and display information as Photoshop's PSD

#### Scenario: Alph records read back [pdf_photoshop_alph_roundtrip]

- **WHEN** an `Alph` block is written for a spot, a Masked Areas alpha, and a Selected Areas alpha at 30% opacity, and read back
- **THEN** each channel's name, kind, opacity, colour, and identifier return, the alphas' planes return, the spot has no plane, and a partial data rect fills black outside for Masked Areas and white for Selected Areas
