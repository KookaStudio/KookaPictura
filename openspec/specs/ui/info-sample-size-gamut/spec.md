# ui/info-sample-size-gamut Specification

## Purpose
Averages the Info panel color readouts over the Eyedropper Sample Size and marks
CMYK values outside the CMYK working profile.

## Requirements

### Requirement: Info readouts average over the Sample Size

The Info panel's two color readouts and every color sampler SHALL show the
mean of the N×N pixels centred on their position, where N is the
Eyedropper's current Sample Size. The mean SHALL weight color by alpha, as the
Eyedropper does, for 8-bit and 32-bit values, and SHALL read zero in every
channel when no pixel in the area is visible. Pixels outside the canvas SHALL be left out of
the mean, as the Eyedropper leaves them out. Point Sample SHALL read the single
pixel. No sampler SHALL keep a size of its own. Changing the Sample Size SHALL
update the readouts without a pointer move. Before/after values and 32-bit scene
values SHALL be means over the same pixels. The picture as shown SHALL remain
the source, whatever the Eyedropper's Sample setting. While Match Color previews,
samplers inside the previewed area SHALL read the previewed picture, as the
pointer does.

#### Scenario: Pointer averages over the Sample Size [iss_pointer]

- **WHEN** the pointer rests beside the edge between two colors and the Sample Size changes from Point Sample to 3 by 3 Average
- **THEN** the readout changes from the pixel's color to the mean of the nine pixels, equal to the color the Eyedropper picks there from All Layers

#### Scenario: Samplers follow the live Sample Size [iss_samplers]

- **WHEN** two samplers are placed and the Sample Size changes to 5 by 5 Average and back to Point Sample
- **THEN** both samplers show their 5×5 means and then their single pixels again

#### Scenario: Averages clamp at the canvas edge [iss_edge]

- **WHEN** the pointer is on a corner pixel with a Sample Size of 5 by 5 Average or 101 by 101 Average
- **THEN** the readout equals the Eyedropper's color there, the mean of the pixels inside the canvas

#### Scenario: Before and after are both averaged [iss_before_after]

- **WHEN** an adjustment is previewed and the Sample Size is 3 by 3 Average at the edge between two colors
- **THEN** the readout pairs the mean before the adjustment with the mean after it

#### Scenario: A preview section that cuts the sampled area [iss_section]

- **WHEN** an adjustment previews only a section of the picture and the sampled area lies partly outside that section
- **THEN** the after value is the mean with the adjustment applied to the whole sampled area

#### Scenario: Scene values are averaged [iss_scene]

- **WHEN** a 32-bit document is read at 32-Bit with a Sample Size of 3 by 3 Average
- **THEN** the readout is the mean of the scene values, including values above 1

#### Scenario: Samplers follow the Match Color preview [iss_match_color]

- **WHEN** Match Color previews a change and a sampler and the pointer are on the same visible pixel
- **THEN** both show the previewed color, and both show the original color after Cancel

#### Scenario: Transparent pixels do not darken the average [iss_alpha]

- **WHEN** the pointer, a sampler, or a 32-bit readout averages an area holding opaque, partly transparent and fully transparent pixels, in the document or in Match Color's preview
- **THEN** the readout is the mean of the colors weighted by their alpha, and the fully transparent pixels do not change it

#### Scenario: A clear area reads zero [iss_clear]

- **WHEN** every pixel in the sampled area is fully transparent, whatever color the pixels still hold
- **THEN** the readout shows zero in every channel, in CMYK and Total Ink too, and CMYK values carry no `!`

### Requirement: CMYK gamut mark

An Info panel CMYK readout, in a color block or a color sampler, SHALL append
`!` to each of its four values when the color it shows is outside the CMYK
working profile, as decided by the predicate of the Color Picker's gamut alert.
Each side of a before/after pair SHALL be marked by its own color. Readouts in
other modes SHALL NOT carry the mark.

#### Scenario: An unprintable color is marked [iss_gamut]

- **WHEN** the pointer and a sampler read CMYK over a color for which the Color Picker shows its gamut alert
- **THEN** each of the four values in both readouts ends with `!`

#### Scenario: A printable color is not marked [iss_in_gamut]

- **WHEN** the CMYK readout is over a color without a Color Picker gamut alert, or the readout shows another mode
- **THEN** no `!` is shown

#### Scenario: Pairs are marked per side [iss_gamut_pair]

- **WHEN** an adjustment moves a color from outside to inside the CMYK working profile
- **THEN** the value before the adjustment carries `!` and the value after it does not
