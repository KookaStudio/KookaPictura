# Spec Delta

## MODIFIED Requirements

### Requirement: Panel menu preserved

The Adjustments panel menu SHALL keep its existing rows (the sixteen adjustment
kinds in CS6 order, then Light, Clarity and Dehaze, Add Mask by Default, Clip to Layer) and SHALL remain a
working alternative create path. The menu rows use the existing hyphenated row
texts (`Brightness-Contrast`, `Hue-Saturation`); the grid labels are the CS6
display names and need not match the row texts verbatim. **Add Mask by Default
SHALL be an enabled checkable preference** whose state reflects the session and
whose toggle governs whether a newly created adjustment layer receives a mask.
`Clip to Layer` SHALL remain a checkable row.

#### Scenario: Panel menu still lists the adjustment kinds

- **WHEN** the Adjustments panel menu is opened
- **THEN** it lists Brightness-Contrast, Levels, Curves, Exposure, Vibrance, Hue-Saturation, Color Balance, Black & White, Photo Filter, Channel Mixer, Color Lookup, Invert, Posterize, Threshold, Gradient Map, Selective Color, Light, Clarity and Dehaze, Add Mask by Default, and Clip to Layer, in that order

#### Scenario: Add Mask by Default is a working toggle [adj_add_mask_default_toggle]

- **WHEN** the user toggles Add Mask by Default in the Adjustments panel menu
- **THEN** the row's check state follows the preference and the next created adjustment layer honors it

### Requirement: Narrow panel layout

When the panel is too narrow to fit all entries on one row, the grid SHALL wrap to additional rows or scroll so every entry remains reachable; no entry SHALL be hidden.

#### Scenario: Narrow panel wraps the grid

- **WHEN** the panel width is reduced below the width of one full row
- **THEN** entries flow onto additional rows and all twenty-one entries remain visible and clickable

### Requirement: Adjustments panel icon grid with Light

The Adjustments panel SHALL display an always-visible icon grid instead of an empty placeholder. The grid SHALL contain twenty-one entries in a fixed order: the three fill-layer types first (Solid Color, Gradient, Pattern), then the sixteen adjustment types in CS6 order (Brightness/Contrast, Levels, Curves, Exposure, Vibrance, Hue/Saturation, Color Balance, Black & White, Photo Filter, Channel Mixer, Color Lookup, Invert, Posterize, Threshold, Gradient Map, Selective Color), then Light and Clarity and Dehaze. Each entry SHALL show an icon only (no text label) and SHALL carry a tooltip naming the adjustment or fill type.

#### Scenario: Grid shows all twenty entries in order

- **WHEN** the Adjustments panel is displayed with a document open
- **THEN** the grid shows twenty-one entries. The original twenty remain in order, starting with Solid Color, Gradient, Pattern, Brightness/Contrast, Levels, Curves, Exposure, Vibrance, Hue/Saturation, Color Balance, Black & White, Photo Filter, Channel Mixer, Color Lookup, Invert, Posterize, Threshold, Gradient Map, Selective Color and Light. Clarity and Dehaze follows Light as the twenty-first entry. Each entry has an icon and a tooltip naming it

#### Scenario: Grid entries carry tooltips

- **WHEN** the pointer hovers a grid entry
- **THEN** a tooltip names the adjustment or fill type
