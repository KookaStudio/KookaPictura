## MODIFIED Requirements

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
