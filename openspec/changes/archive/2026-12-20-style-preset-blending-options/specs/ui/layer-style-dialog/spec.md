## ADDED Requirements

### Requirement: New Style dialog and Styles page Blending Options

The Layer Style dialog's New Style command SHALL open the shared New Style
dialog with Include Layer Effects and Include Layer Blending Options, both
defaulting on. Applying a style preset from the dialog's Styles page SHALL use
the same path as the Styles panel and apply the preset's Blending Options when
it carries them.

#### Scenario: New Style dialog checkboxes from the Layer Style dialog [style_new_style_dialog]

- **WHEN** the user opens New Style from the Layer Style dialog and unchecks Include Layer Blending Options
- **THEN** the saved style carries the effects only and leaves another layer's Blending Options unchanged when applied

#### Scenario: Styles page applies Blending Options [style_preset_blend_options]

- **WHEN** the user applies from the Styles page a preset carrying a Drop Shadow and Multiply/50%
- **THEN** the staged layer takes the Drop Shadow and Blending Options, OK commits one history state, and Cancel restores the opening style and Blending Options
