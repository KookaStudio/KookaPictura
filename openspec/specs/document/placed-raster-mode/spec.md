# document/placed-raster-mode Specification

## Purpose
Gives a raster built from packed RGBA pixels (Place, Merge Visible, Stamp, PDF import, Load Files into Stack) the colour planes of the document's mode, and saves it in that mode.

## Requirements

### Requirement: Placed raster planes follow the document mode

A raster layer built from packed RGBA pixels for a document (Place, Merge
Visible, Stamp, PDF import, Load Files into Stack) SHALL carry the colour
planes of the document's working mode. In a Grayscale document it SHALL carry
one gray plane `0` holding the Rec. 601 luma of each pixel,
`(299 r + 587 g + 114 b + 500) / 1000`, and the alpha plane `-1`; a neutral
pixel SHALL keep its value. In every other working mode it SHALL carry the RGB
planes `0`, `1`, `2` and the alpha plane `-1` unchanged. The luma rule
approximates CS6, which converts through the working Gray profile.

#### Scenario: A colour image placed into a Grayscale document renders luminance [prm_gray_luma]

- **WHEN** an opaque pure-red raster is placed into a Grayscale document
- **THEN** the layer carries only planes `0` and `-1`, plane `0` reads 76, and the document composite shows gray 76

#### Scenario: A neutral raster keeps its values in Grayscale [prm_gray_neutral]

- **WHEN** a raster of the neutral values 0, 1, 128, and 255 is placed into a Grayscale document
- **THEN** its gray plane reads 0, 1, 128, and 255

#### Scenario: An RGB document keeps the RGB planes [prm_rgb_unchanged]

- **WHEN** a raster of `[10, 20, 30, 40]` pixels is placed into an RGB document
- **THEN** the layer carries planes `0`, `1`, `2`, `-1` reading 10, 20, 30, and 40

#### Scenario: Place into a Grayscale document embeds the luma [prm_gray_smart_object]

- **WHEN** Place authors the embedded smart-object source of an opaque pure-red raster for a Grayscale document
- **THEN** the embedded document is Grayscale and its layer and composite read 76

### Requirement: Placed raster saves in the document mode

A placed raster SHALL save in the document's mode. A Grayscale document SHALL
save its gray plane. A CMYK or Lab document SHALL show the placed colour
unchanged and SHALL encode the layer's working RGB into its CMYK or Lab plates
at save.

#### Scenario: A Grayscale placement saves its luma [prm_gray_save]

- **WHEN** a Grayscale document with a placed pure-red raster is saved and reopened
- **THEN** it reopens Grayscale and the placed layer's gray plane reads 76

#### Scenario: A CMYK placement encodes its colour on save [prm_cmyk_save]

- **WHEN** an opaque pure-red raster is placed into a CMYK document, which is then saved and reopened
- **THEN** the composite shows red before saving, the document reopens as CMYK, and the placed layer's plates decode to red

#### Scenario: A Lab placement encodes its colour on save [prm_lab_save]

- **WHEN** an opaque pure-red raster is placed into a Lab document, which is then saved and reopened
- **THEN** the composite shows red before saving, the document reopens as Lab, and the placed layer's plates decode to red
