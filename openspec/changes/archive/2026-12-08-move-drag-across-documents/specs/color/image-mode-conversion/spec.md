## ADDED Requirements

### Requirement: Layers copied between documents are converted

A layer, layer group, or selected-pixel layer copied into another document SHALL
be converted to the destination's color mode and bit depth when they differ and
the destination is Grayscale, RGB, CMYK, or Lab. The conversion SHALL apply the
same per-layer conversions as `Image > Mode` on the source, with the
destination's working CMYK profile and conversion options: a 32-bit source
going to a lower depth SHALL be tone-mapped first with Exposure & Gamma at
exposure 0 and gamma 1 (`ponytail:` that conversion merges several copied
layers into one), a Bitmap source SHALL pass through Grayscale, a mode pair
with no direct conversion SHALL pass through RGB, and the remaining depth change
SHALL follow. The source document SHALL NOT change. A Bitmap, Indexed, Duotone,
or Multichannel destination of a different mode SHALL refuse the copy.

#### Scenario: RGB to Grayscale uses the Grayscale conversion [imc_transfer_gray]

- **WHEN** an RGB layer of pure red is copied into a Grayscale document
- **THEN** the copy's gray value equals what `Image > Mode > Grayscale` gives that red

#### Scenario: RGB to CMYK carries a CMYK store [imc_transfer_cmyk]

- **WHEN** an RGB layer is copied into a CMYK document
- **THEN** the copy carries CMYK planes and the document still reports CMYK

#### Scenario: 8-bit to 16-bit widens the copy [imc_transfer_depth]

- **WHEN** an 8-bit RGB layer is copied into a 16-bit RGB document
- **THEN** the copy carries a 16-bit store whose values are the 8-bit values times 257

#### Scenario: 32-bit to 8-bit tone-maps [imc_transfer_hdr]

- **WHEN** two layers of a 32-bit RGB document are copied into an 8-bit RGB document
- **THEN** the destination gains one 8-bit layer holding their merge

#### Scenario: Indexed destination refuses another mode [imc_transfer_refuse]

- **WHEN** an RGB layer is copied into an Indexed Color document
- **THEN** nothing is copied and the destination is unchanged
