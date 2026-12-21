## ADDED Requirements

### Requirement: Style presets carry Blending Options in the panel

Clicking or dragging a style that carries Blending Options SHALL replace the
target layer's Blending Options as well as its effects. A style without
Blending Options SHALL leave the target's Blending Options unchanged.
`Shift`-clicking or Shift-dropping SHALL merge only the style's effects and
SHALL keep the target's Blending Options. All of these SHALL remain one
"Apply Style" history state when layers change.

#### Scenario: Click applies Blending Options [sty_apply_blending_options]

- **WHEN** a pixel layer has a Stroke and custom blending options and the user clicks a style carrying a Drop Shadow and Multiply/50% with a Blend If range and restricted channel
- **THEN** the layer has the preset's Drop Shadow and Blending Options, and one "Apply Style" history state is added

#### Scenario: Drag applies Blending Options [sty_drag_blending_options]

- **WHEN** the user drops a style carrying Blending Options on a pixel layer's row
- **THEN** the layer takes the style's effects and Blending Options

#### Scenario: Shift-click keeps the target's Blending Options [sty_apply_blending_append]

- **WHEN** a layer at opacity 40% with a Stroke Shift-clicks a style carrying a Drop Shadow and Blending Options
- **THEN** the layer carries both effects and keeps opacity 40% and its other Blending Options

#### Scenario: A style without Blending Options leaves them untouched [sty_apply_effects_only]

- **WHEN** a layer with Multiply and 50% opacity clicks a style carrying only effects
- **THEN** the layer keeps Multiply and 50% opacity

### Requirement: New Style dialog includes effects and Blending Options

The Styles panel's Create New Style and the Layer Style dialog's New Style
button SHALL open the same New Style dialog with Name, Include Layer Effects
and Include Layer Blending Options. Both checkboxes SHALL default on and at
least one SHALL be checked. Create New Style SHALL be available when the active
layer has effects or customized Blending Options.

#### Scenario: New Style defaults and validation [sty_new_style_dialog]

- **WHEN** the New Style dialog opens for a styled layer
- **THEN** both checkboxes are checked, and OK is unavailable for an empty name or with both boxes unchecked

#### Scenario: Save a blending-only style [sty_create_blending_only]

- **WHEN** a layer with effects and customized Blending Options opens New Style, Include Layer Effects is unchecked, Include Layer Blending Options stays checked, and the style is named "Blend Only"
- **THEN** the list ends with "Blend Only", applying it to another layer sets those Blending Options and removes its effects, and the style survives `.asl` save and load

#### Scenario: Save an effects-only style [sty_create_effects_only]

- **WHEN** Include Layer Blending Options is unchecked and a style is saved from a layer with effects and custom Blending Options
- **THEN** applying it to another layer sets the effects and leaves that layer's Blending Options unchanged

#### Scenario: Create New Style for a blend-only layer [sty_create_blend_only_enabled]

- **WHEN** the active layer has no effects but customized Blending Options
- **THEN** Create New Style is available, the New Style dialog disables Include Layer Effects, and a blending-only style can be created

### Requirement: Clear Style resets Blending Options

Clear Style SHALL remove the selected layers' effects and reset their Blending
Options to defaults as one history state.

#### Scenario: Clear Style resets effects and blending [sty_clear_blending_options]

- **WHEN** a styled layer with customized Blending Options is selected and the user clicks Clear Style
- **THEN** the layer has no effects, its Blending Options are at defaults, and one history state is added
