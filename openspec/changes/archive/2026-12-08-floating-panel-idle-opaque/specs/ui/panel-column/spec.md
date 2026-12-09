## ADDED Requirements

### Requirement: An idle floating panel paints opaque

A floating panel overlay that is not being dragged SHALL carry no graphics
effect, so that every repaint, including a partial one such as a hover
highlight, leaves the whole panel opaque. While dimmed during a drag, a
top-level floating panel SHALL dim by its window opacity, and an in-window
floating panel SHALL carry an opacity effect only until the drag ends.

#### Scenario: Floating panels dim without an idle effect [pc_float_idle_opaque]

- **WHEN** a top-level floating panel and an in-window floating panel are each
  created, dimmed, and undimmed
- **THEN** neither carries a graphics effect before dimming or after undimming,
  the top-level panel's window opacity is 0.6 while dimmed and 1.0 after, and
  the in-window panel's effect opacity is 0.6 while dimmed

#### Scenario: Hovering a floating toolbar on macOS keeps it opaque [pc_float_hover_opaque]

- **WHEN** the Tools panel floats over the canvas on macOS and the pointer moves
  over its tools
- **THEN** the whole panel stays opaque
