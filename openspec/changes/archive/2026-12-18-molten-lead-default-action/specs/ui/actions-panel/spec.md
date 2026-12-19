## ADDED Requirements

### Requirement: Molten Lead action parameter labels

The Actions tree SHALL render the compiled-in `Molten Lead` action's step names
and recorded parameters in the Photoshop-style labels shown in the action
panel: Make snapshot's `From: Current History State` and `Using: full
document`, Convert Mode's `To: RGB color mode`, Reset Swatches and Make layer
with no parameter rows, Fill's `Using: gray`, `Opacity: 100%`, and `Mode:
normal`, Clouds and Find Edges with no parameter rows, Levels' `Adjustment:
levels adjustment list`, `levels adjustment`, `Channel: composite channel`,
and `Input: 223, 255`, Curves' `Adjustment: curves adjustment list`, `curves
adjustment`, `Channel: composite channel`, `Curve: point list`, `point: 0, 0`,
`point: 173, 233`, and `point: 255, 255`, Invert with no parameter rows,
Plaster's `Image Balance: 8`, `Smoothness: 8`, and `Light Direction: Left`,
and Unsharp Mask's `Radius: 1`, `Amount: 450`, and `Threshold: 21`.

#### Scenario: Molten Lead tree labels render [ap_tree_molten_lead_params]

- **WHEN** the Molten Lead action is expanded in the Actions tree
- **THEN** each step shows its documented name and parameter rows with the
  Photoshop-style labels, and Reset Swatches, Make layer, Clouds, Find Edges,
  and Invert show no parameter rows
