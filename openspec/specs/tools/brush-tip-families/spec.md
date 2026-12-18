# tools/brush-tip-families Specification

## Purpose
Create a reusable sampled brush from image pixels and support erodible and pressure-sensitive spray tips in the Brush Tip Shape controls.

## Requirements

### Requirement: Define a sampled brush from a selection

Edit > Define Brush Preset SHALL accept a nonempty selection no larger than 2,500 × 2,500 pixels and let the user name a new sample. The brush SHALL preserve its original dimensions and use inverted grayscale multiplied by source alpha and selection coverage, with feathered edges retained. The active source layer's raster mask SHALL have no effect on the sample. The preset SHALL be added to the existing saved brush library. Cancel or refusal SHALL leave the document and library unchanged.

#### Scenario: A feathered image selection becomes a sampled preset [btf_define]

- **WHEN** a selected region containing dark, light, partly selected and transparent pixels is named as a brush, with a mask on the source layer
- **THEN** the library gains one preset with the correct shape, alpha and coverage, independent of the source mask, and the document is unchanged

#### Scenario: Cancel and an oversized selection add no preset [btf_define_refuse]

- **WHEN** the naming dialog is cancelled or the selection exceeds either dimension limit
- **THEN** the library remains unchanged

#### Scenario: A blank or white selection is refused [btf_define_blank]

- **WHEN** the selected area is transparent or contains only white opaque pixels
- **THEN** defining a brush is refused with a warning that the selection has no dark pixels, and the library remains unchanged

### Requirement: Sampled brushes use their stored coverage

A sampled preset SHALL stamp its stored coverage at the current size. Use Sample Size in the Brush panel and preset picker SHALL restore the sample's longer original dimension. Sampled brushes SHALL have fixed hardness. The preset SHALL retain its coverage when saved and loaded in the native library format.

#### Scenario: The sample size and hardness controls follow the preset [btf_sample_controls]

- **WHEN** a sampled tip is selected, resized, and Use Sample Size is chosen
- **THEN** the brush size returns to the original sample diameter and the hardness controls are disabled while the tip is sampled

#### Scenario: The saved tip stamps the same asymmetric shape [btf_sample_persist]

- **WHEN** an asymmetric authored preset is saved and reopened, then stamped
- **THEN** it paints the stored coverage, including the lighter and empty samples

### Requirement: Erodible tip wear

The Brush Tip Shape controls SHALL offer an Erodible tip with Size, Softness, Shape, Spacing, and Sharpen Tip. A softer tip SHALL wear faster under the same ordered dabs and pressure. Wear SHALL change the footprint, survive successful strokes, and be reflected in the live tip preview. Sharpen Tip SHALL restore the initial footprint. Cancelled or failed strokes SHALL leave the wear level from before the stroke.

#### Scenario: Repeated contact changes the erodible footprint [btf_erodible_raster]

- **WHEN** soft and firm versions of a fresh erodible tip paint the same samples
- **THEN** the soft tip wears faster, and worn marks differ from fresh marks

#### Scenario: Wear is visible across strokes and Sharpen Tip resets it [btf_erodible_ui]

- **WHEN** the user paints with an Erodible tip, observes its preview, then selects Sharpen Tip
- **THEN** the preview reflects the worn tip and returns to the initial shape after sharpening

#### Scenario: Cancelling a stroke restores the tip's opening wear [btf_erodible_cancel]

- **WHEN** an erodible stroke changes its preview while drawing and is cancelled
- **THEN** the preview returns to its opening wear without committing a history entry

### Requirement: Airbrush spray tip

The Brush Tip Shape controls SHALL offer an Airbrush spray tip with Size, Hardness, Distortion, Granularity, Spatter Size, Spatter Amount, and Spacing. Spray SHALL use pressure-sensitive spread and deterministic placement for fixed input. Selecting the spray tip SHALL leave the independent Airbrush build-up option as chosen by the user.

#### Scenario: Spray parameters and pressure change the footprint [btf_spray_raster]

- **WHEN** the same seeded spray dab is stamped at two pressures and with changed spatter controls
- **THEN** higher pressure changes the spread, the spatter controls change coverage, and repeated identical input is bit-identical

#### Scenario: Spray and build-up are independent [btf_spray_ui]

- **WHEN** the user selects the spray tip with Airbrush build-up off and edits its spatter controls
- **THEN** the tip preview follows the controls and build-up remains off until the separate switch is used

### Requirement: Unsupported action replay is explicit

The Actions recorder SHALL refuse a stroke for an erodible or spray tip when the action recording format cannot retain its procedural parameters. The document SHALL still retain its ordinary successful stroke and pixel history.

#### Scenario: Recording never substitutes a round brush [btf_actions]

- **WHEN** Actions recording is enabled and an erodible or spray stroke paints
- **THEN** the recorder reports that the stroke has no replay representation and does not append a round-brush step

### Requirement: Saved sampled presets show their stored thumbnail

A sampled brush preset saved through Define Brush Preset or New Brush SHALL
show a thumbnail derived from its stored coverage in the Brushes library, the
Brush Preset picker grid, and the Brush panel preview. The thumbnail and
coverage SHALL survive saving and reopening the native preset library.

#### Scenario: A saved sampled preset keeps its preview and paints

- **WHEN** a dark asymmetric selection is defined as a brush and the saved preset is chosen in the picker, also after reloading the library
- **THEN** the picker tile and Brush panel preview show the coverage thumbnail and painting stamps the stored asymmetric coverage
