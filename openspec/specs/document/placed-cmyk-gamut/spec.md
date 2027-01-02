# document/placed-cmyk-gamut Specification

## Purpose
Gives a raster placed into a CMYK document the colour its CMYK numbers decode to through the document's profile, so the placement shows one colour before and after a save.

## Requirements

### Requirement: Place into a CMYK document shows the profile-mapped colour

When File > Place embeds a decoded raster or a PSD/PSB into a document whose
source mode is CMYK, the embedded bytes SHALL keep the placed file's colour,
and a CMYK PSD/PSB with a matching CMYK profile (including two untagged
documents) SHALL preserve its undithered application Open colour and record
available merged plates for save. Other placements SHALL show the RGB each colour encodes to and decodes from
through the document's embedded CMYK profile, the rule Image > Mode > CMYK
Color applies to existing layers; without an embedded CMYK profile the
conversion's naive GCR rule SHALL apply. Alpha SHALL be unchanged. A document
in any other source mode SHALL show the placed colour unchanged.

#### Scenario: Placed pure red is gamut-mapped before saving [pcg_cmyk_mapped]

- **WHEN** an opaque pure-red raster is placed into a document converted to CMYK with the coated working CMYK profile
- **THEN** the composite shows the colour pure red decodes to through that profile, not `(255, 0, 0)`, and alpha stays 255

#### Scenario: A placed PSD is gamut-mapped [pcg_psd_mapped]

- **WHEN** an opaque pure-red RGB PSD is placed into a document converted to CMYK with the coated working CMYK profile
- **THEN** the composite shows the same colour as the raster placement, and the embedded payload equals the file's bytes

#### Scenario: Other modes place unchanged [pcg_other_modes]

- **WHEN** an opaque pure-red raster is placed into an RGB or a Lab document
- **THEN** the composite shows `(255, 0, 0)`

#### Scenario: CMYK placement matches opening the same file [pcg_native_match]

- **WHEN** a coated CMYK PSD is placed in a coated document and saved and reopened twice
- **THEN** the placement and both reopened composites match the undithered Open colour and the embedded bytes remain intact

#### Scenario: CMYK placements across profiles [pcg_native_cross]

- **WHEN** an untagged CMYK PSD is placed in a coated document
- **THEN** its decoded colour is mapped through the coated profile and survives reopen

### Requirement: A CMYK placement shows one colour across a save

A CMYK document with a placed raster or PSD/PSB SHALL show exactly the same
colour before saving and after it is saved and reopened: the save SHALL emit,
for each pixel whose working colour is a placed colour, the CMYK numbers the
placement mapped it from, and for each pixel whose retained CMYK still decodes
to its working colour, that retained CMYK. A further save and reopen SHALL NOT
change the colour.

#### Scenario: The placed colour survives a save and reopen [pcg_cmyk_reopen]

- **WHEN** a document with placed opaque pure red in CMYK is saved as PSD and reopened
- **THEN** a fresh composite and the stored composite both equal the colour shown before saving

#### Scenario: A placed PSD survives a save and reopen [pcg_psd_reopen]

- **WHEN** a document with an opaque pure-red PSD placed in CMYK is saved as PSD and reopened
- **THEN** a fresh composite and the stored composite both equal the colour shown before saving

#### Scenario: A second save does not drift [pcg_cmyk_resave]

- **WHEN** that reopened document is saved as PSD and reopened again
- **THEN** the stored composite still equals the colour shown before the first save

#### Scenario: Untouched pixels keep their plates [pcg_cmyk_untouched]

- **WHEN** a CMYK document is saved after a placement covers only part of the canvas
- **THEN** each pixel outside the placement is written with its retained CMYK numbers

#### Scenario: A stale encoding is not emitted [pcg_cmyk_stale]

- **WHEN** a recorded encoding no longer decodes to its colour through the document's current CMYK profile
- **THEN** the writer re-encodes that colour instead of emitting the recorded numbers

### Requirement: An embedded source renders through the CMYK profile

Every render of an embedded smart object's source in a document whose source
mode is CMYK SHALL preserve the undithered application Open colour for a
CMYK source with a matching profile, including a pair of untagged documents.
For other sources the renderer SHALL show each source colour as it encodes to and decodes from
through the document's embedded CMYK profile (the naive GCR rule without one),
whether the smart object was placed, replaced, or present when the document
was converted to CMYK. A change of the document's CMYK profile SHALL re-render
the source through the new profile.

#### Scenario: Converting to CMYK maps an existing smart object [pcg_convert_maps_source]

- **WHEN** an RGB document holding a channel-less pure-red PSD smart object is converted to CMYK with the coated working CMYK profile
- **THEN** the composite shows the coated profile's pure red

#### Scenario: A profile change re-renders the source [pcg_profile_change]

- **WHEN** the CMYK profile of a document that already rendered a placed pure-red PSD is removed
- **THEN** the next composite shows pure red through the naive GCR rule, not the cached profile colour

#### Scenario: CMYK preview agrees with the embedded source [pcg_native_preview]

- **WHEN** the bounded preview and cached renderer read a coated CMYK PSD in a coated document
- **THEN** both show its undithered Open colour

### Requirement: Paste into CMYK shows the destination colour immediately

Paste into a CMYK source document SHALL map external RGB and colours copied from a different colour space through the same undithered CMYK encode and decode as Place, using the document profile or the existing GCR fallback. Paste SHALL retain the encoded plates for saving, preserve coverage-adjusted alpha and selection masks, and leave paste in other modes unchanged.

#### Scenario: An opaque paste survives PSD reopen [paste_cmyk_reopen]

- **WHEN** opaque pure red is pasted into a coated CMYK document and saved as PSD
- **THEN** the first render matches the coated CMYK conversion and both the stored and freshly rendered composites match it on undithered reopen

#### Scenario: Selection paste retains alpha and masks [paste_cmyk_masks]

- **WHEN** partially covered red pixels are pasted into and outside a selection in coated CMYK
- **THEN** the layer contains mapped red, coverage-adjusted alpha and the corresponding selection or inverse mask

#### Scenario: RGB and Lab keep their working colours [paste_cmyk_other]

- **WHEN** red pixels are pasted into RGB and Lab documents
- **THEN** their working RGB remains red and no CMYK encoding is recorded

#### Scenario: CMYK copies keep matching profile colours [paste_cmyk_same]

- **WHEN** a layer or merged image is copied and pasted into CMYK with the same profile, including two untagged documents
- **THEN** paste SHALL preserve the working RGB and carry available colour encodings and retained layer plates for the copied area

#### Scenario: CMYK copies cross profiles [paste_cmyk_cross]

- **WHEN** a clip from untagged CMYK is pasted into a coated CMYK document
- **THEN** paste SHALL map its working RGB through the destination profile and record the destination plates
