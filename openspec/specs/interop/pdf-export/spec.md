# interop/pdf-export Specification

## Purpose
`File ▸ Save As ▸ Photoshop PDF`: a Qt-free engine writer that saves the
document composite as a one-page PDF with its top type layers as live text
(colour by mode, compression,
downsampling, transparency, standards, security, Fast Web View), the Save
Adobe PDF dialog and `.joboptions` presets that configure it, and the reopen of
Pictura's own Photoshop PDFs from their embedded PSD.

## Requirements

### Requirement: Photoshop PDF is a Save As format

Save As SHALL offer `Photoshop PDF (*.PDF *.PDP)`. Saving to a `.pdf` or `.pdp`
path SHALL open the Save Adobe PDF dialog before anything is written; Cancel
SHALL write nothing and leave the document unchanged. A confirmed save SHALL
write the file atomically (temp file plus rename), record the `.pdf` path as
the document's path, and clear the modified state. Save on a document whose
path is a `.pdf` SHALL open the Save Adobe PDF dialog again, seeded with the
options that document was last saved with. A refused or failed write SHALL
leave any existing file intact and report failure.

#### Scenario: Save As lists Photoshop PDF [pdf_save_as_format]

- **WHEN** the Save As format list is shown
- **THEN** it contains `Photoshop PDF (*.PDF *.PDP)` and a path chosen with it gets the `.pdf` suffix

#### Scenario: A PDF save records the path and clears modified [pdf_path_becomes_pdf]

- **WHEN** a modified document is saved to `poster.pdf` through the PDF options
- **THEN** a PDF is written at `poster.pdf`, the document's path is `poster.pdf`, and it is no longer modified

#### Scenario: Save on a PDF path reopens the dialog with its settings [pdf_resave_shows_dialog]

- **WHEN** a document saved as a PDF with JPEG compression is edited and saved again
- **THEN** the Save Adobe PDF dialog opens with JPEG compression selected

#### Scenario: Cancel writes nothing [pdf_cancel_writes_nothing]

- **WHEN** the Save Adobe PDF dialog is cancelled
- **THEN** no file is written and the document's path and modified state are unchanged

#### Scenario: A failed write leaves the old file [pdf_atomic_failure]

- **WHEN** a PDF save targets a directory that does not exist
- **THEN** it reports failure and creates no file

### Requirement: The page holds the composite as one image

The writer SHALL produce one page whose MediaBox is the document size in points
at its resolution (`pixels × 72 / ppi`, 72 ppi when the resolution is unknown)
and whose content draws the document's rendered composite as one image filling
the page, less the type layers written as live text, which are drawn over it.
The file SHALL be a structurally valid PDF whose header version is the selected
compatibility level's.

#### Scenario: Page size follows the resolution [pdf_page_size]

- **WHEN** a 600 × 300 px document at 300 ppi is written
- **THEN** the MediaBox is 144 × 72 points

#### Scenario: The page renders the composite [pdf_renders_composite]

- **WHEN** an RGB document with ZIP compression is written and rendered by a PDF renderer at the document's resolution
- **THEN** the rendered pixels equal the CPU composite

#### Scenario: The file is structurally valid [pdf_valid_structure]

- **WHEN** a written PDF is checked by a PDF validator
- **THEN** it reports no structural errors and the header names the selected PDF version

### Requirement: Type layers are written as live text

A visible type layer that no other content covers SHALL be written as PDF text
set in its embedded font over the page image, not as pixels in the image, so
its text can be selected, searched, copied, and edited in a PDF editor; the
page image SHALL then be the composite without that layer. A type layer
qualifies when every visible layer above it in the stack is itself a
qualifying type layer, reached only through groups that do not change
compositing (pass-through, or Normal at full opacity, without a mask, vector
mask, or layer effects), and the layer itself is Normal, unclipped, has no
mask, vector mask, layer effects, or warp, and sets its text in one style.
Its font SHALL be embedded whole as a `Type0` font with `Identity-H` encoding
and a `ToUnicode` map: TrueType outlines as `FontFile2`, CFF outlines as
`FontFile3 /OpenType` (PDF 1.6 and later only). Its fill colour SHALL be
written in the page image's colour space. Layer opacity below 100% SHALL be
written as a constant-alpha graphics state where transparency is kept. A type
layer that does not qualify, whose font forbids embedding, whose CFF font the
compatibility level cannot carry, or whose opacity the level cannot keep, SHALL
stay in the page image. The Preserve Photoshop Editing payload and the page
thumbnail SHALL hold the full document.

#### Scenario: A top type layer is live text [pdf_live_text]

- **WHEN** an RGB document with a type layer reading `Kooka Pictura` above a pixel layer is written
- **THEN** the page uses a `Type0` `Identity-H` font with an embedded `FontFile2`, a text extractor reads `Kooka Pictura`, and the page image equals the composite without the type layer

#### Scenario: Live text renders like the composite [pdf_live_text_renders]

- **WHEN** that PDF is rendered by a PDF renderer at the document's resolution
- **THEN** the rendered pixels match the full composite, glyph edges aside

#### Scenario: Covered type stays in the image [pdf_live_text_covered]

- **WHEN** a pixel layer lies above the type layer
- **THEN** no font is written and the page image equals the full composite

#### Scenario: Faded type follows the transparency rule [pdf_live_text_opacity]

- **WHEN** the type layer is at 50% opacity and written at Acrobat 6, then at Acrobat 4
- **THEN** Acrobat 6 draws it as live text under a graphics state with `/ca 0.5`, and Acrobat 4 keeps it in the page image

#### Scenario: Live text colour follows the output conversion [pdf_live_text_colour]

- **WHEN** a document with red type is written with Convert to Destination, Photocraft Coated CMYK, Include Destination Profile
- **THEN** the text is filled in the image's ICC-based CMYK colour space with the converted red

#### Scenario: Saving from the app keeps type live [pdf_live_text_app]

- **WHEN** a document with a type layer is saved as Photoshop PDF from the app
- **THEN** the written file embeds the layer's font and carries its text

### Requirement: Colour follows the document mode

The image colour space SHALL follow the output mode: Bitmap as 1-bit gray with
CCITT Group 4, Grayscale as gray, RGB and Duotone as RGB, a CMYK source as
DeviceCMYK, a Lab source as CIE Lab (D50), and an unedited Indexed source as an
indexed RGB palette. A Multichannel document SHALL be refused. With No
Conversion and the ICC Profile option on, a Gray or RGB image SHALL be tagged
with the document's profile (sRGB when untagged); with it off, it SHALL use the
device colour space.

#### Scenario: Grayscale writes a gray image [pdf_gray]

- **WHEN** a Grayscale document is written
- **THEN** the image has one colour component and renders as the gray composite

#### Scenario: A CMYK source writes DeviceCMYK [pdf_cmyk]

- **WHEN** a document read from a CMYK file is written with No Conversion
- **THEN** the image is DeviceCMYK and renders to the same colours as the composite

#### Scenario: A Lab source writes a Lab image [pdf_lab]

- **WHEN** a document read from a Lab file is written
- **THEN** the image colour space is `/Lab` with a D50 white point

#### Scenario: An Indexed source writes its palette [pdf_indexed]

- **WHEN** an unedited Indexed document is written with ZIP compression
- **THEN** the image is `/Indexed` over its 256-entry palette and renders as the composite

#### Scenario: Bitmap uses CCITT Group 4 [pdf_bitmap_ccitt]

- **WHEN** an unedited Bitmap document is written
- **THEN** the image is 1 bit per component with `CCITTFaxDecode` `K -1` and renders to the same black and white pixels

#### Scenario: Multichannel is refused [pdf_multichannel_refused]

- **WHEN** a Multichannel document is written as Photoshop PDF
- **THEN** the write fails with a message that Photoshop PDF does not support Multichannel and writes no file

#### Scenario: The ICC profile is embedded [pdf_icc_embed]

- **WHEN** an Adobe RGB document is written with the ICC Profile option on, and again with it off
- **THEN** the first image is ICCBased with the Adobe RGB profile bytes and the second is DeviceRGB

### Requirement: Transparency is kept as a soft mask where allowed

A composite with transparent pixels SHALL be written with a soft mask at PDF
1.4 and later unless the standard forbids transparency (PDF/X-1a, PDF/X-3,
PDF/A-1b), in which case and at PDF 1.3 the composite SHALL be flattened onto
white.

#### Scenario: Alpha becomes a soft mask [pdf_alpha_smask]

- **WHEN** a document with a transparent pixel is written at Acrobat 6
- **THEN** the image carries an `SMask` whose sample at that pixel is 0

#### Scenario: Acrobat 4 flattens onto white [pdf_alpha_flatten]

- **WHEN** the same document is written at Acrobat 4 (PDF 1.3)
- **THEN** the image has no soft mask and that pixel is white

### Requirement: Compression and image quality

Compression SHALL be None, ZIP (Flate), JPEG, or JPEG 2000 with an Image
Quality of Minimum, Low, Medium, High, or Maximum. JPEG SHALL be encoded at the
Qt boundary. JPEG 2000 SHALL be selectable only when the compatibility level is
Acrobat 6 (PDF 1.5) or later, the written image is 8-bit continuous tone, and
the standard is not PDF/A-1b; otherwise the setting SHALL fall back to ZIP
(Flate) and the dialog SHALL report JPEG 2000 unavailable. JPEG 2000 SHALL be
written as a JPEG 2000 codestream carried by `JPXDecode`, with the Tile Size
setting controlling its tiles. A soft mask SHALL always be lossless.

#### Scenario: ZIP is lossless [pdf_zip]

- **WHEN** a document is written with ZIP compression
- **THEN** the image stream uses `FlateDecode` and decodes to the composite exactly

#### Scenario: JPEG uses DCT at the chosen quality [pdf_jpeg]

- **WHEN** a document is written with JPEG compression at Maximum and at Low
- **THEN** both images use `DCTDecode`, both render close to the composite, and the Low file is smaller

#### Scenario: No compression writes raw samples [pdf_no_compression]

- **WHEN** a document is written with compression None
- **THEN** the image stream has no filter and its length is width × height × components

#### Scenario: JPEG 2000 writes a codestream [pdf_jpeg2000]

- **WHEN** an 8-bit document is written at Acrobat 6 with JPEG 2000 at Maximum quality
- **THEN** the image stream uses `JPXDecode`, a PDF image lister reports the JPX filter, and a rendered page is close to the composite

#### Scenario: JPEG 2000 quality changes size [pdf_jpeg2000_quality]

- **WHEN** the same document is written with JPEG 2000 at Low and at Maximum
- **THEN** both render close to the composite and the Low file is smaller

#### Scenario: JPEG 2000 is gated by level, depth, and standard [pdf_jpeg2000_gated]

- **WHEN** JPEG 2000 is selected at Acrobat 5, or with Convert 16 Bit/Channel Image To 8 Bit/Channel off, or under PDF/A-1b:2005
- **THEN** the image stream uses `FlateDecode`

#### Scenario: JPEG2000 is unavailable [pdf_jpeg2000_disabled]

- **WHEN** the compatibility level is Acrobat 5 (PDF 1.4), or a 16-bit document is shown with Convert 16 Bit/Channel Image To 8 Bit/Channel off, or the standard is PDF/A-1b:2005, and the Compression page is shown
- **THEN** JPEG 2000 is listed but cannot be selected

### Requirement: Downsampling

Downsampling SHALL be Do Not Downsample, Average, Subsampling, or Bicubic, to a
target resolution, applied only when the document resolution exceeds the
"for images above" threshold. It SHALL change the image's pixel size and never
the page size.

#### Scenario: Above the threshold the image is downsampled [pdf_downsample]

- **WHEN** a 300 ppi document is written with Bicubic to 150 ppi for images above 225 ppi
- **THEN** the image is half the document's pixel size and the page size is unchanged

#### Scenario: Below the threshold nothing changes [pdf_downsample_threshold]

- **WHEN** a 200 ppi document is written with the same settings
- **THEN** the image keeps the document's pixel size

#### Scenario: Each method resamples [pdf_downsample_methods]

- **WHEN** a two-tone checker is downsampled by 2 with Average, Subsampling, and Bicubic
- **THEN** Average yields the mean, Subsampling a source sample, and Bicubic a weighted value

### Requirement: 16-bit output

With Convert 16 Bit/Channel Image To 8 Bit/Channel off, a 16-bit Gray or RGB
document SHALL be written with 16 bits per component and ZIP compression only.
The option SHALL be forced on below PDF 1.5.

#### Scenario: 16-bit is kept [pdf_16bit]

- **WHEN** an unedited 16-bit RGB document is written at Acrobat 6 with the conversion off
- **THEN** the image has 16 bits per component and its samples are the source samples

#### Scenario: Older levels force 8-bit [pdf_16bit_forced]

- **WHEN** the same document is written at Acrobat 5
- **THEN** the image has 8 bits per component and the option reports locked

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

### Requirement: Notes, thumbnails, metadata, and Fast Web View

The Notes option SHALL write each note as a PDF text annotation at its
position. Embed Page Thumbnails SHALL attach an RGB thumbnail at most 106 px on
its long side. Optimize For Fast Web View SHALL write a linearized file. The
document information SHALL carry the producer, creation and modification
dates, and the file name as title. View PDF After Saving SHALL open the saved
file with the system viewer.

#### Scenario: Notes become text annotations [pdf_notes]

- **WHEN** a document with a note "check the sky" is written with Notes on, and again with Notes off
- **THEN** the first page has a `/Text` annotation with that contents and the second has none

#### Scenario: A thumbnail is embedded [pdf_thumbnail]

- **WHEN** a 400 × 200 document is written with Embed Page Thumbnails
- **THEN** the page has a `/Thumb` image of 106 × 53

#### Scenario: Fast Web View linearizes [pdf_linearized]

- **WHEN** a document is written with Optimize For Fast Web View, with and without security
- **THEN** a linearization checker reports the file correctly linearized

#### Scenario: View After Saving opens the file [pdf_view_after]

- **WHEN** a PDF is saved with View PDF After Saving on
- **THEN** the system viewer is asked to open the saved file

### Requirement: Output colour conversion

Color Conversion SHALL be No Conversion or Convert To Destination. Converting
SHALL transform the composite from the document profile to the destination
(sRGB, Adobe RGB, ProPhoto RGB, Gray Gamma 2.2, Photocraft Coated CMYK, or the
document profile). The Profile Inclusion Policy (Include Destination Profile,
Don't Include Profiles) SHALL decide the tagging of a converted image.

#### Scenario: Convert to CMYK [pdf_convert_cmyk]

- **WHEN** an RGB document is written with Convert To Destination to Photocraft Coated CMYK and Include Destination Profile
- **THEN** the image is ICCBased with four components, the profile bytes are the bundled CMYK profile, and it renders close to the composite

#### Scenario: Don't Include Profiles writes device colour [pdf_profile_inclusion]

- **WHEN** the same conversion uses Don't Include Profiles
- **THEN** the image is DeviceCMYK

### Requirement: PDF/X and PDF/A standards

The Standard SHALL be None, PDF/X-1a:2001, PDF/X-3:2002, PDF/X-4:2008, or
PDF/A-1b:2005. Choosing one SHALL force its compatibility level and lock the
settings it fixes. Every PDF/X file SHALL carry a `GTS_PDFX` output intent with
the Output Intent Profile and its Output Condition, Output Condition Identifier,
and Registry Name, `GTS_PDFXVersion`, `/Trapped /False`, a title, and a TrimBox.
PDF/X-1a SHALL convert to CMYK device colour. PDF/X-4 and PDF/A-1b SHALL carry
XMP identifying the standard. PDF/A-1b SHALL carry a `GTS_PDFA1` output intent.
No standard SHALL be combined with security or, except PDF/X-4, transparency.

#### Scenario: PDF/X-1a converts to CMYK [pdf_x1a]

- **WHEN** an RGB document is written as PDF/X-1a:2001
- **THEN** the file is PDF 1.3, the image is DeviceCMYK, the output intent is GTS_PDFX with the CMYK profile, and the info has `GTS_PDFXVersion (PDF/X-1:2001)`, `/Trapped /False`, and a title

#### Scenario: PDF/X-3 keeps colour-managed RGB [pdf_x3]

- **WHEN** an RGB document is written as PDF/X-3:2002
- **THEN** the file is PDF 1.3, the image is ICCBased RGB, and the info has `GTS_PDFXVersion (PDF/X-3:2002)`

#### Scenario: PDF/X-4 carries XMP and keeps transparency [pdf_x4]

- **WHEN** a document with transparency is written as PDF/X-4:2008
- **THEN** the file is PDF 1.6, the image keeps its soft mask, and the XMP has `pdfxid:GTS_PDFXVersion` `PDF/X-4`

#### Scenario: PDF/A-1b carries its identification [pdf_a1b]

- **WHEN** a document is written as PDF/A-1b:2005
- **THEN** the file is PDF 1.4, has no soft mask and no encryption, its XMP has `pdfaid:part 1` and `pdfaid:conformance B`, and its output intent is GTS_PDFA1

#### Scenario: A standard locks its settings [pdf_standard_locks]

- **WHEN** PDF/X-1a:2001 is selected in the dialog
- **THEN** Compatibility shows Acrobat 4 (PDF 1.3) and is disabled, and the Security page controls are disabled

### Requirement: Security

The Security page SHALL offer a document open password, a permissions password
with Printing Allowed (None, Low Resolution (150 dpi), High Resolution), Changes
Allowed (None; Inserting, deleting, and rotating pages; Filling in form fields
and signing; Commenting, filling in form fields, and signing; Any except
extracting pages), Enable copying of text, images, and other content, Enable
text access for screen reader devices, and Enable plaintext metadata. The
encryption level SHALL follow Compatibility: RC4 40-bit (Acrobat 4), RC4 128-bit
(Acrobat 5 and 6), AES 128-bit (Acrobat 7), AES 256-bit (Acrobat X). Presets
SHALL NOT store passwords.

#### Scenario: An open password encrypts the file [pdf_open_password]

- **WHEN** a document is written at each compatibility level with open password `kooka`
- **THEN** a PDF reader refuses it without a password, opens it with `kooka`, and reports the level's encryption

#### Scenario: Permissions restrict printing and copying [pdf_permissions]

- **WHEN** a document is written with a permissions password, Printing Allowed None, and copying off
- **THEN** a PDF reader opens it without a password and reports printing and copying not allowed

#### Scenario: Presets drop passwords [pdf_security_not_in_presets]

- **WHEN** options with passwords are saved as a preset
- **THEN** the preset file contains no password or permission keys

### Requirement: Adobe PDF presets

The dialog SHALL offer the built-in presets `[Photoshop Default]`,
`[High Quality Print]`, `[Press Quality]`, `[Smallest File Size]`,
`[PDF/X-1a:2001]`, `[PDF/X-3:2002]`, `[PDF/X-4:2008]`, `[PDF/A-1b:2005]`,
`[Standard]`, `[Rich Content PDF]`, `[Illustrator Default]`, and
`[Oversized Pages]` (values inferred), plus the user's presets. Changing a
setting SHALL mark the preset modified. Save Preset SHALL write a `.joboptions`
file. `Edit > Adobe PDF Presets…` SHALL list every preset and New, Edit,
Delete, Load, and Save As user presets; built-in presets SHALL be read-only.
Loading SHALL accept Acrobat `.joboptions` files and ignore unknown keys.

#### Scenario: Built-in presets are offered [pdf_builtin_presets]

- **WHEN** the preset list is shown
- **THEN** it begins with the twelve built-in presets in brackets, and choosing `[Smallest File Size]` sets JPEG Low and Bicubic 100 ppi

#### Scenario: Editing marks the preset modified [pdf_preset_modified]

- **WHEN** a setting is changed after choosing a preset
- **THEN** the preset name gains ` (Modified)`

#### Scenario: Save Preset writes joboptions [pdf_save_preset]

- **WHEN** Save Preset is used with the name `Web proof`
- **THEN** `Web proof.joboptions` is written to the presets folder and listed

#### Scenario: joboptions round-trips [pdf_joboptions_roundtrip]

- **WHEN** options are written as joboptions and parsed back
- **THEN** every preset setting is equal

#### Scenario: Acrobat joboptions load [pdf_joboptions_acrobat]

- **WHEN** a joboptions file with comments, nested dictionaries, a `/Description << /ENU <FEFF…> >>`, and unknown keys is loaded
- **THEN** the known settings and the description are read and the unknown keys are ignored

#### Scenario: The preset manager edits user presets [pdf_presets_manager]

- **WHEN** a user preset is created, edited, and deleted in `Edit > Adobe PDF Presets…`
- **THEN** its file is written, rewritten, and removed, and built-in presets cannot be edited or deleted

### Requirement: The Save Adobe PDF dialog

The dialog SHALL show the Save options, Adobe PDF Preset, Standard, and
Compatibility controls and a page list General, Compression, Output, Security,
Summary. General SHALL hold the Save options Layers, Notes, Alpha Channels,
Spot Colors, ICC Profile, and Use Proof Setup, plus Description, Preserve
Photoshop Editing Capabilities, Embed Page Thumbnails, Optimize For Fast Web
View, and View PDF After Saving. Compression SHALL hold the downsampling method,
resolution, threshold, compression, image quality, tile size, and Convert 16
Bit/Channel Image To 8 Bit/Channel. Output SHALL hold Color Conversion,
Destination, Profile Inclusion Policy, and the PDF/X output intent fields.
Summary SHALL list the effective settings and any warnings. Settings that the
level, standard, or the open document's channels force SHALL be disabled.

#### Scenario: The dialog has the five pages [pdf_dialog_pages]

- **WHEN** the Save Adobe PDF dialog opens
- **THEN** its page list is General, Compression, Output, Security, Summary, and each page shows its controls

#### Scenario: Save options follow the document [pdf_save_options]

- **WHEN** the dialog opens on a document that has a spot channel, and on one that has none, and opens with a stored proof setup active
- **THEN** Spot Colors is enabled on the first and disabled on the second, and Use Proof Setup names the active proof setup

#### Scenario: Compatibility gates controls [pdf_compat_gates]

- **WHEN** Compatibility is set to Acrobat 4 (PDF 1.3)
- **THEN** Convert 16 Bit/Channel Image To 8 Bit/Channel is checked and disabled and the Security page names RC4 40-bit encryption

#### Scenario: Summary lists the settings [pdf_summary]

- **WHEN** the Summary page is shown for `[PDF/X-1a:2001]`
- **THEN** it lists the standard, compatibility, compression, and colour conversion, and warns that transparency is flattened

### Requirement: Use Proof Setup for the page colour

The General page SHALL offer Use Proof Setup, labelled with the active proof
setup's name. When it is selected and Color Conversion is No Conversion, the
page image and live text SHALL be converted from the document profile to the
proof setup's device profile using the proof setup's rendering intent and
black-point compensation, and SHALL be tagged with that profile's ICC bytes
regardless of the Profile Inclusion Policy. The proof conversion SHALL write
8-bit samples and SHALL force Convert 16 Bit/Channel Image To 8 Bit/Channel on,
overriding a 16-bit document. When Color Conversion is Convert To Destination,
the Output page SHALL take precedence: the proof conversion SHALL NOT apply, the
control SHALL be disabled, and the Summary SHALL name the override.

#### Scenario: Use Proof Setup converts to the proof device [pdf_use_proof_setup]

- **WHEN** an sRGB document is written with Use Proof Setup on (Working CMYK), No Conversion, and Include Destination Profile
- **THEN** the image is ICCBased with four components and the bundled CMYK profile and renders close to the composite

#### Scenario: Output conversion overrides the proof option [pdf_use_proof_override]

- **WHEN** Convert To Destination to sRGB is selected while Use Proof Setup is on
- **THEN** the image follows the Output page's sRGB conversion and tagging, Use Proof Setup is disabled, and the Summary warns that the Output page overrides it

#### Scenario: Use Proof Setup off keeps the document tag [pdf_use_proof_off]

- **WHEN** Use Proof Setup is off, Color Conversion is No Conversion, and ICC Profile is on
- **THEN** the image is tagged with the document profile as before

#### Scenario: Use Proof Setup forces 8-bit output [pdf_use_proof_16bit]

- **WHEN** a 16-bit document is written with Use Proof Setup on
- **THEN** Convert 16 Bit/Channel Image To 8 Bit/Channel is forced on and the image samples are 8-bit

#### Scenario: Don't Include Profiles still writes the proof profile [pdf_use_proof_no_profile]

- **WHEN** Use Proof Setup is on (Working CMYK) with the Profile Inclusion Policy set to Don't Include Profiles
- **THEN** the image is still tagged with the proof profile's ICC bytes

#### Scenario: Live text follows the proof conversion [pdf_use_proof_live_text]

- **WHEN** a type layer is written as live text with Use Proof Setup on
- **THEN** its fill colour is converted to the proof device like the page image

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
