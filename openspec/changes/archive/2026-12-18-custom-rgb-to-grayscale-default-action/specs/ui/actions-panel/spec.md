## ADDED Requirements

### Requirement: Custom RGB to Grayscale action parameter labels

The Actions tree SHALL render the compiled-in `Custom RGB to Grayscale`
action's step names and recorded parameters in the Photoshop-style labels
shown in the action panel: Make snapshot's `From: Current History State` and
`Using: full document`, Channel Mixer's `With Monochromatic`, `Output Black:
is a mixture of`, `Red: 24`, `Green: 68`, and `Blue: 8`, and Convert Mode's
`To: grayscale mode`.

#### Scenario: Custom RGB to Grayscale tree labels render [ap_tree_custom_rgb_to_grayscale_params]

- **WHEN** the Custom RGB to Grayscale action is expanded in the Actions tree
- **THEN** each step shows its documented name and parameter rows with the
  Photoshop-style labels
