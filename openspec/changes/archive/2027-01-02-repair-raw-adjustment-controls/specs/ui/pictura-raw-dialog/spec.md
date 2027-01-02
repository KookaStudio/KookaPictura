## ADDED Requirements

### Requirement: Image-dependent Auto tone

Basic Auto SHALL derive tone corrections from the opening image, retain unrelated settings and remain distinct from Default.

#### Scenario: Auto uses the image [raw_auto_tone]
- **WHEN** Auto is applied twice on dark and bright fixtures with custom white balance
- **THEN** the tone corrections differ between fixtures, repeat consistently and preserve white balance and other panels

### Requirement: Reversible panel comparison

The dialog SHALL allow switching one adjustment panel between its default and edited state without resetting other panels.

#### Scenario: Compare one panel [raw_panel_compare]
- **WHEN** the user compares a panel, edits another panel and toggles the first panel back
- **THEN** the original values and absent keys return on the first panel while the other edits remain

#### Scenario: Replace settings while comparing [raw_panel_compare_replace]
- **WHEN** a complete settings replacement or a fresh edit supersedes a compared panel
- **THEN** toggling does not restore stale settings

### Requirement: Dependent adjustment fields

Detail and Effects SHALL show effective defaults and make secondary adjustments available only when their parent strengths and style allow them.

#### Scenario: Activate detail and vignette refinements [raw_dependent_controls]
- **WHEN** settings load or the user changes sharpening, noise, grain, vignette strength or style
- **THEN** secondary controls reflect active strengths and vignette Highlights is available only for a negative amount in either priority style

### Requirement: Adjustment feedback

The dialog SHALL show a live parametric response, expose the applicable HSL or grayscale mix, and temporarily emphasize split toning during Alt gestures.

#### Scenario: Plot the current curve [raw_parametric_plot]
- **WHEN** a tonal adjustment or split changes, or a curve is restored
- **THEN** the response line follows the current parameters and returns to a diagonal at neutral

#### Scenario: Switch color treatment [raw_active_mix]
- **WHEN** grayscale is selected and then cleared or restored from settings
- **THEN** only the active set of mix controls is visible and both sets retain their stored edits

#### Scenario: Inspect split hues [raw_toning_alt]
- **WHEN** Alt is held while adjusting a split hue or balance
- **THEN** the preview temporarily uses full saturation for the relevant tones, keeps stored saturation unchanged and restores the ordinary preview when the gesture ends

### Requirement: Editable defringe intervals

Each Lens hue interval SHALL keep existing values when loaded and maintain a minimum separation of ten units on user edits. Dragging its interior SHALL translate the interval within the available range.

#### Scenario: Edit narrow legacy intervals [raw_defringe_gap]
- **WHEN** a user opens an existing narrow interval and edits either endpoint by typing, keyboard or dragging
- **THEN** opening alone leaves settings unchanged and the edited interval spans at least ten units within 0–100

#### Scenario: Translate a color interval [raw_defringe_translate]
- **WHEN** a user drags the interior of a valid Purple or Green interval past either bound
- **THEN** the interval stops at the bound, preserves its width and updates both fields and stored endpoints

### Requirement: Source-aware global adjustments

The Basic panel SHALL distinguish raw lighting presets from relative rendered-file controls, expose treatment, Texture, Dehaze and reusable Pictura profiles, and allow browsing and favoriting looks.

#### Scenario: White balance and treatment [raw_wb_modes]
- **WHEN** a user chooses lighting, Auto or As Shot on a native photo or adjusts a rendered photo
- **THEN** the lighting choices reflect the source and the visible temperature and tint follow the chosen correction

#### Scenario: Reusable profiles [raw_profile_browser]
- **WHEN** the user imports a compatible look and changes its amount
- **THEN** the coefficients and strength survive reload and an invalid profile leaves edits intact

### Requirement: Corrective lens and perspective controls

Lens and Transform SHALL accept compatible local corrections and derive perspective adjustments from the current source or guides. Calibration SHALL identify the active process generation.

#### Scenario: Optical controls [raw_lens_profile]
- **WHEN** a user selects a lens correction profile and samples a colored fringe
- **THEN** correction strengths and the selected hue interval reflect the user's choices

#### Scenario: Upright and process selection [raw_guided_process]
- **WHEN** a user analyzes tilted edges or draws perspective guides and selects a process version
- **THEN** corrections follow the supplied geometry and the process choice survives reload
