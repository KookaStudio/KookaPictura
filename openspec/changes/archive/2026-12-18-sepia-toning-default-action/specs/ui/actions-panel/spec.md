## ADDED Requirements

### Requirement: Sepia Toning action parameter labels

The Actions tree SHALL render the compiled-in `Sepia Toning (layer)` action's
step names and recorded parameters in the Photoshop-style labels shown in the
action panel: Make snapshot's `From: Current History State` and `Using: full
document`, Make layer with no parameter rows, Merge Visible's `With Duplicate`,
Desaturate with no parameter rows, and Make's `New: adjustment layer`, `With
Clipping Mask`, `Type: hue/saturation`, `With Colorize`, `Adjustment:
hue/saturation adjustment list`, `hue/saturation adjustment`, `Hue: 30`,
`Saturation: 25`, and `Lightness: 0`.

#### Scenario: Sepia Toning tree labels render [ap_tree_sepia_toning_params]

- **WHEN** the Sepia Toning (layer) action is expanded in the Actions tree
- **THEN** each step shows its documented name and parameter rows with the
  Photoshop-style labels, and Make layer and Desaturate show no parameter rows
