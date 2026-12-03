## ADDED Requirements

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

## MODIFIED Requirements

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
