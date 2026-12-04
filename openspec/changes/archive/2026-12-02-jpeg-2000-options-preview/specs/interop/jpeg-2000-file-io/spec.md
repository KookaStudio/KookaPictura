# Spec Delta

## ADDED Requirements

### Requirement: JPEG 2000 save options preview

After the destination picker, the application SHALL offer a resizable window-modal JPEG 2000 options dialog covering the owner application's available window area for JP2 and J2K Save As and Save a Copy. The dialog SHALL show a bounded non-destructive preview, zoom and panning controls, and the supported settings without inventing encoder features. JP2 SHALL offer its existing profile embedding choice in the dialog using the existing default. J2K SHALL show applicable palette, profile and transparency loss inside the options dialog before writing. The JP2 preview SHALL show transparency against a checkerboard; the J2K preview SHALL show the white matte. Reduced previews SHALL be identified when zoomed beyond their source detail. Cancellation SHALL leave document and destination unchanged, and the selected format SHALL continue to take precedence over a conflicting suffix.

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

## MODIFIED Requirements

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
