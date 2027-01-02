## MODIFIED Requirements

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
