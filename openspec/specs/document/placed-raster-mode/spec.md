# document/placed-raster-mode Specification

## Purpose
Gives a raster built from packed RGBA pixels (Place, Merge Visible, Stamp, PDF import, Load Files into Stack, and Paste) the colour planes of the document's mode, and saves it in that mode.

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

### Requirement: Pasted pixels follow the document mode

A paste (Paste, Paste Into, Paste Outside, or an image pasted from another
application) SHALL build its layer with the planes a placed raster gets in the
document's working mode. In a Grayscale document the layer SHALL carry one
gray plane `0` holding the Rec. 601 luma of each pasted pixel and the alpha
plane `-1`; in every other working mode it SHALL carry the RGB planes `0`,
`1`, `2` and the alpha plane `-1`. Paste Into and Paste Outside SHALL keep
their selection mask.

#### Scenario: A colour paste into a Grayscale document renders luminance [ppm_gray_luma]

- **WHEN** an opaque pure-red clip is pasted into a Grayscale document
- **THEN** the new layer carries only planes `0` and `-1`, plane `0` reads 76, and the document composite shows gray 76

#### Scenario: Copy and paste inside a Grayscale document keeps its values [ppm_gray_roundtrip]

- **WHEN** a Grayscale layer is copied and pasted into the same document
- **THEN** the pasted layer carries planes `0` and `-1`, and its gray plane equals the source's

#### Scenario: Paste Into a Grayscale document keeps the selection mask [ppm_gray_into]

- **WHEN** a pure-red clip is pasted with Paste Into over a selection in a Grayscale document
- **THEN** the layer carries planes `0` and `-1` with plane `0` reading 76, and its mask is the selection

#### Scenario: A paste into an RGB document keeps the RGB planes [ppm_rgb_unchanged]

- **WHEN** a clip of `[10, 20, 30, 40]` pixels is pasted into an RGB document
- **THEN** the layer carries planes `0`, `1`, `2`, `-1` reading 10, 20, 30, and 40
