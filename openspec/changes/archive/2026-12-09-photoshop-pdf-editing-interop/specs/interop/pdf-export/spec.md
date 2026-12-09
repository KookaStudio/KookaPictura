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
  layer information block, each padded to 4 bytes), and its inflated length as
  `/StandardImageFileLength`;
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
composite. Alpha and spot channels, and Indexed, Duotone, Bitmap, and
Multichannel payloads, SHALL be carried only by the `/Pictura` stream.
Photoshop reopening is claimed only for the Adobe subset and only once checked
in Photoshop.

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

- **WHEN** an Indexed document, and an RGB document with an alpha channel, are written with Preserve Editing on
- **THEN** the Indexed file has no `/AdobePhotoshop` data, and the RGB file's `/AdobePhotoshop` rebuild has no extra channel while its `/Pictura` PSD keeps the alpha channel

#### Scenario: Encrypted files carry the data [pdf_photoshop_data_encrypted]

- **WHEN** a two-layer document is written with Preserve Editing on and an open password, then decrypted with that password
- **THEN** the `/AdobePhotoshop` data rebuilds the two layers

#### Scenario: The layout matches Photoshop's own [pdf_photoshop_matches_reference]

- **WHEN** a written file and each Photoshop-saved reference PDF in the corpus are compared
- **THEN** both have the same `/Private` keys, the same stream filters and predictor, and `StandardImageFileData` blocks that start `Layr`, `LMsk`, and each reference also rebuilds to a PSD with layers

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
