## ADDED Requirements

### Requirement: Water Reflection action parameter labels

The Actions tree SHALL render the compiled-in `Water Reflection (type)`
action's step names and recorded parameters in the Photoshop-style labels
shown in the action panel: Make snapshot's `From: Current History State` and
`Using: full document`, Convert Mode's `To: RGB color mode` and `Rasterize
Type Layer`, Duplicate current layer's `Name: “reflection”`, Transform current
layer's `Center: side`, `Translate: 0 Inches, 0 Inches`, `Height: -59.1%`, and
`Distort: 0%, 0.2%`, Ripple's `Amount: 351` and `Size: Small`, Motion Blur's
`Angle: 0` and `Distance: 15`, Hue/Saturation's `Without Colorize`,
`Adjustment: hue/saturation adjustment list`, `hue/saturation adjustment`,
`Hue: 0`, `Saturation: -20`, and `Lightness: 0`, and Set current layer's `To:
layer` and `Opacity: 65%`.

#### Scenario: Water Reflection tree labels render [ap_tree_water_reflection_params]

- **WHEN** the Water Reflection (type) action is expanded in the Actions tree
- **THEN** each step shows its documented name and parameter rows with the
  Photoshop-style labels
