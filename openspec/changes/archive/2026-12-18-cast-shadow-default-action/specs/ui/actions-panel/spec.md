## ADDED Requirements

### Requirement: Cast Shadow action parameter labels

The Actions tree SHALL render the compiled-in `Cast Shadow (type)` action's
step names and recorded parameters in the Photoshop-style labels shown in the
action panel: Make snapshot's `From: Current History State` and `Using: full
document`, Convert Mode's `To: RGB color mode`, Rasterize Type Layer with no
parameter rows, Duplicate current layer's `Name: “Shadow”`, Transform current
layer's `Center: side`, `Translate: 0 Inches, 0 Inches`, `Height: -55.1%`, and
`Distort: 0%, 0.3%`, Fill's `Using: gray`, `Opacity: 100%`, `Mode: normal`, and
`With Preserve Transparency`, Gaussian Blur's `Radius: 2.8`, and Set current
layer's `To: layer`, `Mode: multiply`, and `Opacity: 75%`.

#### Scenario: Cast Shadow tree labels render [ap_tree_cast_shadow_params]

- **WHEN** the Cast Shadow (type) action is expanded in the Actions tree
- **THEN** each step shows its documented name and parameter rows with the
  Photoshop-style labels, and Rasterize Type Layer shows no parameter rows
