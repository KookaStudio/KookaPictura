## ADDED Requirements

### Requirement: Quadrant Colors action parameter labels

The Actions tree SHALL render the compiled-in `Quadrant Colors` action's step
names and recorded parameters in the Photoshop-style labels shown in the
action panel: Make snapshot's `From: Current History State` and `Using: full
document`, Convert Mode's `To: RGB color mode`, Duplicate current layer and
Desaturate with no parameter rows, Levels' `Adjustment: levels adjustment
list`, `levels adjustment`, `Channel: composite channel`, and `Gamma: 1.1`,
Curves' `Adjustment: curves adjustment list`, `curves adjustment`, `Channel:
composite channel`, `Curve: point list`, `point: 0, 0`, `point: 37, 30`,
`point: 223, 230`, and `point: 255, 255`, Set Selection's `To: rectangle` and
`Top: …%`, `Left: …%`, `Bottom: …%`, and `Right: …%` rows (or `To: none` for
the final step), and Color Balance's `Shadow Levels: 0, 0, 0`, `Midtone Levels:
35, -35, -35`, `Highlight Levels: 0, 0, 0`, and `With Preserve Luminosity`
rows (with the other quadrants' recorded midtone levels).

#### Scenario: Quadrant Colors tree labels render [ap_tree_quadrant_colors_params]

- **WHEN** the Quadrant Colors action is expanded in the Actions tree
- **THEN** each step shows its documented name and parameter rows with the
  Photoshop-style labels, and Duplicate current layer and Desaturate show no
  parameter rows
