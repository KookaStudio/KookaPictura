## ADDED Requirements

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
