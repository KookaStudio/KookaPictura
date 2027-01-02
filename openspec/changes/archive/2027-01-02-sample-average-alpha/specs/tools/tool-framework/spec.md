## MODIFIED Requirements

### Requirement: Eyedropper options-bar controls

The Eyedropper tool's options bar SHALL offer a `Sample Size` (Point Sample
through the N by N average sizes up to 101 by 101), a `Sample` scope (Current
Layer, Current & Below, All Layers, All Layers No Adjustments, Current & Below
No Adjustments), and a `Show Sampling Ring` checkbox. A sample SHALL average the
chosen size and read the chosen scope. The average SHALL weight
color by alpha. When no pixel in the area is visible, nothing SHALL be sampled
and the color SHALL stay as it was.

#### Scenario: Sample size and scope are honored [ltf_eyedropper_sample]

- **WHEN** a sample size and scope are chosen and a pixel is sampled
- **THEN** the foreground is the average of that size read from that scope

#### Scenario: Sampling ring toggles [ltf_eyedropper_ring]

- **WHEN** `Show Sampling Ring` is checked and the eyedropper hovers the canvas
- **THEN** a sampling ring is drawn around the pointer

#### Scenario: Transparent pixels do not darken the sample [ltf_eyedropper_alpha]

- **WHEN** the Eyedropper samples an averaged area holding visible and fully transparent pixels
- **THEN** the foreground is the mean of the colors weighted by their alpha, and the fully transparent pixels do not change it

#### Scenario: A clear area samples nothing [ltf_eyedropper_clear]

- **WHEN** the Eyedropper samples an area whose pixels are all fully transparent, at Point Sample or an average size
- **THEN** the foreground keeps its color, whatever color the pixels still hold
