## ADDED Requirements

### Requirement: Gradient Map action parameter labels

The Actions tree SHALL render the compiled-in `Gradient Map` action's step names
and recorded parameters in the Photoshop-style labels shown in the action
panel: Make snapshot's `From: Current History State` and `Using: full
document`, Convert Mode's `To: RGB color mode`, Make adjustment layer's
`Using: adjustment layer`, `Opacity: 70%`, `Type: gradient map`, `With:
gradient`, `Name: “Blue, Red, Yellow”`, `Form: custom stops`, `Interpolation:
4096`, `Colors: color stop list`, the three color stop rows (`color stop:
Location: 0, Midpoint: 50, Color: #0700b2`, `color stop: Location: 2048,
Midpoint: 50, Color: #ff0000`, and `color stop: Location: 4096, Midpoint: 50,
Color: #fffc00`), `Transparency: transparency stop list`, the two transparency
stop rows (`transparency stop: Opacity: 100%, Location: 0, Midpoint: 50` and
`transparency stop: Opacity: 100%, Location: 4096, Midpoint: 50`), and Set
current layer's `To: layer` and `Mode: overlay`.

#### Scenario: Gradient Map tree labels render [ap_tree_gradient_map_params]

- **WHEN** the Gradient Map action is expanded in the Actions tree
- **THEN** each step shows its documented name and parameter rows with the
  Photoshop-style labels, including the expanded color and transparency stop
  rows
