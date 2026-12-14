## REMOVED Requirements

### Requirement: AVIF save

**Reason**: The save behavior now has a true lossless path, and the scenario
that described near lossless is replaced by an exact lossless round trip. The
requirement is restated under a name that covers both lossy and lossless
output.

**Migration**: No caller change is required. The options JSON key stays
`lossless`, and a remembered `true` value now selects exact lossless output
instead of near lossless. Lossy output is unchanged.

## ADDED Requirements

### Requirement: AVIF save behavior

Save As, Save a Copy and plain Save SHALL write AVIF for the AVIF format or a
`.avif` destination.

Depth and mode:

- An 8-bit Gray or RGB document SHALL be written at 8 bits.
- A 16-bit Gray or RGB document SHALL be written at 10 bits from its native
  samples.
- Other depths and modes SHALL write the 8-bit RGB composite.
- Grayscale documents SHALL be written as monochrome AVIF.
- Transparency SHALL be written as a straight-alpha auxiliary image.

Options and output:

- Quality, speed and chroma (4:4:4 or 4:2:0) SHALL take effect.
- Lossless SHALL write 4:4:4 identity-matrix (or monochrome) AV1 at quantizer
  index 0 on the WHT lossless path, so that every colour and alpha sample
  survives a round trip exactly at the written depth: 8-bit samples equal the
  source, and 16-bit samples equal the source rounded to the 10-bit grid and
  scaled back to 16 bits.
- The existing Embed Color Profile choice SHALL embed the working profile.
- The document's EXIF and XMP SHALL be written.
- Output SHALL be deterministic for the same document and options.
- A failed encode or write SHALL leave an existing destination unchanged.

#### Scenario: Lossless round trip [avif-save-lossless]
- **WHEN** 8-bit RGBA, 8-bit Gray and 16-bit RGB documents are saved lossless and reopened
- **THEN** every 8-bit colour and alpha sample equals the source, and every 16-bit sample equals the source rounded to 10 bits and scaled back to 16 bits

#### Scenario: Lossy options take effect [avif-save-lossy]
- **WHEN** a document is saved at different quality values and at 4:2:0 and 4:4:4
- **THEN** lower quality gives a smaller file, the chroma choice is recorded in the file, and the reopened image stays within the quality's error bound

#### Scenario: Independent decoder reads the output [avif-save-interop]
- **WHEN** 8-bit and 10-bit RGB, RGBA and Gray AVIF files written by the application are read by an independent AVIF decoder
- **THEN** it reports the same dimensions, mode and alpha, lossless output matches the source exactly, and lossy output is within the codec tolerance

#### Scenario: Profile and metadata are embedded [avif-save-metadata]
- **WHEN** a document with a working profile, EXIF and XMP is saved with Embed Color Profile on, and again with it off
- **THEN** the first file carries the profile, EXIF and XMP, and the second carries no profile

#### Scenario: Output is deterministic [avif-save-deterministic]
- **WHEN** the same document is saved twice with the same options
- **THEN** the two files are byte-identical

#### Scenario: A failed save preserves the destination [avif-save-failure]
- **WHEN** encoding or the final write guard fails over an existing destination
- **THEN** the destination's bytes are unchanged

## MODIFIED Requirements

### Requirement: AVIF in the file workflows

The application SHALL integrate AVIF into the file workflows:

- **Open.** The Open dialog SHALL list an `AVIF (*.AVIF)` filter and include
  `*.AVIF` in All Formats and Images.
- **Open As.** Open As SHALL offer AVIF.
- **Place.** Place SHALL import AVIF pixels converted for placement.
- **Save As.** Save As SHALL list AVIF. Choosing it SHALL open a window-modal
  AVIF Options dialog with:
  - a Quality slider and value (0–100, default 80);
  - a Speed slider (0 slowest to 10 fastest, default 6);
  - a Lossless check box (default off) that disables Quality and Chroma
    while checked;
  - a Chroma choice of 4:4:4 or 4:2:0 (default 4:4:4).
- **Remembered settings.** The dialog SHALL remember its last accepted
  settings, and plain Save of an AVIF document SHALL reuse them.
- **Cancel.** Cancelling the dialog SHALL write nothing and leave the document
  unchanged.

#### Scenario: AVIF opens, places and opens as [avif-workflow-import]
- **WHEN** an AVIF is opened from the Open dialog, opened with Open As AVIF, and placed into a document
- **THEN** each workflow shows the AVIF's pixels without a Qt AVIF plugin

#### Scenario: The options dialog drives the save [avif-options-dialog]
- **WHEN** AVIF is chosen in Save As and the dialog's controls are changed and accepted
- **THEN** the file is written with those settings, Lossless disables Quality and Chroma, and the settings are offered again on the next AVIF save

#### Scenario: Cancel writes nothing [avif-options-cancel]
- **WHEN** the AVIF Options dialog is cancelled
- **THEN** no file is written and the document's path, modified state and history are unchanged

#### Scenario: Plain Save reuses AVIF [avif-plain-save]
- **WHEN** an opened AVIF document is edited and saved with File > Save
- **THEN** it is written back as AVIF with the remembered settings

#### Scenario: Other applications display the output [avif-external-interop]
- **WHEN** representative 8-bit, 10-bit and transparent AVIF files saved by the application are opened in a web browser and a desktop image viewer
- **THEN** they display their source dimensions, colours and transparency
