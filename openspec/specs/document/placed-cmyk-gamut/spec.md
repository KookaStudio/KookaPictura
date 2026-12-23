# document/placed-cmyk-gamut Specification

## Purpose
Gives a raster placed into a CMYK document the colour its CMYK numbers decode to through the document's profile, so the placement shows one colour before and after a save.

## Requirements

### Requirement: Place into a CMYK document shows the profile-mapped colour

When File > Place embeds a decoded raster into a document whose source mode is
CMYK, the embedded pixels SHALL be the RGB each colour encodes to and decodes
from through the document's embedded CMYK profile, the rule Image > Mode >
CMYK Color applies to existing layers; without an embedded CMYK profile the
conversion's naive GCR rule SHALL apply. Alpha SHALL be unchanged. A document
in any other source mode SHALL place the pixels unchanged.

#### Scenario: Placed pure red is gamut-mapped before saving [pcg_cmyk_mapped]

- **WHEN** an opaque pure-red raster is placed into a document converted to CMYK with the coated working CMYK profile
- **THEN** the composite shows the colour pure red decodes to through that profile, not `(255, 0, 0)`, and alpha stays 255

#### Scenario: Other modes place unchanged [pcg_other_modes]

- **WHEN** an opaque pure-red raster is placed into an RGB or a Lab document
- **THEN** the placed pixels are unchanged

### Requirement: A CMYK placement shows one colour across a save

A CMYK document with a placed raster SHALL show exactly the same colour before
saving and after it is saved and reopened: the save SHALL emit, for each pixel
whose working colour is a placed colour, the CMYK numbers the placement mapped
it from, and for each pixel whose retained CMYK still decodes to its working
colour, that retained CMYK. A further save and reopen SHALL NOT change the
colour.

#### Scenario: The placed colour survives a save and reopen [pcg_cmyk_reopen]

- **WHEN** a document with placed opaque pure red in CMYK is saved as PSD and reopened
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
