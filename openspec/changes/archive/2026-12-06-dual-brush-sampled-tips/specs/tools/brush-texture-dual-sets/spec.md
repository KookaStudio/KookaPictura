## MODIFIED Requirements

### Requirement: Dual Brush option set

The Dual Brush set SHALL stamp a second tip along the stroke at its own Size
(1–5000 px), Spacing (1–1000 % of its size), Scatter (0–1000 %, across the
path unless Both Axes), and Count (1–16), and SHALL combine it with the primary
dab by Mode (Multiply, Darken, Overlay, Color Dodge, Color Burn, Linear Burn,
Hard Mix, Linear Height). Paint SHALL land only where both tips cover. The
secondary tip SHALL be one of the panel's round tips or a sampled tip from the
Brushes preset library; a bristle, erodible, or airbrush tip SHALL NOT be
offered. A sampled secondary tip SHALL be scaled so its longer side spans the
Size. Flip SHALL mirror every secondary stamp left to right; this is an
approximation, since CS6 does not document it. Turning the set on SHALL NOT
change the primary dabs' jitter.

#### Scenario: Dual Brush paints only the intersection

- **WHEN** a hard 20 px stroke is painted with a 6 px secondary tip at 400 % spacing
- **THEN** every painted pixel lies under the plain stroke, pixels under a secondary stamp are painted, and pixels between stamps are not

#### Scenario: The primary jitter is unchanged

- **WHEN** a stroke with Size Jitter is painted with and without Dual Brush
- **THEN** the Dual Brush stroke paints a subset of the plain stroke's pixels

#### Scenario: Secondary stamps follow their own spacing and scatter

- **WHEN** the secondary trail is fed a path with Scatter 200 % and Count 4
- **THEN** stamps sit at the secondary spacing and scatter only across the path

#### Scenario: A sampled secondary tip shapes the stamps

- **WHEN** a hard stroke is painted with a sampled secondary tip that covers only its left half
- **THEN** pixels left of a secondary stamp's centre are painted and pixels right of it are not

#### Scenario: Flip mirrors a sampled secondary tip

- **WHEN** the same stroke is painted with Flip on
- **THEN** pixels right of a secondary stamp's centre are painted and pixels left of it are not

#### Scenario: Flip leaves a round secondary tip unchanged

- **WHEN** a stroke with a round secondary tip is painted with and without Flip
- **THEN** both strokes are identical
