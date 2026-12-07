# tools/brush-texture-dual-sets Specification

## Purpose
The Brush panel's Texture and Dual Brush option sets and the Noise, Smoothing,
and Protect Texture toggles: how each modulates a stroke. Adobe's per-mode
math is closed; these sets are approximations and claim no Adobe parity.

## Requirements

### Requirement: Texture option set

The Texture set SHALL modulate dab coverage by one of the built-in patterns,
keyed to document pixels and repeating. It SHALL offer Pattern, Invert, Scale
(1–1000 %), Brightness and Contrast (−150…150), Texture Each Tip, Mode
(Multiply, Subtract, Darken, Overlay, Color Dodge, Color Burn, Linear Burn,
Hard Mix, Linear Height, Height), Depth (0–100 %), and, with Texture Each Tip,
Minimum Depth, Depth Jitter, and a Depth Control. Depth SHALL mix the blended
coverage over the plain coverage. Without Texture Each Tip the pattern SHALL
apply once to the stroke's accumulated coverage at the fixed Depth; with it,
each dab SHALL take its own depth between Minimum Depth and Depth.

#### Scenario: Full depth leaves low points unpainted

- **WHEN** a hard stroke is painted with Texture on, Multiply, Depth 100 %, over a pattern whose low points are 0
- **THEN** pixels over the low points receive no paint and pixels over the peaks are fully painted

#### Scenario: Zero depth is the untextured stroke

- **WHEN** the same stroke is painted with Depth 0 %
- **THEN** its pixels equal the stroke without Texture

#### Scenario: Each Tip varies the depth per dab

- **WHEN** Texture Each Tip is on with Depth Jitter 100 %
- **THEN** some dabs reach the pattern's low points, which a fixed 100 % depth leaves bare

#### Scenario: Pattern controls reshape the heights

- **WHEN** Invert, Scale 200 %, Brightness 150, or Contrast −100 is set
- **THEN** the heights invert, double in size, rise, or flatten to mid-grey respectively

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

### Requirement: Noise and Smoothing

Noise SHALL add a fixed per-pixel variation to partially covered pixels and
SHALL leave empty and fully covered pixels unchanged. Smoothing SHALL curve the
path between samples so corners round, SHALL keep collinear samples straight,
and SHALL not delay painting behind the latest sample. A stroke with Noise or
Smoothing SHALL take the exact CPU stroke.

#### Scenario: Noise roughens only the soft edge

- **WHEN** a soft stroke is painted with and without Noise
- **THEN** the strokes differ, and every pixel that is empty or full without Noise is the same with it

#### Scenario: Smoothing rounds a corner

- **WHEN** a three-sample right-angle stroke is painted with Smoothing
- **THEN** the stroke bows past the corner, while a three-sample straight line stays straight

### Requirement: Texture and Dual Brush with presets

Choosing a built-in brush preset SHALL turn Texture and Dual Brush off and
restore Texture's defaults unless the set's padlock is on. Protect Texture
SHALL keep the current Pattern and Scale through that reset. Every Texture,
Dual Brush, Noise, Smoothing, and Protect Texture value SHALL persist in the
tool-options JSON.

#### Scenario: Locked Texture and Dual Brush survive a preset

- **WHEN** Texture and Dual Brush are locked and a preset is chosen
- **THEN** both stay on with their values

#### Scenario: Unlocked Texture and Dual Brush follow a preset

- **WHEN** neither set is locked and a preset is chosen
- **THEN** both turn off and Texture's pattern, scale, and depth return to defaults

#### Scenario: Protect Texture keeps pattern and scale

- **WHEN** Protect Texture is on, Texture is unlocked, and a preset is chosen
- **THEN** Texture turns off and its depth resets, but its pattern and scale remain

#### Scenario: New sets round trip

- **WHEN** every Texture, Dual Brush, Noise, Smoothing, and Protect Texture value is changed, the session is saved, and a new window starts
- **THEN** every value is restored
